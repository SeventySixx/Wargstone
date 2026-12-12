#include "cMusicManager.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace wargstone {

namespace {

std::string Lower(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return std::tolower(c); });
    return text;
}

// Nome del file senza cartelle né estensione (0x001f8538).
std::string BaseName(const std::string& path) {
    const std::size_t slash = path.find_last_of("\\/");
    const std::string name = slash == std::string::npos ? path : path.substr(slash + 1);
    return name.substr(0, name.find_last_of('.'));
}

void Collect(const XmlElement& element, std::vector<SoundEntry>& entries) {
    for (const XmlElement& child : element.children) {
        if (child.name == "Sound") {
            entries.push_back({child.Attribute("tag"), child.text, child.Attribute("type"),
                               std::atoi(child.Attribute("priority").c_str()),
                               static_cast<float>(std::atof(child.Attribute("fade").c_str()))});
        } else {
            Collect(child, entries);
        }
    }
}

}  // namespace

bool cSoundRegistry::Load(const XmlElement& assets) {
    Collect(assets, entries_);
    return !entries_.empty();
}

const SoundEntry* cSoundRegistry::Find(const std::string& tag) const {
    for (const SoundEntry& entry : entries_) {
        if (entry.tag == tag) return &entry;
    }
    return nullptr;
}

bool cMusicManager::LoadThemes(const XmlElement& document) {
    const XmlElement* root = document.Child("Themes");
    if (!root) return false;
    default_theme_ = root->Attribute("default");
    for (const XmlElement& node : root->children) {
        if (node.name == "Theme") themes_.push_back({node.Attribute("owner"), node.Attribute("music")});
    }
    return true;
}

std::string cMusicManager::ThemeFile(const std::vector<std::string>& portraits) const {
    std::string music = default_theme_;
    bool found = false;
    for (std::size_t i = 0; i < portraits.size() && i < 2 && !found; ++i) {
        if (portraits[i].empty()) continue;
        const std::string name = Lower(BaseName(portraits[i]));
        for (const MusicTheme& theme : themes_) {
            if (theme.owner.empty() || name.find(Lower(theme.owner)) == std::string::npos) continue;
            music = theme.music;
            found = true;
            break;
        }
    }
    return music.empty() ? "" : "Assets\\Music\\" + music + ".ogg";
}

MusicState cMusicManager::Choose(const MusicSituation& situation) {
    if (situation.battle && situation.battle->boss) return MusicState::Boss;
    if (situation.conversation) return MusicState::ConversationTheme;
    if (situation.map_or_city) return MusicState::Map;
    if (situation.main_menu) return MusicState::Intro;
    if (situation.battle) {
        const float own = situation.battle->own_life, enemy = situation.battle->enemy_life;
        if (own <= enemy && own < 0.25f) return MusicState::AboutToLose;
        if (enemy < own && enemy < 0.25f) return MusicState::AboutToWin;
    }
    return MusicState::Background;
}

std::string cMusicManager::Request(MusicState state, cDice& dice) {
    if (state > current_) return "";
    current_ = state;
    disabled_ = false;
    switch (state) {
        case MusicState::ConversationTheme: return "music_theme";
        case MusicState::Victory: return "music_victory";
        case MusicState::Defeat: return "music_defeat";
        case MusicState::AboutToWin: return "music_about_to_win";
        case MusicState::AboutToLose: return "music_about_to_lose";
        case MusicState::Boss: return "music_boss";
        case MusicState::Intro: return "music_intro";
        case MusicState::Map: return "music_map";
        case MusicState::Background: return "music_background" + std::to_string(dice.Roll(0, 4));
        default: return "";
    }
}

std::string cMusicManager::TrackFinished(const MusicSituation& situation, cDice& dice) {
    if (disabled_) return "";
    current_ = MusicState::None;
    return Request(Choose(situation), dice);
}

void cMusicManager::Disable() {
    if (disabled_) return;
    current_ = MusicState::None;
    disabled_ = true;
}

std::string cMusicManager::Enable(const MusicSituation& situation, cDice& dice) {
    if (!disabled_) return "";
    return Request(Choose(situation), dice);
}

}  // namespace wargstone

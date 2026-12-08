#include "RuneKeeper.hpp"

#include <algorithm>
#include <cstdlib>
#include <set>

#include "BinaryXml.hpp"

namespace wargstone {

namespace {
constexpr int kForge = 3;  // edificio della cittadella
}

std::vector<RuneSite> LoadRuneSites(const std::string& path) {
    std::vector<RuneSite> sites;
    const auto document = LoadBinaryXml(path);
    const XmlElement* root = document ? document->Child("Runes") : nullptr;
    if (!root) return sites;
    std::set<std::string> seen;
    for (const char* kind : {"Base", "Modifier", "Power"}) {
        for (const XmlElement& rune : root->children) {
            if (rune.name != kind || !seen.insert(rune.Attribute("id")).second) continue;
            if (rune.Attribute("location").empty()) continue;  // le tre rune comuni
            sites.push_back({rune.Attribute("id"), rune.Attribute("guard"), rune.Attribute("location"),
                             std::atoi(rune.Attribute("level").c_str())});
        }
    }
    return sites;
}

const RuneSite* RuneToSeek(const SaveHero& hero, const std::vector<RuneSite>& sites, const std::string& location) {
    if (!hero.buildings[kForge]) return nullptr;
    for (const RuneSite& site : sites) {
        if (site.location != location) continue;
        const bool owned = std::find(hero.runes.begin(), hero.runes.end(), site.rune) != hero.runes.end();
        return owned ? nullptr : &site;
    }
    return nullptr;
}

std::optional<Combatant> RuneKeeper(BattleSetup& setup, const RuneSite& site) {
    return setup.Monster(site.guard, site.level, true, {"IRKT", "IRKK"});
}

bool WinRune(SaveHero& hero, const std::string& rune) {
    if (std::find(hero.runes.begin(), hero.runes.end(), rune) != hero.runes.end()) return false;
    hero.runes.push_back(rune);
    return true;
}

}  // namespace wargstone

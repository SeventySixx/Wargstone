// Porta avanti una missione in corso dell'eroe salvato, senza scrivere il salvataggio:
//   play_quest [CODICE] [--lose]
// Visita i luoghi richiesti; le battaglie sono solo annunciate, con esito vinto (o perso con --lose, una volta).
#include <cstdio>
#include <filesystem>
#include <string>

#include "BinaryXml.hpp"
#include "GameData.hpp"
#include "HeroSave.hpp"
#include "QuestHost.hpp"
#include "Quests.hpp"
#include "TextLibrary.hpp"

using namespace wargstone;

namespace {

namespace fs = std::filesystem;

// Percorso del gioco ("Assets\...") nella cartella dei file estratti.
std::string DataPath(std::string game_path) {
    for (char& c : game_path) {
        if (c == '\\') c = '/';
    }
    return "analysis/pak/" + game_path;
}

// Mostra le battute (di ogni gruppo la prima variante) e restituisce la funzione chiamata alla fine.
std::string Converse(const std::string& file, TextLibrary& texts, const SaveHero& hero) {
    const auto document = LoadBinaryXml(DataPath(file));
    const XmlElement* root = document ? document->Child("Conversation") : nullptr;
    if (!root) return "";
    const std::string stem = fs::path(DataPath(file)).stem().string();
    texts.Load("analysis/pak/Italian/Conversations/" + stem + "_Text.xml");
    std::string callback, speaker[2];
    for (const XmlElement& e : root->children) {
        if (e.name != "Character") continue;
        const int index = e.Attribute("index") == "1";
        speaker[index] = e.Attribute("type") == "player" ? Utf8FromUtf16(hero.name) : texts.Get(e.Attribute("name"));
    }
    const XmlElement* actions = root->Child("Actions");
    bool said = false;
    for (const XmlElement& action : actions ? actions->children : std::vector<XmlElement>{}) {
        const std::string& type = action.Attribute("type");
        if (type.rfind("talk", 0) == 0 && !said) {
            std::printf("    %s: %s\n", speaker[action.Attribute("character") == "1"].c_str(),
                        texts.Get(action.Attribute("text")).c_str());
            said = true;
        }
        if (type == "wait") said = false;
        if (type == "scriptcall") callback = action.Attribute("function");
    }
    return callback;
}

}  // namespace

int main(int argc, char** argv) {
    std::string code = "Q1D4";
    bool lose = false;
    for (int a = 1; a < argc; ++a) {
        if (std::string(argv[a]) == "--lose") lose = true;
        else code = argv[a];
    }
    const auto records = ReadSaveRecords("analysis/save/pq/BESLES-54995/BESLES-54995");
    auto hero = records && !records->empty() ? ParseHero(records->front()) : std::nullopt;
    const auto quest = LoadQuestData("analysis/pak/Assets/Quests/" + code + ".xml");
    const auto document = LoadBinaryXml("analysis/pak/Assets/Quests/" + code + ".xml");
    if (!hero || !quest || !document) {
        std::printf("salvataggio o missione non trovati: eseguire dalla radice del progetto\n");
        return 2;
    }
    TextLibrary texts;
    for (const char* name : {"StandardQuestsText", "StandardSitesText", "StandardCompanionsText", "StandardMonstersText"}) {
        texts.Load(std::string("analysis/pak/Italian/") + name + ".xml");
    }
    texts.Load("analysis/pak/Italian/Quests/" + code + "_Text.xml");
    QuestContext context;
    context.texts = &texts;
    context.script_dir = "analysis/lua_src/Assets";
    context.encounters = LoadEncounters("analysis/pak/Assets/Encounters");
    context.items = LoadItemTable("analysis/pak/Assets/Items");
    context.profession = LoadProfessionData("analysis/pak/Assets/Professions/" + hero->profession + ".xml");
    QuestHost host(*hero, context);
    if (!host.Load(code, "analysis/lua_src/Assets/Quests/" + code + ".lua")) {
        std::printf("script: %s\n", host.error().c_str());
        return 2;
    }
    std::size_t index = 0;
    while (index < hero->active_quests.size() &&
           std::string(reinterpret_cast<const char*>(hero->active_quests[index].data()), 4) != code) {
        ++index;
    }
    if (index < hero->active_quests.size()) {
        host.Restore(ReadQuestState(*hero, index + 1).at(index));
    } else if (QuestAvailable(*quest, *hero, quest->location) && AcceptQuest(*hero, code)) {
        host.Begin();
    } else {
        std::printf("missione non in corso e non disponibile\n");
        return 2;
    }
    cDice setup_dice(1);
    ScriptHost battle_scripts(setup_dice);
    SpellTable spells;
    BattleSetup setup(battle_scripts, spells);
    if (!setup.Load()) {
        std::printf("dati di battaglia non letti\n");
        return 2;
    }
    const auto place = [&](const std::string& at) {
        return texts.Get((at.rfind('C', 0) == 0 ? "[CITY_" : "[WAYPOINT_") + at + "_NAME]") + " (" + at + ")";
    };
    // I luoghi in cui cercare un'azione: tutte le città e i punti della mappa del salvataggio.
    std::vector<std::string> places;
    for (const auto& entry : hero->places) places.emplace_back(reinterpret_cast<const char*>(entry.data()), 4);

    std::string location;
    for (int step = 0; step < 50 && (!host.completed() || !host.requests().empty()); ++step) {
        if (host.requests().empty() && host.ResumePart()) continue;
        if (host.requests().empty()) {
            std::printf("[%d%%] %s\n", host.Percentage(), host.ProgressText().c_str());
            std::string action;
            for (const std::string& at : places) {
                action = host.Action(at);
                if (!action.empty()) {
                    location = at;
                    break;
                }
            }
            if (action.empty()) {
                std::printf("nessuna azione nei luoghi conosciuti\n");
                break;
            }
            std::printf("> %s: %s\n", place(location).c_str(), action.c_str());
            host.Execute(location);
            continue;
        }
        const QuestRequest request = host.requests().front();
        host.requests().pop_front();
        switch (request.kind) {
            case QuestRequestKind::Conversation: {
                const std::string callback = Converse(request.file, texts, *hero);
                if (!callback.empty()) host.Callback(callback);
                break;
            }
            case QuestRequestKind::Battle: {
                const bool won = !lose;
                lose = false;
                std::optional<Combatant> opponent;
                std::string monster = "?";
                if (request.battle < static_cast<int>(quest->battles.size())) {
                    const QuestBattle& battle = quest->battles[request.battle];
                    opponent = QuestOpponent(setup, battle, hero->level, request.scale);
                    monster = battle.name_tag.empty() ? "[MONSTER_" + battle.monster + "_NAME]" : battle.name_tag;
                }
                std::printf("  battaglia contro %s di livello %d, vita %d: %s\n", texts.Get(monster).c_str(),
                            opponent ? opponent->level : 0, opponent ? opponent->life : 0, won ? "vinta" : "persa");
                host.CompleteAction(location, won);
                break;
            }
            case QuestRequestKind::Message:
                std::printf("  [%s] %s\n", request.title.c_str(), request.text.c_str());
                if (!request.callback.empty()) host.Callback(request.callback);
                break;
            case QuestRequestKind::RewardMenu:
                std::printf("  ricompensa [%s] %s (+%d esperienza, +%d oro)\n", request.title.c_str(), request.text.c_str(),
                            host.reward_xp(), host.reward_gold());
                if (!request.callback.empty()) host.Callback(request.callback);
                break;
            case QuestRequestKind::Move:
                std::printf("  spostamento a %s\n", place(request.location).c_str());
                break;
            case QuestRequestKind::Cutscene:
                std::printf("  filmato %s\n", request.file.c_str());
                break;
            case QuestRequestKind::Tutorial: break;  // con TUTORIAL_ACTIVE spento non arrivano
            case QuestRequestKind::Credits:
                std::printf("  titoli di coda\n");
                break;
            case QuestRequestKind::CompanionMessage:
                std::printf("  nuovo compagno: %s\n", texts.Get("[COMP_" + request.companion + "_NAME]").c_str());
                break;
        }
    }
    if (!host.error().empty()) std::printf("errore dello script: %s\n", host.error().c_str());
    if (host.levels_gained()) {
        std::printf("saliti %d livelli: ora %d, %d punti abilità da spendere\n", host.levels_gained(), hero->level,
                    hero->skill_points);
    }
    std::printf("%s; esperienza %d, riuscite %d, compagni %zu\n", host.completed() ? "missione conclusa" : "missione non conclusa",
                hero->xp, QuestDone(*hero, code), hero->companions.size());
    return 0;
}

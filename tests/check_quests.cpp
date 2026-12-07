// Porta ogni missione dall'accettazione alla conclusione, vincendo tutte le battaglie, e segnala gli errori degli
// script e le missioni che si fermano. Non tocca il salvataggio.
//   check_quests [CODICE...]
#include <cstdio>
#include <filesystem>
#include <map>
#include <set>
#include <string>

#include "BinaryXml.hpp"
#include "HeroSave.hpp"
#include "QuestHost.hpp"
#include "Quests.hpp"
#include "TextLibrary.hpp"

using namespace wargstone;
namespace fs = std::filesystem;

namespace {

struct Outcome {
    bool done;
    std::string error, stopped;
};

// Le funzioni chiamate da una conversazione; un nome che inizia con '!' è il file mancante.
std::vector<std::string> Callbacks(std::string file) {
    for (char& c : file) {
        if (c == '\\') c = '/';
    }
    std::vector<std::string> functions;
    const auto document = LoadBinaryXml("analysis/pak/" + file);
    const XmlElement* root = document ? document->Child("Conversation") : nullptr;
    const XmlElement* actions = root ? root->Child("Actions") : nullptr;
    if (!actions) return {"!" + file};
    for (const XmlElement& action : actions->children) {
        if (action.Attribute("type") == "scriptcall") functions.push_back(action.Attribute("function"));
    }
    return functions;
}

// Porta la missione più avanti possibile; torna vero se si conclude (o viene abbandonata) senza errori.
Outcome Play(const std::string& code, const SaveHero& saved, const QuestContext& context,
             const std::vector<std::string>& places, bool with_companions) {
    SaveHero hero = saved;
    hero.active_quests.clear();
    // Alcune missioni vogliono oro o compagni precisi, altre che un compagno manchi: si provano tutti e nessuno.
    hero.gold = 99999;
    hero.companions.clear();
    if (with_companions) {
        for (const char* companion : {"NDKH", "NDRO", "NELI", "NFLI", "NKHA", "NPAT", "NSER", "NSUN", "NSUS", "NWIN"}) {
            hero.companions.push_back({companion, 0x10001u});
        }
    }
    QuestHost host(hero, context);
    if (!AcceptQuest(hero, code) || !host.Load(code, "analysis/lua_src/Assets/Quests/" + code + ".lua")) {
        return {false, "non caricata: " + host.error(), ""};
    }
    host.Begin();
    std::string location, missing, last, progress;
    std::map<std::string, int> visits;  // quante volte si è agito in ogni luogo
    const auto moved = [&] { return !host.requests().empty() || host.completed() || host.abandoned(); };
    for (int step = 0; step < 400 && missing.empty(); ++step) {
        if (host.requests().empty()) {
            if (host.ResumePart()) continue;
            if (host.completed() || host.abandoned()) break;
            if (host.ProgressText() != progress) {
                progress = host.ProgressText();
                visits.clear();
            }
            hero.date += 7;  // qualche missione aspetta dei giorni
            // Si va nel luogo con un'azione visitato meno volte, e la si esegue.
            std::string best;
            for (const std::string& at : places) {
                if (!host.Action(at).empty() && (best.empty() || visits[at] < visits[best])) best = at;
            }
            if (!best.empty() && visits[best] < 12) {
                ++visits[best];
                location = best;
                last = host.Action(best);
                host.Execute(best);
                if (!moved()) host.EnterLocation(best);  // l'azione può essere solo un segnale: basta arrivare
                continue;
            }
            // Altrimenti si passa per i luoghi: alcune missioni avanzano arrivando.
            bool resumed = false;
            for (const std::string& at : places) {
                location = at;
                host.EnterLocation(at);
                resumed = host.ResumePart();
                if (resumed || moved()) break;
            }
            if (resumed || moved() || host.ProgressText() != progress) continue;
            // Ultimo tentativo: l'incontro sulla strada è stato sconfitto.
            if (hero.encounters.size() <= saved.encounters.size()) break;
            hero.encounters.pop_back();
            continue;
        }
        const QuestRequest request = host.requests().front();
        host.requests().pop_front();
        if (request.kind == QuestRequestKind::Conversation) {
            for (const std::string& function : Callbacks(request.file)) {
                if (function[0] == '!') missing = function.substr(1);
                else host.Callback(function);
            }
        } else if (request.kind == QuestRequestKind::Battle) {
            host.CompleteAction(location, true);
        } else if (!request.callback.empty()) {
            host.Callback(request.callback);
        }
    }
    if (!missing.empty()) return {false, "conversazione mancante " + missing, ""};
    if (!host.error().empty()) return {false, host.error(), ""};
    if (host.completed() || host.abandoned()) return {true, "", ""};
    return {false, "", "ferma a «" + host.ProgressText() + "» (ultima azione: " + location + " " + last + ")"};
}

}  // namespace

int main(int argc, char** argv) {
    const auto records = ReadSaveRecords("analysis/save/pq/BESLES-54995/BESLES-54995");
    const auto saved = records && !records->empty() ? ParseHero(records->front()) : std::nullopt;
    if (!saved || !fs::exists("analysis/lua_src/Assets/Quests")) {
        std::printf("salvataggio o script non trovati: eseguire dalla radice del progetto\n");
        return 2;
    }
    TextLibrary texts;
    texts.Load("analysis/pak/Italian/StandardSitesText.xml");
    QuestContext context;
    context.texts = &texts;
    context.script_dir = "analysis/lua_src/Assets";
    context.encounters = LoadEncounters("analysis/pak/Assets/Encounters");

    std::vector<std::string> codes(argv + 1, argv + argc);
    if (codes.empty()) {
        std::set<std::string> all;
        for (const auto& file : fs::directory_iterator("analysis/pak/Assets/Quests")) {
            if (file.path().extension() == ".xml") all.insert(file.path().stem().string());
        }
        codes.assign(all.begin(), all.end());
    }
    // Tutti i luoghi della mappa: città, punti e rovine nominati nei testi.
    std::vector<std::string> places;
    const auto sites = LoadBinaryXml("analysis/pak/Italian/StandardSitesText.xml");
    const XmlElement* library = sites ? sites->Child("TextLibrary") : nullptr;
    for (const XmlElement& entry : library ? library->children : std::vector<XmlElement>{}) {
        const std::string& tag = entry.Attribute("tag");
        const std::size_t first = tag.find('_');
        if (first == std::string::npos || tag.size() != first + 11 || tag.compare(first + 5, 6, "_NAME]") != 0) continue;
        places.push_back(tag.substr(first + 1, 4));
    }
    std::printf("luoghi: %zu\n", places.size());

    int completed = 0, errors = 0, stuck = 0;
    for (const std::string& code : codes) {
        Outcome outcome = Play(code, *saved, context, places, true);
        if (!outcome.done && outcome.error.empty()) outcome = Play(code, *saved, context, places, false);
        if (outcome.done) {
            ++completed;
        } else if (!outcome.error.empty()) {
            std::printf("%s: errore: %s\n", code.c_str(), outcome.error.c_str());
            ++errors;
        } else {
            std::printf("%s: %s\n", code.c_str(), outcome.stopped.c_str());
            ++stuck;
        }
    }
    std::printf("missioni %zu: concluse %d, ferme %d, con errori %d\n", codes.size(), completed, stuck, errors);
    return errors ? 1 : 0;
}

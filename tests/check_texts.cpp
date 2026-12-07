// Carica con il codice ricostruito tutti i testi di una lingua (analysis/pak, non versionati) e controlla che le chiavi
// scritte per esteso negli script (GET_TEXT, GET_TEXT_FORMAT_INT) esistano.
// Uso: check_texts [Lingua] (predefinita Italian). Va eseguito dalla radice del progetto.
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <regex>
#include <set>
#include <string>

#include "TextLibrary.hpp"

using namespace wargstone;
namespace fs = std::filesystem;

int main(int argc, char** argv) {
    const std::string language = argc > 1 ? argv[1] : "Italian";
    const fs::path folder = fs::path("analysis/pak") / language;
    if (!fs::exists(folder)) {
        std::printf("cartella mancante: %s\n", folder.string().c_str());
        return 2;
    }
    TextLibrary texts;
    int files = 0, skipped = 0;
    for (const auto& entry : fs::recursive_directory_iterator(folder)) {
        if (entry.path().extension() != ".xml") continue;
        if (texts.Load(entry.path().string())) ++files;
        else ++skipped;  // file vuoti o di altro tipo (font, scene)
    }
    const std::regex call(R"(GET_TEXT(?:_FORMAT_INT)?\("(\[[^"]*\])\")");
    std::set<std::string> keys;
    for (const auto& entry : fs::recursive_directory_iterator("analysis/lua_src/Assets")) {
        if (entry.path().extension() != ".lua") continue;
        std::ifstream file(entry.path());
        const std::string source{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
        for (std::sregex_iterator it(source.begin(), source.end(), call), end; it != end; ++it) keys.insert((*it)[1]);
    }
    int missing = 0;
    for (const std::string& key : keys) {
        if (texts.Get(key) != key) continue;
        ++missing;
        std::printf("chiave senza testo: %s\n", key.c_str());
    }
    std::printf("%s: %d file di testo (%d non di testo), %zu chiavi; chiavi negli script %zu, senza testo %d\n",
                language.c_str(), files, skipped, texts.size(), keys.size(), missing);
    std::printf("esempi: %s | %s\n", texts.Get("[SPELL_SHID_NAME]").c_str(),
                texts.FormatInt("[SPELL_EFFECT_DAMAGE2]", 7).c_str());
    return 0;
}

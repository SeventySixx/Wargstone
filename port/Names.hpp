// The name proposed for a new hero, from the `.nam` files. [Hypothesis] the game's generator (0x001a4428) is not
// reconstructed:
// here the [RULES] lines are thresholds out of 100 ("5 [NAME]", "50 [SYL1] [SYL2]") and every section a list of pieces.
#pragma once

#include <fstream>
#include <map>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace wargstone::port {

class NameFile {
public:
    bool Load(const std::string& path) {
        std::ifstream in(path, std::ios::binary);
        // UTF-16 LE with the initial mark. The sections have ASCII names; the pieces stay UTF-16.
        std::u16string text;
        for (char low, high; in.get(low) && in.get(high);) {
            text += static_cast<char16_t>(static_cast<unsigned char>(low) | static_cast<unsigned char>(high) << 8);
        }
        std::string section;
        std::u16string line;
        for (const char16_t c : text + u'\n') {
            if (c == 0xfeff) continue;
            if (c != u'\r' && c != u'\n') {
                line += c;
                continue;
            }
            while (!line.empty() && line.back() == u' ') line.pop_back();
            if (line.empty()) continue;
            if (line.front() == u'[' && line.find(u' ') == std::u16string::npos) section = Ascii(line);
            else if (!section.empty()) sections_[section].push_back(line);
            line.clear();
        }
        return sections_.count("[RULES]") > 0;
    }

    std::u16string Make(std::mt19937& random) const {
        const auto rules = sections_.find("[RULES]");
        if (rules == sections_.end()) return u"";
        const int roll = static_cast<int>(random() % 100) + 1;
        std::u16string name;
        for (const std::u16string& rule : rules->second) {
            std::istringstream words(Ascii(rule));
            int threshold = 0;
            words >> threshold;
            if (roll > threshold) continue;
            for (std::string section; words >> section;) {
                const auto pieces = sections_.find(section);
                if (pieces != sections_.end()) name += pieces->second[random() % pieces->second.size()];
            }
            break;
        }
        return name;
    }

private:
    static std::string Ascii(const std::u16string& text) { return std::string(text.begin(), text.end()); }

    std::map<std::string, std::vector<std::u16string>> sections_;
};

}  // namespace wargstone::port

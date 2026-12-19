// Library of the localised texts. Original object created by 0x0021b470 (dictionary key -> text); name taken from the
// root element of the files (`TextLibrary`), not from the RTTI.
#pragma once

#include <map>
#include <string>
#include <vector>

namespace wargstone {

class TextLibrary {
public:
    // [Read] 0x0021b4c8: loads a file only once; every `Text` with a non-empty `tag` adds an entry. With the same key
    // the first inserted wins (std::map::insert, 0x002aba78). In the game a path without `\` is preceded by the
    // language folder: here the caller passes the full path.
    bool Load(const std::string& path);
    // [Read] 0x0021bc48: removes a file and its keys.
    void Unload(const std::string& path);

    // [Read] 0x0021bba0: text of the key; if missing, the key itself. Exact comparison (0x0027d488).
    const std::string& Get(const std::string& key) const;
    // [Read] 0x001c08c8: the text used as a printf format with an integer. Here `%d`, `%i` (with flags and width) and
    // `%%` are expanded; the rest stays as it is (the game would pass everything to its C library).
    std::string FormatInt(const std::string& key, int value) const;

    // Adds a text composed by the program (names and descriptions of the forged items).
    void Add(const std::string& key, const std::string& value) { texts_.emplace(key, value); }

    // The loaded files (the port needs it to change language).
    std::vector<std::string> Files() const {
        std::vector<std::string> paths;
        for (const auto& [path, keys] : files_) paths.push_back(path);
        return paths;
    }

    // The key of an already written text, or an empty string (the port needs it to change language).
    std::string KeyOf(const std::string& value) const {
        for (const auto& [key, text] : texts_) {
            if (text == value) return key;
        }
        return {};
    }

    std::size_t size() const { return texts_.size(); }

private:
    std::map<std::string, std::string> texts_;
    std::map<std::string, std::vector<std::string>> files_;  // path -> keys of the file
};

}  // namespace wargstone

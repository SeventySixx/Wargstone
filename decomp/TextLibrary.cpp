#include "TextLibrary.hpp"

#include <cstdio>

#include "BinaryXml.hpp"

namespace wargstone {

bool TextLibrary::Load(const std::string& path) {
    if (files_.count(path)) return true;
    const auto document = LoadBinaryXml(path);
    if (!document) return false;
    const XmlElement* library = document->Child("TextLibrary");
    if (!library) return false;
    std::vector<std::string>& keys = files_[path];
    for (const XmlElement& entry : library->children) {
        const std::string& key = entry.Attribute("tag");
        if (entry.name != "Text" || key.empty()) continue;
        texts_.emplace(key, entry.text);
        keys.push_back(key);
    }
    return true;
}

void TextLibrary::Unload(const std::string& path) {
    const auto file = files_.find(path);
    if (file == files_.end()) return;
    for (const std::string& key : file->second) texts_.erase(key);
    files_.erase(file);
}

const std::string& TextLibrary::Get(const std::string& key) const {
    const auto found = texts_.find(key);
    return found == texts_.end() ? key : found->second;
}

std::string TextLibrary::FormatInt(const std::string& key, int value) const {
    const std::string& format = Get(key);
    std::string out;
    for (std::size_t i = 0; i < format.size(); ++i) {
        if (format[i] != '%') {
            out.push_back(format[i]);
            continue;
        }
        if (i + 1 < format.size() && format[i + 1] == '%') {
            out.push_back('%');
            ++i;
            continue;
        }
        std::size_t end = format.find_first_not_of("-+ #0123456789", i + 1);
        if (end == std::string::npos || (format[end] != 'd' && format[end] != 'i') || end - i > 8) {
            out.push_back('%');
            continue;
        }
        char buffer[1024];
        std::snprintf(buffer, sizeof buffer, format.substr(i, end - i + 1).c_str(), value);
        out += buffer;
        i = end;
    }
    return out;
}

}  // namespace wargstone

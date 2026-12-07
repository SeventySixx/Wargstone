#include "BinaryXml.hpp"

#include <cstdint>
#include <fstream>
#include <iterator>

namespace wargstone {

namespace {

constexpr std::uint32_t kAttribute = 1, kElement = 2, kText = 3;
constexpr std::size_t kElementHeader = 0x18;
constexpr int kMaxDepth = 64;

// Dati dopo le due lunghezze iniziali: nodi, poi stringhe UTF-16LE indicate per posizione in byte.
struct Reader {
    std::vector<unsigned char> data;
    std::size_t strings = 0;
    bool bad = false;

    std::uint32_t Word(std::size_t at) {
        if (at + 4 > data.size()) {
            bad = true;
            return 0;
        }
        return data[at] | data[at + 1] << 8 | data[at + 2] << 16 | static_cast<std::uint32_t>(data[at + 3]) << 24;
    }

    std::string String(std::uint32_t offset) {
        std::u16string out;
        for (std::size_t at = strings + offset;; at += 2) {
            if (at + 2 > data.size()) {
                bad = true;
                return {};
            }
            const char16_t c = static_cast<char16_t>(data[at] | data[at + 1] << 8);
            if (c == 0) return Utf8FromUtf16(out);
            out.push_back(c);
        }
    }

    // [Letta] 0x002a8958: intestazione (nome, numero di figli), tabella dei figli (tipo, puntatore ricalcolato), poi i
    // dati dei figli in sequenza. Restituisce la posizione dopo l'elemento.
    std::size_t Element(std::size_t at, XmlElement& element, int depth) {
        element.name = String(Word(at));
        const std::uint32_t count = Word(at + 4);
        const std::size_t table = at + kElementHeader;
        if (depth > kMaxDepth || count > data.size() / 8) bad = true;
        std::size_t cursor = table + std::size_t{count} * 8;
        for (std::uint32_t i = 0; i < count && !bad; ++i) {
            switch (Word(table + i * 8)) {
                case kAttribute:
                    element.attributes.emplace_back(String(Word(cursor)), String(Word(cursor + 4)));
                    cursor += 8;
                    break;
                case kElement:
                    cursor = Element(cursor, element.children.emplace_back(), depth + 1);
                    break;
                case kText:
                    element.text += String(Word(cursor));
                    cursor += 4;
                    break;
                default:
                    break;
            }
        }
        return cursor;
    }
};

}  // namespace

const std::string& XmlElement::Attribute(const std::string& key) const {
    static const std::string empty;
    for (const auto& [name_, value] : attributes) {
        if (name_ == key) return value;
    }
    return empty;
}

const XmlElement* XmlElement::Child(const std::string& element_name) const {
    for (const XmlElement& child : children) {
        if (child.name == element_name) return &child;
    }
    return nullptr;
}

std::string Utf8FromUtf16(const std::u16string& text) {
    std::string out;
    for (std::size_t i = 0; i < text.size(); ++i) {
        std::uint32_t code = text[i];
        if (code >= 0xD800 && code < 0xDC00 && i + 1 < text.size() && text[i + 1] >= 0xDC00 && text[i + 1] < 0xE000) {
            code = 0x10000 + ((code - 0xD800) << 10) + (text[++i] - 0xDC00);
        }
        if (code < 0x80) {
            out.push_back(static_cast<char>(code));
        } else if (code < 0x800) {
            out.push_back(static_cast<char>(0xC0 | code >> 6));
            out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
        } else if (code < 0x10000) {
            out.push_back(static_cast<char>(0xE0 | code >> 12));
            out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xF0 | code >> 18));
            out.push_back(static_cast<char>(0x80 | ((code >> 12) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
        }
    }
    return out;
}

std::optional<XmlElement> LoadBinaryXml(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) return std::nullopt;
    Reader reader;
    reader.data.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    if (reader.data.size() < 8) return std::nullopt;
    const std::size_t strings = reader.Word(0), size = reader.Word(4);
    if (size > reader.data.size() - 8 || strings > size) return std::nullopt;
    // Il gioco legge solo `size` byte: ciò che segue è una seconda copia delle stringhe.
    reader.data = std::vector<unsigned char>(reader.data.begin() + 8, reader.data.begin() + 8 + size);
    reader.strings = strings;
    XmlElement document;
    reader.Element(0, document, 0);
    if (reader.bad) return std::nullopt;
    return document;
}

}  // namespace wargstone

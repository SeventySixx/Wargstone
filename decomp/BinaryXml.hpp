// Lettore dei file `.xml` binari del gioco (docs/FORMATS.md). Classe originale del lettore: cXMLFile (RTTI);
// caricatore 0x001f2dd0, rilocazione dei nodi 0x002a8958. I nomi di questo modulo sono nostri.
#pragma once

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace wargstone {

struct XmlElement {
    std::string name;  // stringhe convertite da UTF-16LE a UTF-8
    std::vector<std::pair<std::string, std::string>> attributes;
    std::string text;  // figli di tipo testo, concatenati
    std::vector<XmlElement> children;

    // Valore dell'attributo, o stringa vuota.
    const std::string& Attribute(const std::string& key) const;
    // Primo figlio con quel nome, o nullptr.
    const XmlElement* Child(const std::string& element_name) const;
};

// Restituisce il documento (il cui primo figlio è l'elemento radice); nessun valore se il file manca, è vuoto o non è
// coerente.
std::optional<XmlElement> LoadBinaryXml(const std::string& path);

// [Letta] 0x002ac990 / 0x002ac470: conversione UTF-16 (con coppie surrogate) in UTF-8.
std::string Utf8FromUtf16(const std::u16string& text);

}  // namespace wargstone

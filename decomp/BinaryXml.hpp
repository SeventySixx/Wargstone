// Reader of the game's binary `.xml` files (docs/public/TECHNICAL_NOTES.md). Original reader class: cXMLFile (RTTI); loader
// 0x001f2dd0, node relocation 0x002a8958. The names in this module are ours.
#pragma once

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace wargstone {

struct XmlElement {
    std::string name;  // strings converted from UTF-16LE to UTF-8
    std::vector<std::pair<std::string, std::string>> attributes;
    std::string text;  // text children, concatenated
    std::vector<XmlElement> children;

    // Value of the attribute, or empty string.
    const std::string& Attribute(const std::string& key) const;
    // First child with that name, or nullptr.
    const XmlElement* Child(const std::string& element_name) const;
};

// Returns the document (whose first child is the root element); no value if the file is missing, empty or inconsistent.
std::optional<XmlElement> LoadBinaryXml(const std::string& path);

// [Read] 0x002ac990 / 0x002ac470: conversion from UTF-16 (with surrogate pairs) to UTF-8.
std::string Utf8FromUtf16(const std::u16string& text);

}  // namespace wargstone

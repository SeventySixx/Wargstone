#include "Credits.hpp"
#include "BinaryXml.hpp"
#include "Language.hpp"

namespace wargstone::port {

namespace {

constexpr const char* kPlain = "font_button";

void Collect(const XmlElement& element, std::vector<std::pair<std::string, std::string>>& lines) {
    if (element.name == "Line") lines.emplace_back(element.Attribute("type"), element.text);
    for (const XmlElement& child : element.children) Collect(child, lines);
}

}  // namespace

void CreditsRoll::Open(const std::filesystem::path& data, const std::string& the_end) {
    open_ = true;
    finished_ = false;
    scroll_ = 475;  // [Read] 0x43ed8000
    rows_.clear();
    if (!the_end.empty()) rows_.push_back({the_end, "font_heading"});
    const auto document = LoadBinaryXml((data / "pak" / LanguageFolder() / "ps2" / "Credits.xml").string());
    if (!document) {
        SDL_Log("credits not read");
        return;
    }
    std::vector<std::pair<std::string, std::string>> lines;
    Collect(*document, lines);
    for (const auto& [type, text] : lines) {
        const char* font = type == "major_heading"   ? "font_button_yellow"
                           : type == "minor_heading" ? kPlain
                           : type == "text"          ? kPlain
                           : type == "title"         ? "font_heading"
                                                     : nullptr;
        rows_.push_back({text, font});
    }
}

void CreditsRoll::Draw(Graphics& graphics, const SDL_FRect& area) {
    if (!open_) return;
    int line = static_cast<int>(scroll_);
    bool left = false;
    for (const Row& row : rows_) {
        if (line > 515) break;
        if (line >= 0) left = true;
        const char* font = row.font ? row.font : kPlain;
        if (row.font && line >= 0) {
            graphics.Text(font, row.text, static_cast<int>(area.x + area.w / 2), static_cast<int>(area.y) + line,
                          kTextCenter, CreditsAlpha(line));
        }
        // [Hypothesis] the height of a row is the `lineheight` of its font.
        const int height = graphics.LineHeight(font);
        line += height ? height : 34;
    }
    finished_ = !left;
}

}  // namespace wargstone::port

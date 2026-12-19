// Port addition: what the mouse points at in the menus. The mouse drives the same focus and the same commands as the pad
// and the keyboard; here there is only the geometry.
#pragma once

#include <algorithm>
#include <cstdlib>
#include <string>
#include <optional>
#include <string_view>

#include "menus/cGameMenu.hpp"
#include "menus/cSageMenu.hpp"

namespace wargstone::port {

// The command of a pad image (`img_gamepad_*`), empty for any other: a click on the symbol presses the button.
inline std::string PadCommand(const std::string& image) {
    static constexpr std::string_view kImages[][2] = {
        {"a", "a"},           {"b", "b"},            {"x", "x"},              {"y", "y"},
        {"l", "left_bumper"}, {"r", "right_bumper"}, {"lt", "left_trigger"}, {"rt", "right_trigger"},
        {"back", "back"},     {"start", "start"}};
    constexpr std::string_view kPrefix = "img_gamepad_";
    if (!image.starts_with(kPrefix)) return "";
    const std::string_view name = std::string_view(image).substr(kPrefix.size());
    for (const auto& [tag, command] : kImages) {
        if (name == tag) return std::string(command);
    }
    return "";
}

inline bool Clickable(const Widget& widget) {
    if (!widget.visible || !widget.enabled) return false;
    switch (widget.kind) {
        case WidgetKind::Button:
        case WidgetKind::TextButton:
        case WidgetKind::DoubleTextButton:
        case WidgetKind::Checkbox:
        case WidgetKind::Droplist:
        case WidgetKind::GamepadDroplist:
        case WidgetKind::Editor:
        case WidgetKind::GamepadButton: return true;
        case WidgetKind::Icon: return !PadCommand(widget.graphic).empty();
        default: return false;
    }
}

struct Area {
    int x, y, width, height;
    bool Holds(float px, float py) const {
        return px >= static_cast<float>(x) && px < static_cast<float>(x + width) && py >= static_cast<float>(y) &&
               py < static_cast<float>(y + height);
    }
};

// The rows of the Citadel choices, 26 points apart from 8 below the top of the list (port/Lists).
constexpr int kChoiceRow = 26, kChoiceTop = 8;

// The area of a widget, in the menu's coordinates before any move for 16:9.
inline Area WidgetArea(cMenu& layout, const Widget& widget) {
    Area area{layout.X() + widget.x, layout.Y() + widget.y, widget.width, widget.height};
    // The word of a pad button may come before its symbol ("Menu" on the map).
    if (widget.kind == WidgetKind::GamepadButton) {
        const int before = std::min(widget.Number("textoffsetx"), 0);
        area.x += before, area.width -= before;
    }
    // The `butt_list` buttons of the file are not where the rows are drawn (42 points lower for the runes).
    if (widget.name.rfind("butt_list", 0) == 0) {
        for (const Widget& list : layout.Widgets()) {
            if (list.graphic != "img_spelllist" && list.graphic != "img_mountlist" && list.graphic != "img_runelist") continue;
            const int row = std::atoi(widget.name.c_str() + 9);
            const Widget* bar = layout.Find("sbar_list");
            area = {layout.X() + list.x, layout.Y() + list.y + kChoiceTop + kChoiceRow * row,
                    bar ? bar->x - list.x : list.width, kChoiceRow};
            break;
        }
    }
    // The whole row of a quest in the box of the map, not only its picture.
    if (widget.name.rfind("butt_quest", 0) == 0) {
        if (const Widget* box = layout.Find("icon_quest")) {
            area.width = std::max(area.width, box->x + box->width - widget.x), area.height = 25;
        }
    }
    // A skill has a button only on its "+": the whole row counts, as far as its bright bar goes.
    if (widget.name.rfind("butt_skill", 0) == 0) {
        if (const Widget* glow = layout.Find("icon_selglow")) {
            area.width = std::max(area.width, glow->x + glow->width - widget.x);
            area.y -= 1, area.height = 30;
        }
    }
    // In shop and tavern the button is a small square at the start of the row: the whole row counts.
    if (widget.name.rfind("butt_buy", 0) == 0) {
        if (const Widget* bar = layout.Find("sbar_list")) area.width = std::max(area.width, bar->x - widget.x);
    }
    return area;
}

// A list's scrollbar: `side` wide, with an arrow of that side at each end and a square thumb between them.
struct ScrollBar {
    Area area;  // in the menu's coordinates, before any move for 16:9
    int first = 0, range = 0;  // first row shown and its largest value
    int Side() const { return area.width; }
    int Travel() const { return std::max(area.height - 3 * Side(), 1); }  // of the thumb
    int ThumbTop() const {
        return area.y + Side() + (range > 0 ? Travel() * std::clamp(first, 0, range) / range : 0);
    }
    // The first row that puts the top of the thumb at `y`.
    int RowAt(float y) const {
        const float part = (y - static_cast<float>(area.y + Side())) / static_cast<float>(Travel());
        return static_cast<int>(std::clamp(part, 0.0f, 1.0f) * static_cast<float>(range) + 0.5f);
    }
};

// The cell of the board (column and row from 0) under a point of the 4:3 board; the same in battle and minigames.
struct Cell {
    int column, row;
    bool operator==(const Cell&) const = default;
};

inline std::optional<Cell> BoardCell(float x, float y) {
    if (!Area{312, 196, 400, 400}.Holds(x, y)) return std::nullopt;
    return Cell{static_cast<int>(x - 312) / 50, static_cast<int>(y - 196) / 50};
}

// The neighbour of `from` towards `to`, along the longer of the two distances.
inline Cell Towards(Cell from, Cell to) {
    const int dx = to.column - from.column, dy = to.row - from.row;
    if (std::abs(dx) >= std::abs(dy)) return {from.column + (dx > 0) - (dx < 0), from.row};
    return {from.column, from.row + (dy > 0) - (dy < 0)};
}

// What is under the pointer in a fighter's box of the battle, from the corner of the box (port/Battle::DrawPanel).
struct PanelEntry {
    bool spell;
    cGameMenu::Part part;  // if not a spell
    int index;
};

inline std::optional<PanelEntry> PanelAt(BattleControl& battle, bool enemy, float x, float y) {
    using Part = cGameMenu::Part;
    const auto inside = [x, y](int left, int top, int width, int height) {
        return Area{left, top, width, height}.Holds(x, y);
    };
    for (int i = 0; i < std::min(battle.SpellCount(enemy), 7); ++i) {
        if (inside(12, 322 + 50 * i, 228, 50)) return PanelEntry{true, Part::Skills, i};
    }
    for (int slot = 0; slot < 4; ++slot) {
        if (inside(70 + slot % 2 * 62, 153 + slot / 2 * 62, 48, 48) && battle.HasItem(enemy, slot)) {
            return PanelEntry{false, Part::Items, slot};
        }
        if (inside(5 + 60 * slot, 272, 60, 50)) return PanelEntry{false, Part::Resistances, slot};
    }
    // The effects lie over the portrait, which stands for the skills.
    for (int i = 0; i < std::min(battle.EffectCount(enemy), 16); ++i) {
        if (inside(6 + 26 * (i % 4), 112 - 26 * (i / 4), 26, 26)) return PanelEntry{false, Part::Effects, i};
    }
    if (inside(6, 21, 120, 120)) return PanelEntry{false, Part::Skills, 0};
    return std::nullopt;
}

// The two boxes at the top of the map (hero, quests), on the screen in 4:3 and in 16:9.
inline Area MapBox(bool right, bool wide) {
    if (wide) return right ? Area{856, 13, 498, 154} : Area{14, 13, 402, 154};
    return right ? Area{480, 42, 500, 155} : Area{40, 42, 404, 155};
}

// The hero's portrait in the left box.
inline Area MapPortrait(bool wide) { return wide ? Area{38, 66, 92, 87} : Area{66, 96, 92, 87}; }

// The direction in which the pointer at the edge of a view asks to scroll: -1, 0 or 1 per axis.
constexpr float kScrollEdge = 40;
struct Edge {
    int x, y;
};
inline Edge ScrollEdge(float x, float y, float width, float height) {
    return {(x >= width - kScrollEdge) - (x < kScrollEdge), (y >= height - kScrollEdge) - (y < kScrollEdge)};
}

// The entry of the open drop-down at (x, y), or -1. Same geometry as DrawDropList (port/Lists).
inline int DropEntryAt(const cMenu& layout, const Widget& widget, float x, float y) {
    const int edge = widget.Number("topheight"), line = std::max(widget.Number("lineheight"), 34);
    const int count = static_cast<int>(widget.items.size()), height = 2 * edge + line * count;
    int top = layout.Y() + widget.y + widget.height;
    if (top + height > 768) top = layout.Y() + widget.y - height;
    const Area entries{layout.X() + widget.x, top + edge, widget.width, line * count};
    return entries.Holds(x, y) ? static_cast<int>(y - static_cast<float>(entries.y)) / line : -1;
}

}  // namespace wargstone::port

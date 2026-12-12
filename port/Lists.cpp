#include "Lists.hpp"

#include <algorithm>
#include <cstdlib>
#include <functional>

#include "BinaryXml.hpp"

#include "menus/cChooseOpponentMenu.hpp"
#include "menus/cGetQuestMenu.hpp"
#include "menus/cHeroDetailsMenu.hpp"
#include "menus/cSelectMenu.hpp"
#include "menus/cTavernMenu.hpp"

namespace wargstone::port {

namespace {

void Text(Graphics& graphics, const std::string& font, const std::string& value, float x, float y,
          int flags = kTextLeft) {
    graphics.Text(font, value, static_cast<int>(x), static_cast<int>(y), flags);
}

// La barra sulla riga indicata: bmp_skin_battlemisc (0,206,200,50) a metà opacità.
void Bar(Graphics& graphics, float x, float y) {
    graphics.Sheet("Assets/Skin/Skin_Battle_Misc.png", {0, 206, 200, 50}, {x - 12, y - 2, 400, 26}, false, 0.5f);
}

void Icon(Graphics& graphics, int icon, float x, float y, float side) {
    graphics.Sheet("Assets/Graphics/Items.png", {icon % 10 * 50.f, icon / 10 * 50.f, 50, 50}, {x, y, side, side});
}

// L'indice (da 0) del pulsante di riga col fuoco: `butt_buy3` -> 3; -1 se il fuoco è altrove.
int Focused(const cSageMenu& menu, const std::string& prefix) {
    const std::string& focus = menu.Focus();
    if (focus.rfind(prefix, 0) != 0 || focus.size() == prefix.size()) return -1;
    return std::atoi(focus.c_str() + prefix.size());
}

// [Letto] 0x0014f208.
void Shop(Graphics& graphics, const SDL_FRect& area, const cShopMenu& menu, const MenuGame& game,
          const ItemIcons& icons, int first) {
    const auto& rows = menu.Rows();
    const int chosen = Focused(menu, "butt_buy");
    for (int i = 0; i < cShopMenu::kRows && first + i < static_cast<int>(rows.size()); ++i) {
        const ShopRow& row = rows[static_cast<std::size_t>(first + i)];
        const float x = area.x, top = area.y + i * 26 + 13;
        if (i == chosen) Bar(graphics, x, top);
        if (row.heading) {
            Text(graphics, "font_system_yellow", game.Text("[ITMLOC" + std::to_string(row.location) + "_HEADING]"),
                 x + 362, top, kTextCenter);
            continue;
        }
        const ShopItem* item = game.items ? FindItem(*game.items, row.code) : nullptr;
        std::string font = "font_system";
        if (!row.allowed && menu.buying()) font = "font_system_red";
        const auto icon = icons.find(row.code);
        if (icon != icons.end()) Icon(graphics, icon->second, x + 42, top - 4, 24);
        Text(graphics, font, game.Text("[ITEM_" + row.code + "_NAME]"), x + 68, top - 6);
        std::string need = game.Text("[RESTRICTION_NONE]");
        if (item && item->restriction == 1 && game.texts) {
            need = game.texts->FormatInt("[RESTRICTION_LEVEL]", item->minimum);
        } else if (item && item->restriction == 2) {
            static const char* const kStats[7] = {"earth", "fire", "air", "water", "battle", "cunning", "morale"};
            need = game.Text("[REQUIRES_]");
            const float after = x + 350 + graphics.Width(font, need);
            if (item->skill >= 0 && item->skill < 7) {
                graphics.Draw(DrawImage{std::string("img_ci_") + kStats[item->skill], static_cast<int>(after) + 2,
                                        static_cast<int>(top) - 5, 24, 24});
            }
            Text(graphics, font, std::to_string(item->minimum), after + 28, top - 6);
        }
        Text(graphics, font, need, x + 350, top - 6);
        if (game.texts) {
            Text(graphics, font, game.texts->FormatInt("[NGOLD]", row.price), x + 720, top - 6, kTextRight);
        }
    }
}

// [Letto] 0x0012ba10, senza il riquadro di aiuto; [Ipotesi] le colonne.
void HeroDetails(Graphics& graphics, const SDL_FRect& area, const cHeroDetailsMenu& menu, const ItemIcons& icons) {
    const auto& rows = menu.Rows();
    const int chosen = Focused(menu, "chk_");
    const int first = menu.First();
    for (int i = 0; i < cHeroDetailsMenu::kRows && first + i < static_cast<int>(rows.size()); ++i) {
        const cHeroDetailsMenu::Row& row = rows[static_cast<std::size_t>(first + i)];
        const float x = area.x, top = area.y + i * 26 + 8;
        if (i == chosen) Bar(graphics, x, top);
        if (row.heading) {
            Text(graphics, "font_system_yellow", row.label, x + 225, top, kTextCenter);
            continue;
        }
        const auto icon = icons.find(row.code);
        if (icon != icons.end() && menu.Tab() == HeroTab::Items) Icon(graphics, icon->second, x + 34, top - 3, 24);
        const char* font = !row.enabled ? "font_system_red" : row.checked ? "font_system_green" : "font_system";
        Text(graphics, i == chosen ? "font_system" : font, row.label, x + 64, top);
    }
}

}  // namespace

ItemIcons LoadIcons(const std::filesystem::path& folder) {
    ItemIcons icons;
    std::error_code error;
    for (const auto& entry : std::filesystem::directory_iterator(folder, error)) {
        const auto document = LoadBinaryXml(entry.path().string());
        if (!document || document->children.empty()) continue;
        const XmlElement& root = document->children.front();
        if (const XmlElement* graphics = root.Child("Graphics")) {
            icons[root.Attribute("id")] = std::atoi(graphics->Attribute("icon").c_str());
        }
    }
    return icons;
}

std::string MonsterPortrait(const std::filesystem::path& assets, const std::string& code) {
    const auto document = LoadBinaryXml((assets / "Monsters" / (code + ".xml")).string());
    if (!document || document->children.empty()) return "";
    const XmlElement* portrait = document->children.front().Child("Portrait");
    return portrait ? portrait->Attribute("file") : "";
}

bool DrawList(Graphics& graphics, const std::string& tag, const SDL_FRect& area, cSageMenu& menu,
              const MenuGame& game, const ItemIcons& icons) {
    if (tag == "img_shoplist") {
        if (auto* shop = dynamic_cast<cShopMenu*>(&menu)) {
            Shop(graphics, area, *shop, game, icons, shop->First());
        }
        return true;
    }
    if (tag == "img_rumorlist") {
        // [Letto] 0x00159150: righe di 26 punti, nome a +28 e prezzo a +320, grigie se l'oro non basta.
        if (auto* tavern = dynamic_cast<cTavernMenu*>(&menu)) {
            const int chosen = Focused(menu, "butt_buy");
            // [Ipotesi] l'oro dell'eroe si ricava dalle righe spente.
            for (int i = 0; i < cTavernMenu::kRows && tavern->First() + i < static_cast<int>(tavern->Rows().size()); ++i) {
                const Rumor& rumor = *tavern->Rows()[static_cast<std::size_t>(tavern->First() + i)];
                const float top = area.y + i * 26 - 1;
                const Widget* button = menu.Layout().Find("butt_buy" + std::to_string(i));
                const char* font = button && button->enabled ? "font_system" : "font_system_gray";
                if (i == chosen) Bar(graphics, area.x, top);
                Text(graphics, font, game.Text("[RUMOR_" + rumor.code + "_NAME]"), area.x + 28, top);
                const std::string cost = rumor.cost < 1 || !game.texts ? game.Text("[FREE]")
                                                                      : game.texts->FormatInt("[NGOLD]", rumor.cost);
                Text(graphics, font, cost, area.x + 320, top);
            }
        }
        return true;
    }
    if (tag == "img_getquestlist") {
        // [Letto] 0x0011cc08: righe di 21 punti, un riquadro bianco sulla scelta. [Pianificato] le icone.
        if (const Widget* list = menu.Layout().Find("sbar_list")) {
            for (std::size_t i = 0; i < list->items.size(); ++i) {
                const float top = area.y + 21 * static_cast<float>(i);
                if (static_cast<int>(i) == list->selection) {
                    graphics.Frame({area.x + 4, top + 7, 331, 21}, {255, 255, 255, 255});
                }
                Text(graphics, "font_system", list->items[i], area.x + 36, top + 5);
            }
        }
        return true;
    }
    if (tag == "img_spelllist" || tag == "img_mountlist" || tag == "img_runelist") {
        // Le righe stanno dove il file mette i pulsanti `butt_list`. [Ipotesi] colori e barra.
        if (auto* select = dynamic_cast<cSelectMenu*>(&menu)) {
            const int chosen = Focused(menu, "butt_list");
            const auto* runes = dynamic_cast<const cSelectRuneMenu*>(select);
            const int shown = runes ? 8 : 7;
            const float step = std::min(26.f, (area.h - 6) / static_cast<float>(shown));
            for (int i = 0; i < shown; ++i) {
                const int row = select->First() + i;
                if (row >= static_cast<int>(select->Rows().size())) break;
                const float x = area.x, top = area.y + 3 + step * static_cast<float>(i);
                if (i == chosen) Bar(graphics, x + 12, top);
                Text(graphics, runes && runes->Chosen(row) ? "font_system_green" : "font_system",
                     select->Rows()[static_cast<std::size_t>(row)].label, x + 12, top);
            }
        }
        return true;
    }
    if (tag == "img_herodetails") {
        if (auto* details = dynamic_cast<cHeroDetailsMenu*>(&menu)) HeroDetails(graphics, area, *details, icons);
        return true;
    }
    return false;
}

bool MoveInList(cSageMenu& menu, int direction) {
    std::string prefix;
    int count = 0;
    std::function<int()> first;
    if (auto* details = dynamic_cast<cHeroDetailsMenu*>(&menu)) {
        prefix = "chk_", count = cHeroDetailsMenu::kRows, first = [details] { return details->First(); };
    } else if (auto* shop = dynamic_cast<cShopMenu*>(&menu)) {
        prefix = "butt_buy", count = cShopMenu::kRows, first = [shop] { return shop->First(); };
    } else if (auto* select = dynamic_cast<cSelectMenu*>(&menu)) {
        prefix = "butt_list", count = 8, first = [select] { return select->First(); };
    } else if (auto* tavern = dynamic_cast<cTavernMenu*>(&menu)) {
        prefix = "butt_buy", count = cTavernMenu::kRows, first = [tavern] { return tavern->First(); };
    } else if (dynamic_cast<cGetQuestMenu*>(&menu)) {
        const Widget* list = menu.Layout().Find("sbar_list");
        if (list) menu.OnSelect(50, list->selection + direction);
        return true;
    } else {
        return false;
    }
    const auto usable = [&](int row) {
        const Widget* widget = menu.Layout().Find(prefix + std::to_string(row));
        return widget && widget->visible && widget->enabled;
    };
    int row = -1;
    if (menu.Focus().rfind(prefix, 0) == 0) row = std::atoi(menu.Focus().c_str() + prefix.size());
    // Senza fuoco si parte dalla prima riga.
    int step = row < 0 ? 1 : direction;
    for (int tries = 0; tries < 400; ++tries) {
        row += step;
        if (row < 0 || row >= count) {
            const int before = first();
            menu.OnSelect(50, before + step);
            if (first() == before) return true;  // in fondo: il fuoco resta dov'è
            row -= step;
        }
        if (usable(row)) {
            menu.SetFocus(prefix + std::to_string(row));
            return true;
        }
    }
    return true;
}

bool DrawInfo(Graphics& graphics, cSageMenu& menu, const MenuGame& game) {
    std::string code;
    const auto row_of = [&menu](const std::string& prefix, int first, std::size_t size) {
        const int focus = Focused(menu, prefix);
        const int row = focus < 0 ? -1 : first + focus;
        return row >= 0 && row < static_cast<int>(size) ? row : -1;
    };
    if (auto* shop = dynamic_cast<cShopMenu*>(&menu)) {
        const int row = row_of("butt_buy", shop->First(), shop->Rows().size());
        if (row >= 0) code = shop->Rows()[static_cast<std::size_t>(row)].code;
    } else if (auto* details = dynamic_cast<cHeroDetailsMenu*>(&menu)) {
        const int row = row_of("chk_", details->First(), details->Rows().size());
        if (row >= 0) code = details->Rows()[static_cast<std::size_t>(row)].code;
    } else if (auto* select = dynamic_cast<cSelectMenu*>(&menu)) {
        int row = row_of("butt_list", select->First(), select->Rows().size());
        if (row < 0) row = select->Selected();
        if (row >= 0) code = select->Rows()[static_cast<std::size_t>(row)].code;
    } else {
        return false;
    }
    if (code.empty()) return false;
    for (const auto& [kind, suffix] : {std::pair{"ITEM", "_POWER]"}, std::pair{"SPELL", "_DESC]"},
                                       std::pair{"COMP", "_DESC]"}, std::pair{"RUNE", "_DESC]"}}) {
        const std::string key = "[" + std::string(kind) + "_" + code + suffix;
        const std::string text = game.Text(key);
        // Le descrizioni delle rune hanno un numero da riempire.
        if (text == key || text.find("%d") != std::string::npos) continue;
        const std::string name = "[" + std::string(kind) + "_" + code + "_NAME]";
        // [Verificato] nelle catture: il riquadro piccolo sopra la riga scelta. [Ipotesi] misure e scostamento.
        const Widget* row = menu.Layout().Find(menu.Focus().empty() ? "butt_list0" : menu.Focus());
        const float x = row ? static_cast<float>(row->x) - 20 : 362, bottom = row ? static_cast<float>(row->y) - 2 : 400;
        graphics.HelpBox(x, bottom, 300, game.Text(name), text, 5, 35, 20);
        return true;
    }
    return false;
}

void DrawDropList(Graphics& graphics, const cMenu& layout, const Widget& widget, int chosen) {
    const float x = static_cast<float>(layout.X() + widget.x), width = static_cast<float>(widget.width);
    const float height = 28 * static_cast<float>(widget.items.size()) + 8;
    float y = static_cast<float>(layout.Y() + widget.y + widget.height);
    if (y + height > 760) y = static_cast<float>(layout.Y() + widget.y) - height;
    graphics.Fill({x, y, width, height}, {12, 14, 40, 245});
    graphics.Frame({x, y, width, height}, {200, 180, 120, 255});
    for (std::size_t i = 0; i < widget.items.size(); ++i) {
        const float top = y + 4 + 28 * static_cast<float>(i);
        if (static_cast<int>(i) == chosen) graphics.Fill({x + 3, top, width - 6, 27}, {60, 90, 170, 255});
        Text(graphics, "font_system", widget.items[i], x + 12, top);
    }
}

}  // namespace wargstone::port

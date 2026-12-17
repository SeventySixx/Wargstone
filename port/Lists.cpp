#include "Lists.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <functional>

#include "BinaryXml.hpp"

#include "menus/cChooseOpponentMenu.hpp"
#include "menus/cGetQuestMenu.hpp"
#include "menus/cHeroDetailsMenu.hpp"
#include "menus/cLevelUpMenu.hpp"
#include "BoardRewards.hpp"
#include "GameData.hpp"
#include "HeroProgress.hpp"
#include "Spells.hpp"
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
        // [Verificato in memoria] colonne del nome e del valore per linguetta; negli oggetti l'icona a +38.
        static constexpr int kName[9] = {65, 35, 35, 10, 35, 35, 35, 10, 10};
        static constexpr int kValue[9] = {380, 240, 260, 320, 290, 250, 350, 300, 280};
        const int tab = static_cast<int>(menu.Tab());
        if (menu.Tab() == HeroTab::Items) {
            if (row.location == 4) Icon(graphics, 80, x + 38, top - 3, 24);
            else if (icon != icons.end()) Icon(graphics, icon->second, x + 38, top - 3, 24);
        }
        const char* font = !row.enabled ? "font_system_red" : row.checked ? "font_system_green" : "font_system";
        if (menu.Tab() == HeroTab::Kingdom) font = "font_system";
        if (i == chosen) font = "font_system";
        Text(graphics, font, row.label, x + kName[tab], top);
        float pen = x + kValue[tab];
        Text(graphics, font, row.value, pen, top);
        pen += graphics.Width(font, row.value) + 4;
        for (const std::string& mark : row.marks) {
            graphics.Draw(DrawImage{mark, static_cast<int>(pen), static_cast<int>(top) + 1, 24, 24});
            pen += 26;
        }
        Text(graphics, font, row.tail, pen, top);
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

std::string CompanionPortrait(const std::filesystem::path& assets, const std::string& code) {
    const auto document = LoadBinaryXml((assets / "Companions" / (code + ".xml")).string());
    if (!document || document->children.empty()) return "";
    const XmlElement* data = document->children.front().Child("Data");
    return data ? data->Attribute("portrait") : "";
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
        // [Letto] 0x0011cc08: righe di 21 punti, un riquadro bianco sulla scelta, l'icona della missione e il
        // carattere: azzurro se ripetuta, grigio se bloccata, rosso se principale.
        const auto* quests = dynamic_cast<const cGetQuestMenu*>(&menu);
        if (const Widget* list = menu.Layout().Find("sbar_list")) {
            for (std::size_t i = 0; i < list->items.size(); ++i) {
                const float top = area.y + 21 * static_cast<float>(i);
                if (static_cast<int>(i) == list->selection) {
                    graphics.Frame({area.x + 4, top + 7, 331, 21}, {255, 255, 255, 255});
                }
                const char* font = "font_system";
                if (quests && i < quests->Rows().size()) {
                    const QuestRow& row = quests->Rows()[i];
                    font = row.repeat              ? "font_system_blue"
                           : row.locked            ? "font_system_gray"
                           : row.quest->important  ? "font_system_red"
                                                   : "font_system";
                    graphics.Draw(DrawImage{"img_qbutt" + std::to_string(row.quest->icon) + "_act",
                                            static_cast<int>(area.x) + 12, static_cast<int>(top) + 8, 20, 20});
                }
                Text(graphics, font, list->items[i], area.x + 36, top + 5);
            }
        }
        return true;
    }
    if (tag == "img_spelllist" || tag == "img_mountlist" || tag == "img_runelist") {
        // Le righe stanno dove il file mette i pulsanti `butt_list`. [Ipotesi] colori e barra.
        if (auto* select = dynamic_cast<cSelectMenu*>(&menu)) {
            const int chosen = Focused(menu, "butt_list");
            const auto* runes = dynamic_cast<const cSelectRuneMenu*>(select);
            const int shown = 7;
            // [Letto] 0x00143ab0, 0x001498f8 e 0x00147ac0: righe di 26 punti da +8; la seconda colonna a 200
            // (cavalcature) o 340 (incantesimi); per le rune intestazioni centrate e in rosso quelle scelte.
            const float column = dynamic_cast<const cSelectSpellMenu*>(select) ? 340.f : 200.f;
            for (int i = 0; i < shown; ++i) {
                const int row = select->First() + i;
                if (row >= static_cast<int>(select->Rows().size())) break;
                const float x = area.x, top = area.y + 8 + 26.f * static_cast<float>(i);
                if (i == chosen) Bar(graphics, x, top);
                const auto& entry = select->Rows()[static_cast<std::size_t>(row)];
                if (entry.code.empty()) {
                    Text(graphics, "font_system_yellow", entry.label, x + 175, top, kTextCenter);
                    continue;
                }
                const char* font = runes && runes->Chosen(row) ? "font_system_red" : "font_system";
                Text(graphics, font, entry.label, x + 10, top);
                if (!entry.detail.empty()) Text(graphics, font, entry.detail, x + column, top);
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

void DrawScrollbar(Graphics& graphics, cSageMenu& menu) {
    const Widget* bar = menu.Layout().Find("sbar_list");
    if (!bar || !bar->visible) return;
    int first = 0, total = 0, shown = 0;
    const auto take = [&](const auto& list, int rows) {
        first = list.First(), total = static_cast<int>(list.Rows().size()), shown = rows;
    };
    if (auto* details = dynamic_cast<cHeroDetailsMenu*>(&menu)) take(*details, cHeroDetailsMenu::kRows);
    else if (auto* shop = dynamic_cast<cShopMenu*>(&menu)) take(*shop, cShopMenu::kRows);
    else if (auto* tavern = dynamic_cast<cTavernMenu*>(&menu)) take(*tavern, cTavernMenu::kRows);
    else if (auto* select = dynamic_cast<cSelectMenu*>(&menu)) take(*select, 8);
    else if (auto* quests = dynamic_cast<cGetQuestMenu*>(&menu)) {
        first = bar->selection, total = static_cast<int>(quests->Rows().size()), shown = 1;
    }
    // [Verificato in gioco] frecce in cima e in fondo, cursore quadrato largo quanto la barra.
    const int x = menu.Layout().X() + bar->x, y = menu.Layout().Y() + bar->y, side = bar->width, tall = bar->height;
    // La grafica è quella del <Scroll> indicato dalla schermata.
    const auto art = [&](const char* key) { return menu.Layout().Asset(bar->graphic, key); };
    graphics.Draw(DrawImage{art("background"), x, y + side, side, tall - 2 * side});
    const bool scrolls = total > shown;
    // Nella Bottega e nelle scelte della Cittadella la freccia che non può muovere è spenta ([Verificato in gioco]).
    const bool bounded = dynamic_cast<cShopMenu*>(&menu) != nullptr || dynamic_cast<cSelectMenu*>(&menu) != nullptr;
    const bool up = scrolls && !(bounded && first <= 0), down = scrolls && !(bounded && first >= total - shown);
    graphics.Draw(DrawImage{art(up ? "dec_active" : "dec_grayed"), x, y, side, side});
    graphics.Draw(DrawImage{art(down ? "inc_active" : "inc_grayed"), x, y + tall - side, side, side});
    if (!scrolls) return;
    const int range = std::max(total - shown, 1);
    const int at = (tall - 3 * side) * std::clamp(first, 0, range) / range;
    graphics.Draw(DrawImage{art("thumb"), x, y + side + at, side, side});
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
        prefix = "butt_list", count = 7, first = [select] { return select->First(); };
    } else if (auto* tavern = dynamic_cast<cTavernMenu*>(&menu)) {
        prefix = "butt_buy", count = cTavernMenu::kRows, first = [tavern] { return tavern->First(); };
    } else if (dynamic_cast<cBuyStatsMenu*>(&menu) || dynamic_cast<cLevelUpMenu*>(&menu)) {
        // Il file non collega i pulsanti: si scorre per abilità.
        prefix = "butt_skill", count = 7, first = [] { return 0; };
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
            if (first() == before) {  // in fondo: il fuoco resta dov'è, o va sulla riga usabile più vicina
                for (int other = row - step; other >= 0 && other < count; other -= step) {
                    if (!usable(other)) continue;
                    menu.SetFocus(prefix + std::to_string(other));
                    break;
                }
                return true;
            }
            row -= step;
        }
        if (usable(row)) {
            menu.SetFocus(prefix + std::to_string(row));
            return true;
        }
    }
    return true;
}

// [Letto] 0x0014f208: una scheda della Bottega in bmp_skin_dlgmain, tre pezzi per testa, una fascia per riga di
// descrizione e il piede; poi icona, titolo, nome, prezzo e descrizione.
struct Card {
    float x, y, middle, head, step, side, icon_x, icon_y;
    std::array<float, 3> source_y, source_h, source_x, source_w;
    float left, right, name_x, name_y, price_x, price_y, lines_x, lines_y, wrap;
    std::array<const char*, 4> fonts;  // titolo, nome, prezzo, descrizione
};
constexpr Card kShown{60,  60,  285, 140, 30,  44, 33, 68, {0, 85, 103}, {85, 18, 17}, {0, 80, 280}, {80, 200, 36},
                      114, 51,  99,  57,  97,  102, 25, 137, 400,
                      {"font_small", "font_button_yellow", "font_system_gray", "font_system"}};
constexpr Card kWorn{514, 60,  207, 130, 25,  32, 35, 70, {121, 191, 206}, {70, 15, 17}, {0, 60, 188}, {60, 128, 28},
                     98,  45,  82,  61,  82,  95,  28, 127, 294,
                     {"font_small", "font_system_yellow", "font_small_gray", "font_small"}};

// [Letto] 0x0014a438: un nome più lungo del suo spazio allarga la scheda, e con lei la descrizione.
Card Widened(const Graphics& graphics, const MenuGame& game, Card card, const std::string& code, int name_room) {
    const int name = graphics.Width(card.fonts[1], game.Text("[ITEM_" + code + "_NAME]"));
    const float extra = static_cast<float>(std::max(name - name_room, 0));
    card.middle += extra;
    card.wrap += extra;
    return card;
}

void DrawCard(Graphics& graphics, const MenuGame& game, const Card& card, const std::string& title,
              const ShopItem& item, float y, int price_paid) {
    const std::vector<std::string> lines =
        graphics.Wrap(card.fonts[3], game.Text("[ITEM_" + item.code + "_POWER]"), static_cast<int>(card.wrap));
    float top = y;
    for (std::size_t band = 0; band < lines.size() + 2; ++band) {
        const int piece = band == 0 ? 0 : band <= lines.size() ? 1 : 2;
        const float tall = band == 0 ? card.head : card.step;
        float x = card.x;
        for (int column = 0; column < 3; ++column) {
            const float width = column == 0 ? card.left : column == 1 ? card.middle : card.right;
            graphics.Tinted("bmp_skin_dlgmain",
                            {card.source_x[column], card.source_y[piece], card.source_w[column], card.source_h[piece]},
                            {x, top, width, tall}, {255, 255, 255, 255}, 0);
            x += width;
        }
        top += tall;
    }
    graphics.Tinted("bmp_items", {static_cast<float>(item.icon % 10 * 50), static_cast<float>(item.icon / 10 * 50), 50, 50},
                    {card.x + card.icon_x, y + card.icon_y, card.side, card.side}, {255, 255, 255, 255}, 0);
    const float width = card.left + card.middle + card.right;
    Text(graphics, card.fonts[0], title, card.x + width / 2, y + 20, kTextCenter);
    Text(graphics, card.fonts[1], game.Text("[ITEM_" + item.code + "_NAME]"), card.x + card.name_x, y + card.name_y);
    const std::string price = game.texts ? game.texts->FormatInt("[NGOLD]", price_paid) : std::to_string(price_paid);
    Text(graphics, card.fonts[2], price, card.x + card.price_x, y + card.price_y);
    for (std::size_t i = 0; i < lines.size(); ++i) {
        Text(graphics, card.fonts[3], lines[i], card.x + card.lines_x, y + card.lines_y + 24 * static_cast<float>(i));
    }
}

// L'oggetto indicato e, accanto, quello indossato nello stesso posto.
void DrawShopCards(Graphics& graphics, const cShopMenu& shop, const MenuGame& game, const std::string& code,
                   float row_y) {
    const ShopItem* item = game.items ? FindItem(*game.items, code) : nullptr;
    if (!item) return;
    // [Verificato in gioco] le schede finiscono sopra la riga scelta, senza uscire dall'alto; in vendita i prezzi sono
    // quelli a cui il mercante paga.
    const Card shown = Widened(graphics, game, kShown, code, 320);
    const std::size_t lines =
        graphics.Wrap(shown.fonts[3], game.Text("[ITEM_" + code + "_POWER]"), static_cast<int>(shown.wrap)).size();
    const float y = std::max(kShown.y, row_y - (kShown.head + kShown.step * static_cast<float>(lines + 1) + 2));
    const int share = shop.buying() ? 1 : 4;
    DrawCard(graphics, game, shown, game.Text(shop.buying() ? "[CURRENTBUY]" : "[CURRENTSELL]"), *item, y,
             item->cost / share);
    for (const SaveEntry& owned : game.heroes.at(static_cast<std::size_t>(shop.hero())).inventory) {
        const ShopItem* worn = (owned.value & 0xff) ? FindItem(*game.items, owned.code) : nullptr;
        if (!worn || worn->location != item->location) continue;
        Card beside = Widened(graphics, game, kWorn, worn->code, 233);
        beside.x += shown.middle - kShown.middle;  // accanto a quella indicata, che può essersi allargata
        DrawCard(graphics, game, beside, game.Text("[CURRENTLOC" + std::to_string(item->location) + "]"), *worn, y,
                 worn->cost / share);
        break;
    }
}

// Il testo `key` con il numero al posto di %d, %0.0f o %0.2g. [Verificato in gioco] al massimo due decimali,
// arrotondati per eccesso a metà (3.125 -> "3.13").
std::string Number(const MenuGame& game, const std::string& key, float value) {
    const int hundredths = static_cast<int>(value * 100.0f + 0.5f);
    std::string number = std::to_string(hundredths / 100);
    if (const int rest = hundredths % 100) {
        number += '.';
        number += static_cast<char>('0' + rest / 10);
        if (rest % 10) number += static_cast<char>('0' + rest % 10);
    }
    const std::string format = game.Text(key);
    std::string text;
    for (std::size_t i = 0; i < format.size(); ++i) {
        if (format[i] != '%') {
            text += format[i];
        } else if (format.compare(i, 2, "%%") == 0) {
            text += '%';
            ++i;
        } else {
            const std::size_t end = format.find_first_of("dfg", i);
            if (end == std::string::npos) return format;
            text += number;
            i = end;
        }
    }
    return text;
}

// Gli effetti di un'abilità a un dato grado, con le curve usate in battaglia. [Verificato in gioco] su tutte e sette.
std::vector<std::string> SkillLines(const MenuGame& game, int skill, int rank) {
    static const char* const kTags[7] = {"EM", "FM", "AM", "WM", "BA", "CU", "MO"};
    std::vector<std::string> lines;
    const auto add = [&](int line, float value, const char* suffix = "") {
        lines.push_back(Number(game, std::string("[SKILL_") + kTags[skill] + "_" + std::to_string(line) + suffix + "]",
                               value));
    };
    const float turn = ChanceCurve(rank) * 0.25f, wild = turn / 2;
    const float bonus = BonusCurve(rank);
    if (skill < 4) {
        add(0, bonus);
        add(1, static_cast<float>(BaseMaxMana(rank) - BaseMaxMana(0)));
        add(2, static_cast<float>(StartingMana(rank)));
        add(3, turn);
        add(4, wild);
    } else if (skill == 4) {
        add(0, bonus);
        add(1, turn);
        add(2, wild);
    } else if (skill == 5) {
        add(0, bonus);
        add(1, bonus);
        add(2, turn);
        add(3, wild);
    } else {
        const int life = rank * 3 / 2;
        add(0, static_cast<float>(life), life == 1 ? "a" : "b");
        add(1, turn);
        add(2, wild);
        add(3, static_cast<float>(rank / 20));
    }
    return lines;
}

// [Letto] 0x00101320 e 0x00131318: il riquadro di aiuto dell'abilità scelta, grado attuale e successivo.
void DrawSkillInfo(Graphics& graphics, const cSageMenu& menu, const MenuGame& game, const SaveHero& hero, int skill,
                   float row_y) {
    static const char* const kNames[7] = {"[EARTHMASTERY]", "[FIREMASTERY]", "[AIRMASTERY]", "[WATERMASTERY]",
                                          "[BATTLE]",       "[CUNNING]",     "[MORALE]"};
    const int rank = hero.skills[static_cast<std::size_t>(skill)];
    const std::vector<std::string> now = SkillLines(game, skill, rank), next = SkillLines(game, skill, rank + 1);
    const std::string first = Number(game, "[RANKN]", static_cast<float>(rank));
    const std::string second = Number(game, "[RANKN]", static_cast<float>(rank + 1)) + " " + game.Text("[NEXTRANK]");
    int wide = 0;
    for (const auto* list : {&now, &next}) {
        for (const std::string& line : *list) wide = std::max(wide, graphics.Width("font_small", line));
    }
    // [Letto] 0x00100cf0 e 0x00130d08: al limite, al posto del grado successivo «Grado max.» e il perché.
    const auto profession = game.professions.find(hero.profession);
    const bool capped = profession != game.professions.end() &&
                        rank >= SkillCap(hero.level, profession->second.skill_cost[static_cast<std::size_t>(skill)]);
    const std::string why = game.Text(hero.level < kMaxLevel ? "[SKILL_CAP_DESC2]" : "[SKILL_CAP_DESC]");
    if (capped) wide = std::max(wide, graphics.Width("font_small", why));
    const int rows = static_cast<int>(now.size());
    const float width = static_cast<float>(wide + 12), height = static_cast<float>(capped ? 154 + 24 * rows : 130 + 48 * rows);
    // [Verificato in gioco] a sinistra, sopra la riga scelta senza uscire dall'alto.
    const float x = 60, y = std::max(60.0f, row_y - height - 2);
    graphics.Tinted("bmp_skin_buttmisc", {462, 0, 50, 50}, {x, y, width, height}, {255, 255, 255, kHelpAlpha}, 0);
    for (const SDL_FRect& edge : {SDL_FRect{x + 1, y + 1, width - 3, 2}, SDL_FRect{x + 1, y + height - 2, width - 3, 2},
                                  SDL_FRect{x + 1, y + 1, 2, height - 3}, SDL_FRect{x + width - 2, y + 1, 2, height - 3}}) {
        graphics.Fill(edge, {100, 180, 240, 255});
    }
    const float centre = x + width / 2;
    Text(graphics, "font_button", game.Text(kNames[skill]), centre, y + 6, kTextCenter);
    Text(graphics, "font_system_dark", first, centre, y + 46, kTextCenter);
    float top = y + 76;
    for (const std::string& line : now) {
        Text(graphics, "font_small", line, centre, top, kTextCenter);
        top += 24;
    }
    Text(graphics, "font_system_dark", capped ? game.Text("[SKILL_CAP]") : second, centre, top + 12, kTextCenter);
    top += 42;
    if (capped) {
        Text(graphics, "font_small", why, centre, top, kTextCenter);
        return;
    }
    for (const std::string& line : next) {
        Text(graphics, "font_small", line, centre, top, kTextCenter);
        top += 24;
    }
}

bool DrawInfo(Graphics& graphics, cSageMenu& menu, const MenuGame& game) {
    // [Ipotesi] il passaggio di livello (0x00131318) usa lo stesso riquadro del Tempio, verificato.
    const auto* temple = dynamic_cast<const cBuyStatsMenu*>(&menu);
    const auto* level = dynamic_cast<const cLevelUpMenu*>(&menu);
    if (temple || level) {
        const int skill = Focused(menu, "butt_skill");
        const Widget* button = skill < 0 || skill > 6 ? nullptr : menu.Layout().Find("butt_skill" + std::to_string(skill));
        if (!button) return false;
        const SaveHero& hero = game.heroes.at(static_cast<std::size_t>(temple ? temple->hero() : level->hero()));
        DrawSkillInfo(graphics, menu, game, hero, skill, static_cast<float>(menu.Layout().Y() + button->y));
        return true;
    }
    std::string code;
    const auto row_of = [&menu](const std::string& prefix, int first, std::size_t size) {
        const int focus = Focused(menu, prefix);
        const int row = focus < 0 ? -1 : first + focus;
        return row >= 0 && row < static_cast<int>(size) ? row : -1;
    };
    if (auto* shop = dynamic_cast<cShopMenu*>(&menu)) {
        const int row = row_of("butt_buy", shop->First(), shop->Rows().size());
        if (row >= 0) {
            const Widget* button = menu.Layout().Find("butt_buy" + std::to_string(row - shop->First()));
            DrawShopCards(graphics, *shop, game, shop->Rows()[static_cast<std::size_t>(row)].code,
                          button ? static_cast<float>(menu.Layout().Y() + button->y) : 0);
        }
        return row >= 0;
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
    const bool mount = dynamic_cast<cSelectMountMenu*>(&menu) != nullptr;
    const bool rune = dynamic_cast<cSelectRuneMenu*>(&menu) != nullptr;
    if (rune || mount || dynamic_cast<cSelectSpellMenu*>(&menu)) {
        // [Verificato in gioco] incantesimi: descrizione e dettaglio; cavalcature: la didascalia del mostro; rune: la
        // descrizione col numero della runa da sola. Il
        // riquadro è largo quanto la riga più lunga e finisce sopra la riga scelta.
        const std::string kind = rune ? "[RUNE_" : mount ? "[MONSTER_" : "[SPELL_";
        const std::string title = game.Text(kind + code + "_NAME]");
        const std::string text =
            rune ? (game.texts && game.runes ? game.texts->FormatInt(kind + code + "_DESC]", game.runes->DataOf(code))
                                             : std::string())
            : mount ? game.Text(kind + code + "_CAPT]")
                    : game.Text(kind + code + "_DESC]") + "\n" + game.Text(kind + code + "_DETL]");
        const int limit = rune ? 400 : 510;
        int wide = graphics.Width("font_system_dark", title);
        for (const std::string& line : graphics.Wrap("font_small", text, limit)) {
            wide = std::max(wide, graphics.Width("font_small", line));
        }
        const Widget* row = menu.Layout().Find(menu.Focus().empty() ? "butt_list0" : menu.Focus());
        if (!row) return false;
        graphics.HelpBox(60, static_cast<float>(menu.Layout().Y() + row->y - 4), static_cast<float>(wide + 12), title,
                         text, 5, 35, 20);
        return true;
    }
    // [Verificato in gioco] un incantesimo nell'inventario: nome, costi, ricarica, descrizione e dettaglio, al centro e
    // sopra la riga scelta.
    const auto* details = dynamic_cast<const cHeroDetailsMenu*>(&menu);
    if (const Spell* spell = details && game.spells ? game.spells->Find(code) : nullptr) {
        const SaveHero& hero = game.heroes.at(static_cast<std::size_t>(details->hero()));
        const bool own = std::any_of(hero.class_spells.begin(), hero.class_spells.end(),
                                     [&code](const ClassSpell& entry) { return entry.code == code; });
        const std::array<int, 4> cost = own ? spell->cost : SurchargedCost(spell->cost);
        const std::string title = game.Text("[SPELL_" + code + "_NAME]");
        const std::string desc = game.Text("[SPELL_" + code + "_DESC]"), detail = game.Text("[SPELL_" + code + "_DETL]");
        const int limit = std::clamp(
            std::max(graphics.Width("font_small", desc), graphics.Width("font_small", detail)) * 2 / 3, 200, 512);
        const std::string text = desc + "\n" + detail;
        int wide = graphics.Width("font_system_dark", title);
        for (const std::string& line : graphics.Wrap("font_small", text, limit)) {
            wide = std::max(wide, graphics.Width("font_small", line));
        }
        const std::string warning =
            spell->cooldown > 0 && game.texts
                ? game.texts->FormatInt(spell->cooldown == 1 ? "[COOLDOWN_N1]" : "[COOLDOWN_N2]", spell->cooldown)
                : std::string();
        const Widget* row = menu.Layout().Find(menu.Focus());
        if (!row) return false;
        const float width = static_cast<float>(wide + 12);
        graphics.HelpBox(494 - width / 2, static_cast<float>(menu.Layout().Y() + row->y - 4), width, title, text, 3, 26, 20,
                         &cost, warning);
        return true;
    }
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
    // [Letto] 0x00227868: sotto il pulsante una testa, una voce ogni `lineheight` (quella indicata con la sua
    // grafica e il suo carattere) e il fondo, dai pezzi del <Drop> della schermata.
    const auto number = [&widget](const char* key) { return std::atoi(widget.Attribute(key).c_str()); };
    const auto art = [&](const char* key) { return layout.Asset(widget.Attribute("drop"), key); };
    const int x = layout.X() + widget.x, width = widget.width, edge = number("topheight");
    // [Verificato in gioco] le voci distano quanto le righe di font_button (34), più di `lineheight`.
    const int line = std::max(number("lineheight"), 34);
    const int count = static_cast<int>(widget.items.size()), height = 2 * edge + line * count;
    int top = layout.Y() + widget.y + widget.height;
    if (top + height > 768) top = layout.Y() + widget.y - height;  // [Ipotesi] quando non sta sotto
    graphics.Draw(DrawImage{art("top"), x, top, width, edge});
    top += edge;
    for (int i = 0; i < count; ++i) {
        const bool here = i == chosen;
        graphics.Draw(DrawImage{art(here ? "center_hi" : "center"), x, top, width, line});
        graphics.Text(widget.Attribute(here ? "font_hi" : "font"), widget.items[static_cast<std::size_t>(i)],
                      x + number("leftedge"), top + 2, kTextLeft);
        top += line;
    }
    graphics.Draw(DrawImage{art("bottom"), x, top, width, edge});
}

}  // namespace wargstone::port

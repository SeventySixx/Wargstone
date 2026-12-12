// Caricamento, disposizione dei testi, disegno e spostamento col pad (cMenu).
#include <cstdio>
#include <cstdlib>
#include <filesystem>

#include "cMenu.hpp"

using namespace wargstone;

#define CHECK(condition) \
    do { \
        if (!(condition)) { std::printf("riga %d: %s\n", __LINE__, #condition); std::exit(1); } \
    } while (0)

namespace {

struct FixedMetrics : cTextMetrics {
    int Width(const std::string&, const std::string& text) const override { return static_cast<int>(text.size()) * 10; }
    int LineHeight(const std::string&) const override { return 20; }
};

}  // namespace

int main() {
    const FixedMetrics metrics;
    auto lines = LayoutText({"f", "uno due tre", 0, 0, 80, 100, kTextCenter | kTextVCenter}, metrics);
    CHECK(lines.size() == 2 && lines[0].text == "uno due" && lines[0].x == 40 && lines[0].y == 30);
    lines = LayoutText({"f", "uno due tre", 0, 0, 80, 10, kTextLeft}, metrics);
    CHECK(lines.size() == 1);
    lines = LayoutText({"f", "uno due tre", 5, 0, 80, 20, kTextRight | kTextSingleLine}, metrics);
    CHECK(lines.size() == 1 && lines[0].x == 85);

    const std::filesystem::path folder = "analysis/pak/Assets/Screens/ps2";
    if (!std::filesystem::exists(folder)) {
        std::printf("dati non estratti: controllo dei file saltato\n");
        return 0;
    }
    cMenu menu;
    CHECK(menu.Load(*LoadBinaryXml((folder / "SinglePlayerMenu.xml").string())));
    // Come nella memoria del gioco (finestre lette il 2026-12-12).
    CHECK(menu.Entry() == "butt_quest" && menu.Widgets().front().name == "icon_dark" &&
          menu.Widgets().back().name == "icon_help");
    const Widget* title = menu.Find("str_title");
    CHECK(title && title->x == 600 && title->y == 110 && title->flags == 0x804);
    CHECK(menu.Find("str_timelimit")->flags == 0x801 && menu.Find("butt_quest")->flags == 0x14);
    CHECK(menu.Neighbour("butt_quest", "down") == "butt_instantaction");
    CHECK(menu.Neighbour("butt_quest", "right").empty());
    menu.Find("butt_instantaction")->enabled = false;
    CHECK(menu.Neighbour("butt_quest", "down") == "butt_chooseopponent");
    bool button = false;
    for (const DrawCommand& command : menu.Draw()) {
        if (!command.is_text && command.image.tag == "img_buttwide_gray" && command.image.y == 245) button = true;
    }
    CHECK(button);

    int menus = 0, widgets = 0;
    for (const auto& entry : std::filesystem::directory_iterator(folder)) {
        if (entry.path().extension() != ".xml") continue;
        const auto document = LoadBinaryXml(entry.path().string());
        CHECK(document);
        cMenu any;
        if (!any.Load(*document)) continue;
        for (const Widget& widget : any.Widgets()) {
            CHECK(!widget.name.empty());
            // Ogni vicino nominato esiste.
            for (const char* direction : {"gp_up", "gp_down", "gp_left", "gp_right"}) {
                const std::string name = widget.Attribute(direction);
                if (!name.empty() && name != "null" && !any.Find(name)) {
                    std::printf("%s: %s -> %s\n", entry.path().filename().string().c_str(), widget.name.c_str(),
                                name.c_str());
                }
            }
        }
        any.Draw();
        ++menus;
        widgets += static_cast<int>(any.Widgets().size());
    }
    std::printf("menu %d, widget %d\n", menus, widgets);
    CHECK(menus >= 56);
    return 0;
}

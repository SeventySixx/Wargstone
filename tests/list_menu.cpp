// Elenca i widget di un menu nell'ordine di disegno: genere, nome, rettangolo sullo schermo, opzioni del testo.
#include <cstdio>

#include "cMenu.hpp"

using namespace wargstone;

int main(int argc, char** argv) {
    cMenu menu;
    const auto document = argc > 1 ? LoadBinaryXml(argv[1]) : std::nullopt;
    if (!document || !menu.Load(*document)) return 1;
    for (const Widget& widget : menu.Widgets()) {
        std::printf("%d %s %d %d %d %d %d\n", static_cast<int>(widget.kind), widget.name.c_str(), menu.X() + widget.x,
                    menu.Y() + widget.y, widget.width, widget.height, widget.flags);
    }
    return 0;
}

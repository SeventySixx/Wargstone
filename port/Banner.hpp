// Le fasce dei fogli `Messages*.png`: annunci che scorrono sopra la schermata ([Letto] 0x0010f548, 0x00116498).
#pragma once

#include <algorithm>
#include <vector>

#include "Graphics.hpp"

namespace wargstone::port {

struct Banner {
    float row;             // riga della fascia nel foglio, alta 100
    float x1, y1, x2, y2;  // il centro va da (x1, y1) a (x2, y2)
    double age = 0, life = 2;
    float column = 0, width = 512;  // le due «Cominci ...» si dividono una riga
};

inline void UpdateBanners(std::vector<Banner>& banners, double seconds) {
    for (Banner& banner : banners) banner.age += seconds;
    std::erase_if(banners, [](const Banner& banner) { return banner.age > banner.life; });
}

// Svaniscono nella seconda metà.
inline void DrawBannerList(Graphics& graphics, const char* sheet, const std::vector<Banner>& banners) {
    for (const Banner& banner : banners) {
        const float life = static_cast<float>(banner.age / banner.life);
        const float x = banner.x1 + (banner.x2 - banner.x1) * life, y = banner.y1 + (banner.y2 - banner.y1) * life;
        graphics.Sheet(sheet, {banner.column, banner.row, banner.width, 100},
                       {x - banner.width / 2, y - 50, banner.width, 100}, false,
                       life > 0.5f ? std::max(0.0f, 2 - 2 * life) : 1.0f);
    }
}

}  // namespace wargstone::port

// The bands of the `Messages*.png` sheets: announcements that scroll over the screen ([Read] 0x0010f548, 0x00116498).
#pragma once

#include <algorithm>
#include <vector>

#include "Graphics.hpp"

namespace wargstone::port {

struct Banner {
    float row;             // row of the band in the sheet, 100 high
    float x1, y1, x2, y2;  // the centre goes from (x1, y1) to (x2, y2)
    double age = 0, life = 2;
    float column = 0, width = 512;  // the two "Your turn ..." share a row
};

inline void UpdateBanners(std::vector<Banner>& banners, double seconds) {
    for (Banner& banner : banners) banner.age += seconds;
    std::erase_if(banners, [](const Banner& banner) { return banner.age > banner.life; });
}

// They fade out in the second half.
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

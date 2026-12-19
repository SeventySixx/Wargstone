// Port addition, chosen by the user among some mock-ups: in 16:9 the 4:3 title and menu screens do not end on a sharp
// black band; the colours of their edges go on and fade, in a soft halo.
#pragma once

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace wargstone::port {

// How much of the halo is left at `t` of the way from the screen (0) to the edge of the page (1).
inline float GlowLight(float t) { return std::pow(std::clamp(1.0f - t, 0.0f, 1.0f), 1.1f); }

// How much of the sharp edge row is left there: it gives way quickly to the blurred colours, so that no lines show.
inline float GlowSharp(float t) {
    const float left = std::clamp(1.0f - t / 0.22f, 0.0f, 1.0f);
    return left * left * (3 - 2 * left);
}

// How much of the very last column of the screen is left there: the band starts exactly as the screen ends, or the
// thin lines of the frames would stop short at the seam.
inline float GlowEdge(float t) {
    const float left = std::clamp(1.0f - t / 0.14f, 0.0f, 1.0f);
    return left * left * (3 - 2 * left);
}

// The blurred colours are the edge columns of the page, halved again and again into small textures: every halving with
// linear filtering averages four pixels, and stretching the last ones back gives the blur.
class EdgeGlow {
public:
    EdgeGlow() = default;
    EdgeGlow(const EdgeGlow&) = delete;
    EdgeGlow& operator=(const EdgeGlow&) = delete;
    ~EdgeGlow() { Release(); }

    // Before the renderer goes away.
    void Release() {
        for (auto& side : chains_) {
            for (SDL_Texture*& texture : side) SDL_DestroyTexture(texture), texture = nullptr;
        }
        for (SDL_Texture*& texture : last_) SDL_DestroyTexture(texture), texture = nullptr;
    }

    // `page` is the current render target, `scale` its pixels per point; the 4:3 screen starts `side` points from the
    // left, and as much is free on the right.
    void Draw(SDL_Renderer* renderer, SDL_Texture* page, float scale, float side, float width, float height) {
        float page_width = 0, page_height = 0;
        if (side <= 0 || !SDL_GetTextureSize(page, &page_width, &page_height) || !Make(renderer, page_height)) return;
        SDL_BlendMode blend = SDL_BLENDMODE_NONE;
        SDL_ScaleMode filter = SDL_SCALEMODE_LINEAR;
        SDL_GetTextureBlendMode(page, &blend);
        SDL_GetTextureScaleMode(page, &filter);
        SDL_SetTextureBlendMode(page, SDL_BLENDMODE_NONE);
        SDL_SetTextureScaleMode(page, SDL_SCALEMODE_LINEAR);
        for (int right = 0; right < 2; ++right) {
            const float column = right ? side + width - kStrip : side;
            const SDL_FRect edge{column * scale, 0, kStrip * scale, height * scale};
            SDL_Texture* from = page;
            const SDL_FRect* part = &edge;
            for (SDL_Texture* to : chains_[static_cast<std::size_t>(right)]) {
                SDL_SetRenderTarget(renderer, to);
                SDL_RenderTexture(renderer, from, part, nullptr);
                from = to, part = nullptr;
            }
            const SDL_FRect last{right ? (side + width) * scale - 1 : side * scale, 0, 1, height * scale};
            SDL_SetRenderTarget(renderer, last_[static_cast<std::size_t>(right)]);
            SDL_RenderTexture(renderer, page, &last, nullptr);
        }
        SDL_SetRenderTarget(renderer, page);
        SDL_SetTextureBlendMode(page, blend);
        SDL_SetTextureScaleMode(page, filter);

        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        for (int right = 0; right < 2; ++right) {
            const auto& chain = chains_[static_cast<std::size_t>(right)];
            const float seam = right ? side + width : side, out = right ? side : -side;
            Band(renderer, chain[kSoft], seam, out, height, [](float) { return SDL_FColor{1, 1, 1, 1}; });
            Band(renderer, chain[kSharp], seam, out, height, [](float t) { return SDL_FColor{1, 1, 1, GlowSharp(t)}; });
            Band(renderer, last_[static_cast<std::size_t>(right)], seam, out, height,
                 [](float t) { return SDL_FColor{1, 1, 1, GlowEdge(t)}; });
            Band(renderer, nullptr, seam, out, height, [](float t) { return SDL_FColor{0, 0, 0, 1 - GlowLight(t)}; });
        }
    }

private:
    static constexpr float kStrip = 8;  // points of the screen taken at each edge
    static constexpr int kSteps = 7, kSharp = 2, kSoft = 6, kSlices = 48;
    static constexpr int kWidths[kSteps] = {4, 2, 1, 1, 1, 1, 1};
    static constexpr int kHeights[kSteps] = {384, 192, 96, 96, 48, 24, 24};

    bool Make(SDL_Renderer* renderer, float page_height) {
        for (SDL_Texture*& texture : last_) {
            if (!texture) texture = MakeTarget(renderer, 1, static_cast<int>(page_height));
            if (!texture) return false;
        }
        for (auto& side : chains_) {
            for (int i = 0; i < kSteps; ++i) {
                SDL_Texture*& texture = side[static_cast<std::size_t>(i)];
                if (texture) continue;
                texture = MakeTarget(renderer, kWidths[i], kHeights[i]);
                if (!texture) return false;
            }
        }
        return true;
    }

    static SDL_Texture* MakeTarget(SDL_Renderer* renderer, int width, int height) {
        SDL_Texture* texture =
            SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, width, height);
        if (!texture) return nullptr;
        SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_NONE);
        SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_LINEAR);
        return texture;
    }

    // A band from the seam outwards (`out` negative to the left), with the colour and opacity that `colour` gives along
    // the way; with a texture, its column stretched.
    template <class Colour>
    static void Band(SDL_Renderer* renderer, SDL_Texture* texture, float seam, float out, float height,
                     const Colour& colour) {
        std::vector<SDL_Vertex> corners;
        std::vector<int> order;
        for (int i = 0; i <= kSlices; ++i) {
            const float t = static_cast<float>(i) / kSlices, x = seam + out * t;
            corners.push_back({{x, 0}, colour(t), {0.5f, 0}});
            corners.push_back({{x, height}, colour(t), {0.5f, 1}});
            if (i == kSlices) break;
            const int first = 2 * i;
            for (const int corner : {0, 1, 2, 2, 1, 3}) order.push_back(first + corner);
        }
        // The texture is opaque: the fade of the vertices needs blending.
        if (texture) SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
        SDL_RenderGeometry(renderer, texture, corners.data(), static_cast<int>(corners.size()), order.data(),
                           static_cast<int>(order.size()));
        if (texture) SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_NONE);
    }

    std::array<std::array<SDL_Texture*, kSteps>, 2> chains_{};
    std::array<SDL_Texture*, 2> last_{};  // the outermost column of each side
};

}  // namespace wargstone::port

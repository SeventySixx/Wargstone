// The port's graphics and fonts, read from the data extracted from the user's copy (never versioned).
#pragma once

#include <SDL3/SDL.h>

#include <array>
#include <filesystem>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "cMenu.hpp"

namespace wargstone::port {

// Opacity of the background of the "More info" boxes, chosen by the user (more transparent than before).
constexpr Uint8 kHelpAlpha = 196;

class Graphics : public cTextMetrics {
public:
    // `data`: folder with `pak/` (contents of DATA.PAK) and `png/` (converted images).
    Graphics(SDL_Renderer* renderer, std::filesystem::path data) : renderer_(renderer), data_(std::move(data)) {}
    ~Graphics() override;
    Graphics(const Graphics&) = delete;
    Graphics& operator=(const Graphics&) = delete;

    bool Load();  // Assets.xml and the language's fonts
    bool LoadLanguageFonts();

    // Start of a frame, with the clock in milliseconds for the animated graphics.
    void BeginFrame(Uint64 now);

    void Draw(const DrawImage& image);
    void Draw(const DrawText& text);
    // A PNG of the port, outside the game's data, `height` high and centred on `x`; nothing if the file is missing.
    void Logo(const std::filesystem::path& file, float x, float y, float height);
    // Port: like Cover, from a file outside the game's data.
    void Picture(const std::filesystem::path& file, const SDL_FRect& target, float alpha = 1);
    // A piece of an enlarged picture: `source` is in the pixels of the original, `original_width` wide.
    void Enlarged(const std::filesystem::path& file, SDL_FRect source, float original_width, const SDL_FRect& target,
                  float alpha);
    // The size of the crop of an `Assets.xml` image (zero if there is none).
    SDL_FPoint SourceSize(const std::string& tag) const {
        const auto image = images_.find(tag);
        return image == images_.end() ? SDL_FPoint{0, 0} : SDL_FPoint{image->second.source.w, image->second.source.h};
    }

    // From here on points (x, y) are drawn at (x*scale + dx, y*scale + dy); graphic sizes are scaled, letters are not.
    // Without arguments it goes back to normal coordinates.
    void SetTransform(float scale = 1, float dx = 0, float dy = 0) { scale_ = scale, dx_ = dx, dy_ = dy; }

    // Opacity of everything drawn from here on; without arguments it goes back to full.
    void SetFade(float fade = 1) { fade_ = fade; }

    // Primitives for the graphics drawn by the program; the crops are in logical pixels.
    void Blit(const std::string& bitmap, SDL_FRect source, const SDL_FRect& target);
    // An image chosen by the program, with the game's path (`Assets\\...\\name.png`), 256 logical points wide.
    void Picture(const std::string& path, SDL_FRect source, const SDL_FRect& target);
    // Crop in pixels of the saved image; `mirror` mirrors it, `angle` rotates it (degrees, clockwise).
    void Sheet(const std::string& path, const SDL_FRect& source, const SDL_FRect& target, bool mirror = false,
               float alpha = 1, double angle = 0);
    // A crop (logical pixels) of a bitmap, coloured and rotated.
    void Tinted(const std::string& bitmap, SDL_FRect source, const SDL_FRect& target, SDL_Color tint, double angle);
    // A particle: its coloured image (0..1), added to the background if `additive`.
    void Glow(const std::string& path, const SDL_FRect& target, const std::array<float, 4>& colour, bool additive);
    // The whole image stretched over the rectangle (backgrounds).
    void Cover(const std::string& path, const SDL_FRect& target);
    void Frame(const SDL_FRect& area, SDL_Color colour);
    // The save symbol: the two rings `anim_shieldred` and `anim_shieldgreen` one inside the other.
    void SaveIcon(const SDL_FRect& target);
    // The game's help box (dark background, light blue border, title and centred lines): `width` wide, with the base at
    // `bottom`. `first` is the first line below the top, `step` the distance between lines.
    void HelpBox(float x, float bottom, float width, const std::string& title, const std::string& text, int title_y,
                 int first, int step, const std::array<int, 4>* costs = nullptr, const std::string& warning = {});
    void Fill(const SDL_FRect& area, SDL_Color colour);
    void Line(float x1, float y1, float x2, float y2, SDL_Color colour, float width = 3);
    // A shaded disc: `colour` at the centre, transparent at the edge.
    void SoftDot(float x, float y, float radius, SDL_Color colour);
    // Single line with the alignment point at (x, y); `flags` are those of TextFlag.
    void Text(const std::string& font, const std::string& text, int x, int y, int flags = kTextLeft, float alpha = 1,
              float size = 1);  // `size` enlarges the letters around (x, y)
    // The file of a bitmap that the program replaces (portraits, backgrounds).
    void SetBitmap(const std::string& name, const std::string& path) { bitmaps_[name] = path; }
    // Who draws the program's graphics (`UserGraphic`): true if it drew it.
    using UserDraw = std::function<bool(const std::string& tag, const SDL_FRect& target)>;
    void SetUserDraw(UserDraw draw) { user_draw_ = std::move(draw); }
    // The keyboard keys to draw instead of an image (the pad buttons); none to draw the image.
    using KeyCaps = std::function<std::vector<std::string>(const std::string& tag)>;
    void SetKeyCaps(KeyCaps caps) { key_caps_ = std::move(caps); }
    // A key with its label, in the place of the icon `icon`; `keep_left` as in KeyPlace.
    void KeyCap(const std::string& label, const SDL_FRect& icon, bool keep_left = false);
    // What the image `tag` placed at `target` covers once drawn: the keys can stick out of the icon's place.
    SDL_FRect DrawnArea(const std::string& tag, const SDL_FRect& target) const;

    int Width(const std::string& font, const std::string& text) const override;
    // The words of `text` laid out in lines no wider than `width`.
    std::vector<std::string> Wrap(const std::string& font, const std::string& text, int width) const;
    int LineHeight(const std::string& font) const override;
    // Where the pen ends up after `text` (for the writing cursor).
    int Advance(const std::string& font, const std::string& text) const;
    float SheetWidth(const std::string& path);  // width in pixels of a game image, 0 if missing

private:
    struct Texture {
        SDL_Texture* handle = nullptr;
        float width = 0, height = 0;
    };
    struct Image {
        std::string bitmap;
        SDL_FRect source{};  // in logical pixels
    };
    // `<Animation>` of Assets.xml: looping frames, each with its duration in milliseconds.
    struct Animation {
        std::vector<std::pair<Image, int>> frames;
        int duration = 0;
    };
    struct Glyph {
        int x = 0, y = 0, width = 0, height = 0, leading = 0, trailing = 0;
    };
    struct Font {
        std::string file;
        SDL_Color colour{255, 255, 255, 255};
        int y_offset = 0, line_height = 0;
        std::map<char32_t, Glyph> glyphs;
        const Texture* texture = nullptr;
        std::filesystem::path image;
        int scale = 1;  // image saved at half resolution
    };

    const Texture* LoadTexture(const std::filesystem::path& file);
    const Texture* Bitmap(const std::string& name, int& scale);
    const Texture* GameFile(std::string path);
    bool LoadFonts(const std::filesystem::path& file);
    const Glyph* FindGlyph(const Font& font, char32_t code) const;
    void Missing(const std::string& what);
    void DrawMist(const SDL_FRect& target);
    SDL_Texture* save_icon_ = nullptr;
    SDL_Texture* key_cap_ = nullptr;
    // Where the drawn pixels of a letter are inside its cell, so that it can be centred on a key exactly.
    SDL_FRect GlyphInk(char32_t code, const Glyph& glyph);
    SDL_FRect LabelInk(const std::string& label);  // from the pen's start and the top of the cell
    void KeyLabel(const std::string& label, const SDL_FRect& key, float size);  // white, centred, in page points
    std::map<char32_t, SDL_FRect> key_ink_;
    SDL_Surface* key_font_ = nullptr;  // the pixels of the letters' image
    float KeyLetterSize(const std::string& label, float height) const;
    float KeySize(const std::string& label, float height) const;  // the key's width
    std::string KeyWords(std::string text) const;  // "L1", "START"... written as the keys that stand for them
    bool CrossSignAsKey(const DrawText& text);     // draws the line with a key in place of the sign
    KeyCaps key_caps_;

    SDL_FRect Map(const SDL_FRect& area) const {
        return {area.x * scale_ + dx_, area.y * scale_ + dy_, area.w * scale_, area.h * scale_};
    }
    float scale_ = 1, dx_ = 0, dy_ = 0;
    SDL_Renderer* renderer_;
    std::filesystem::path data_;
    std::map<std::filesystem::path, Texture> textures_;
    std::map<std::string, const Texture*> game_files_;  // what GameFile found for a path (nullptr: no such file)
    std::map<std::string, std::string> bitmaps_;  // name -> game path
    std::map<std::string, std::pair<float, float>> extents_;  // bitmap -> largest crop used
    std::map<std::string, Image> images_;
    std::map<std::string, Animation> animations_;
    std::map<std::string, Font> fonts_;
    std::set<std::string> missing_;
    UserDraw user_draw_;
    float text_alpha_ = 1, fade_ = 1, text_size_ = 1;
    Uint8 Faded(float alpha) const { return static_cast<Uint8>(alpha * fade_); }
    void Render(SDL_Texture* texture, const SDL_FRect* source, const SDL_FRect& target) const;
    Uint64 now_ = 0, mist_start_ = 0;
    bool mist_drawn_ = false, mist_before_ = false;
};

}  // namespace wargstone::port

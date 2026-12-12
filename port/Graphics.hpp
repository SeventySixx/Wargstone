// Grafiche e caratteri del porting, letti dai dati estratti dalla copia dell'utente (mai versionati).
#pragma once

#include <SDL3/SDL.h>

#include <filesystem>
#include <map>
#include <set>
#include <string>

#include "cMenu.hpp"

namespace wargstone::port {

class Graphics : public cTextMetrics {
public:
    // `data`: cartella con `pak/` (contenuto di DATA.PAK) e `png/` (immagini convertite).
    Graphics(SDL_Renderer* renderer, std::filesystem::path data) : renderer_(renderer), data_(std::move(data)) {}
    ~Graphics() override;
    Graphics(const Graphics&) = delete;
    Graphics& operator=(const Graphics&) = delete;

    bool Load();  // Assets.xml e i caratteri della lingua

    // Inizio di un fotogramma, con l'orologio in millisecondi per le grafiche animate.
    void BeginFrame(Uint64 now);

    void Draw(const DrawImage& image);
    void Draw(const DrawText& text);

    int Width(const std::string& font, const std::string& text) const override;
    int LineHeight(const std::string& font) const override;

private:
    struct Texture {
        SDL_Texture* handle = nullptr;
        float width = 0, height = 0;
    };
    struct Image {
        std::string bitmap;
        SDL_FRect source{};  // in pixel logici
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
        int scale = 1;  // immagine salvata a metà risoluzione
    };

    const Texture* LoadTexture(const std::filesystem::path& file);
    const Texture* Bitmap(const std::string& name, int& scale);
    bool LoadFonts(const std::filesystem::path& file);
    const Glyph* FindGlyph(const Font& font, char32_t code) const;
    void Missing(const std::string& what);
    void DrawMist(const SDL_FRect& target);

    SDL_Renderer* renderer_;
    std::filesystem::path data_;
    std::map<std::filesystem::path, Texture> textures_;
    std::map<std::string, std::string> bitmaps_;  // nome -> percorso del gioco
    std::map<std::string, std::pair<float, float>> extents_;  // bitmap -> massimo ritaglio usato
    std::map<std::string, Image> images_;
    std::map<std::string, Font> fonts_;
    std::set<std::string> missing_;
    Uint64 now_ = 0, mist_start_ = 0;
    bool mist_drawn_ = false, mist_before_ = false;
};

}  // namespace wargstone::port

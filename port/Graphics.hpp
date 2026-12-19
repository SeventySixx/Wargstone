// Grafiche e caratteri del porting, letti dai dati estratti dalla copia dell'utente (mai versionati).
#pragma once

#include <SDL3/SDL.h>

#include <array>
#include <filesystem>
#include <functional>
#include <map>
#include <set>
#include <string>

#include "cMenu.hpp"

namespace wargstone::port {

// Opacità del fondo dei riquadri «Altre info», scelta dall'utente (più trasparente di prima).
constexpr Uint8 kHelpAlpha = 196;

class Graphics : public cTextMetrics {
public:
    // `data`: cartella con `pak/` (contenuto di DATA.PAK) e `png/` (immagini convertite).
    Graphics(SDL_Renderer* renderer, std::filesystem::path data) : renderer_(renderer), data_(std::move(data)) {}
    ~Graphics() override;
    Graphics(const Graphics&) = delete;
    Graphics& operator=(const Graphics&) = delete;

    bool Load();  // Assets.xml e i caratteri della lingua
    bool LoadLanguageFonts();

    // Inizio di un fotogramma, con l'orologio in millisecondi per le grafiche animate.
    void BeginFrame(Uint64 now);

    void Draw(const DrawImage& image);
    void Draw(const DrawText& text);
    // Un PNG del porting, fuori dai dati del gioco, alto `height` e centrato su `x`; nulla se il file manca.
    void Logo(const std::filesystem::path& file, float x, float y, float height);
    // Porting: come Cover, da un file fuori dai dati del gioco.
    void Picture(const std::filesystem::path& file, const SDL_FRect& target);
    // Le misure del ritaglio di un'immagine di `Assets.xml` (zero se non c'è).
    SDL_FPoint SourceSize(const std::string& tag) const {
        const auto image = images_.find(tag);
        return image == images_.end() ? SDL_FPoint{0, 0} : SDL_FPoint{image->second.source.w, image->second.source.h};
    }

    // Da qui in poi i punti (x, y) si disegnano in (x*scale + dx, y*scale + dy); le misure delle grafiche si scalano,
    // le lettere no. Senza argomenti si torna alle coordinate normali.
    void SetTransform(float scale = 1, float dx = 0, float dy = 0) { scale_ = scale, dx_ = dx, dy_ = dy; }

    // Opacità di tutto ciò che si disegna da qui in poi; senza argomenti torna piena.
    void SetFade(float fade = 1) { fade_ = fade; }

    // Primitive per le grafiche disegnate dal programma; i ritagli sono in pixel logici.
    void Blit(const std::string& bitmap, SDL_FRect source, const SDL_FRect& target);
    // Un'immagine scelta dal programma, col percorso del gioco (`Assets\\...\\nome.png`), larga 256 punti logici.
    void Picture(const std::string& path, SDL_FRect source, const SDL_FRect& target);
    // Ritaglio in pixel dell'immagine salvata; `mirror` la specchia, `angle` la ruota (gradi, senso orario).
    void Sheet(const std::string& path, const SDL_FRect& source, const SDL_FRect& target, bool mirror = false,
               float alpha = 1, double angle = 0);
    // Un ritaglio (pixel logici) di una bitmap, colorato e ruotato.
    void Tinted(const std::string& bitmap, SDL_FRect source, const SDL_FRect& target, SDL_Color tint, double angle);
    // Una particella: la sua immagine colorata (0..1), sommata allo sfondo se `additive`.
    void Glow(const std::string& path, const SDL_FRect& target, const std::array<float, 4>& colour, bool additive);
    // L'immagine intera stesa sul rettangolo (fondi).
    void Cover(const std::string& path, const SDL_FRect& target);
    void Frame(const SDL_FRect& area, SDL_Color colour);
    // Il simbolo del salvataggio: i due anelli `anim_shieldred` e `anim_shieldgreen` uno nell'altro.
    void SaveIcon(const SDL_FRect& target);
    // Il riquadro di aiuto del gioco (fondo scuro, bordo azzurro, titolo e righe centrate): largo `width`, con la base
    // a `bottom`. `first` è la prima riga sotto la cima, `step` il passo fra le righe.
    void HelpBox(float x, float bottom, float width, const std::string& title, const std::string& text, int title_y,
                 int first, int step, const std::array<int, 4>* costs = nullptr, const std::string& warning = {});
    void Fill(const SDL_FRect& area, SDL_Color colour);
    void Line(float x1, float y1, float x2, float y2, SDL_Color colour, float width = 3);
    // Un disco sfumato: `colour` al centro, trasparente al bordo.
    void SoftDot(float x, float y, float radius, SDL_Color colour);
    // Riga singola con il punto di allineamento in (x, y); `flags` sono quelli di TextFlag.
    void Text(const std::string& font, const std::string& text, int x, int y, int flags = kTextLeft, float alpha = 1,
              float size = 1);  // `size` ingrandisce le lettere attorno a (x, y)
    // Il file di una bitmap che il programma sostituisce (ritratti, fondi).
    void SetBitmap(const std::string& name, const std::string& path) { bitmaps_[name] = path; }
    // Chi disegna le grafiche del programma (`UserGraphic`): vero se l'ha disegnata.
    using UserDraw = std::function<bool(const std::string& tag, const SDL_FRect& target)>;
    void SetUserDraw(UserDraw draw) { user_draw_ = std::move(draw); }

    int Width(const std::string& font, const std::string& text) const override;
    // Le parole di `text` disposte in righe non più larghe di `width`.
    std::vector<std::string> Wrap(const std::string& font, const std::string& text, int width) const;
    int LineHeight(const std::string& font) const override;
    // Dove arriva la penna dopo `text` (per il cursore di scrittura).
    int Advance(const std::string& font, const std::string& text) const;
    float SheetWidth(const std::string& path);  // larghezza in pixel di un'immagine del gioco, 0 se manca

private:
    struct Texture {
        SDL_Texture* handle = nullptr;
        float width = 0, height = 0;
    };
    struct Image {
        std::string bitmap;
        SDL_FRect source{};  // in pixel logici
    };
    // `<Animation>` di Assets.xml: fotogrammi in ciclo, ognuno con la sua durata in millisecondi.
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
        int scale = 1;  // immagine salvata a metà risoluzione
    };

    const Texture* LoadTexture(const std::filesystem::path& file);
    const Texture* Bitmap(const std::string& name, int& scale);
    const Texture* GameFile(std::string path);
    bool LoadFonts(const std::filesystem::path& file);
    const Glyph* FindGlyph(const Font& font, char32_t code) const;
    void Missing(const std::string& what);
    void DrawMist(const SDL_FRect& target);
    SDL_Texture* save_icon_ = nullptr;

    SDL_FRect Map(const SDL_FRect& area) const {
        return {area.x * scale_ + dx_, area.y * scale_ + dy_, area.w * scale_, area.h * scale_};
    }
    float scale_ = 1, dx_ = 0, dy_ = 0;
    SDL_Renderer* renderer_;
    std::filesystem::path data_;
    std::map<std::filesystem::path, Texture> textures_;
    std::map<std::string, std::string> bitmaps_;  // nome -> percorso del gioco
    std::map<std::string, std::pair<float, float>> extents_;  // bitmap -> massimo ritaglio usato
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

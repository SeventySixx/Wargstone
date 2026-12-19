// Il disegno segue `tools/menu_screen.py` e `tools/battle_screen.py`, confrontati col gioco.
#include "Graphics.hpp"
#include "Language.hpp"

#include <sstream>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>

#include "BinaryXml.hpp"

namespace wargstone::port {

namespace {

int Number(const XmlElement& element, const char* key) { return std::atoi(element.Attribute(key).c_str()); }

// Tutti gli elementi con quel nome, a qualunque profondità.
void Collect(const XmlElement& node, const std::string& name, std::vector<const XmlElement*>& out) {
    if (node.name == name) out.push_back(&node);
    for (const XmlElement& child : node.children) Collect(child, name, out);
}

std::vector<const XmlElement*> All(const XmlElement& node, const std::string& name) {
    std::vector<const XmlElement*> out;
    Collect(node, name, out);
    return out;
}

std::u32string Decode(const std::string& text) {
    std::u32string out;
    for (std::size_t i = 0; i < text.size();) {
        const auto first = static_cast<unsigned char>(text[i]);
        const int extra = first >= 0xF0 ? 3 : first >= 0xE0 ? 2 : first >= 0xC0 ? 1 : 0;
        char32_t code = extra ? first & (0x3F >> extra) : first;
        for (int k = 1; k <= extra && i + k < text.size(); ++k) {
            code = (code << 6) | (static_cast<unsigned char>(text[i + k]) & 0x3F);
        }
        out += code == 0xA0 ? U' ' : code;
        i += static_cast<std::size_t>(extra) + 1;
    }
    return out;
}

// Nei testi della libreria l'a capo è scritto `\n`.
std::string Unescape(std::string text) {
    for (std::size_t at = text.find("\\n"); at != std::string::npos; at = text.find("\\n", at)) {
        text.replace(at, 2, "\n");
    }
    return text;
}

}  // namespace

Graphics::~Graphics() {
    for (auto& [path, texture] : textures_) SDL_DestroyTexture(texture.handle);
    SDL_DestroyTexture(save_icon_);
}

void Graphics::Missing(const std::string& what) {
    if (missing_.insert(what).second) SDL_Log("non disegnato: %s", what.c_str());
}

const Graphics::Texture* Graphics::LoadTexture(const std::filesystem::path& file) {
    const auto found = textures_.find(file);
    if (found != textures_.end()) return &found->second;
    SDL_Surface* surface = SDL_LoadPNG(file.string().c_str());
    if (!surface) return nullptr;
    Texture texture;
    texture.handle = SDL_CreateTextureFromSurface(renderer_, surface);
    texture.width = static_cast<float>(surface->w);
    texture.height = static_cast<float>(surface->h);
    SDL_DestroySurface(surface);
    if (!texture.handle) return nullptr;
    SDL_SetTextureBlendMode(texture.handle, SDL_BLENDMODE_BLEND);
    return &textures_.emplace(file, texture).first->second;
}

// I due anelli si compongono in una tessitura a parte (alfa premoltiplicata): il verde, più piccolo, specchiato e
// sommato al rosso; poi l'insieme si posa sullo schermo.
void Graphics::SaveIcon(const SDL_FRect& target) {
    int scale = 1;
    const Texture* sheet = Bitmap("bmp_skin_battlemisc", scale);
    if (!sheet) {
        Missing("bmp_skin_battlemisc");
        return;
    }
    const int side = static_cast<int>(target.w);
    if (!save_icon_) {
        save_icon_ = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, side, side);
        if (!save_icon_) return;
        SDL_SetTextureBlendMode(save_icon_, SDL_BLENDMODE_BLEND_PREMULTIPLIED);
    }
    const SDL_BlendMode light = SDL_ComposeCustomBlendMode(
        SDL_BLENDFACTOR_SRC_ALPHA, SDL_BLENDFACTOR_ONE, SDL_BLENDOPERATION_ADD,
        SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE, SDL_BLENDOPERATION_ADD);
    SDL_Texture* previous = SDL_GetRenderTarget(renderer_);
    SDL_SetRenderTarget(renderer_, save_icon_);
    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 0);
    SDL_RenderClear(renderer_);
    SDL_SetTextureBlendMode(sheet->handle, light);
    // I fotogrammi di `anim_shieldred` e `anim_shieldgreen`: 9, di 32x32, ogni 33 punti, 90 ms l'uno.
    const float frame = static_cast<float>(now_ / 90 % 9);
    const auto ring = [&](float top, float size, SDL_FlipMode flip) {
        const SDL_FRect source{(173 + 33 * frame) / scale, top / scale, 32.0f / scale, 32.0f / scale};
        const float edge = side * (1 - size) / 2;
        const SDL_FRect area{edge, edge, side * size, side * size};
        SDL_RenderTextureRotated(renderer_, sheet->handle, &source, &area, 0, nullptr, flip);
    };
    ring(33, 1.0f, SDL_FLIP_NONE);
    ring(0, 0.62f, SDL_FLIP_HORIZONTAL);
    SDL_SetTextureBlendMode(sheet->handle, SDL_BLENDMODE_BLEND);
    SDL_SetRenderTarget(renderer_, previous);
    const SDL_FRect placed = Map(target);
    SDL_RenderTexture(renderer_, save_icon_, nullptr, &placed);
}

const Graphics::Texture* Graphics::GameFile(std::string path) {
    std::replace(path.begin(), path.end(), '\\', '/');
    if (const auto at = path.find("English/"); at != std::string::npos) path.replace(at, 8, LanguageFolder() + "/");
    const std::filesystem::path relative = path;
    // La versione in `ps2/` sostituisce l'omonima.
    for (const auto& candidate : {relative.parent_path() / "ps2" / relative.filename(), relative}) {
        const auto file = data_ / "png" / (candidate.generic_string() + ".png");
        if (std::filesystem::exists(file)) return LoadTexture(file);
    }
    return nullptr;
}

float Graphics::SheetWidth(const std::string& path) {
    const Texture* texture = GameFile(path);
    return texture ? texture->width : 0;
}

const Graphics::Texture* Graphics::Bitmap(const std::string& name, int& scale) {
    const auto found = bitmaps_.find(name);
    if (found == bitmaps_.end()) return nullptr;
    const Texture* texture = GameFile(found->second);
    if (!texture) return nullptr;
    const auto [wide, tall] = extents_[name];
    scale = wide > texture->width || tall > texture->height ? 2 : 1;
    return texture;
}

void Graphics::Render(SDL_Texture* texture, const SDL_FRect* source, const SDL_FRect& target) const {
    SDL_SetTextureAlphaMod(texture, Faded(255));
    SDL_RenderTexture(renderer_, texture, source, &target);
    SDL_SetTextureAlphaMod(texture, 255);
}

void Graphics::Blit(const std::string& bitmap, SDL_FRect source, const SDL_FRect& target) {
    int scale = 1;
    const Texture* texture = Bitmap(bitmap, scale);
    if (!texture) {
        Missing(bitmap);
        return;
    }
    const SDL_FRect placed = Map(target);
    source = {source.x / scale, source.y / scale, source.w / scale, source.h / scale};
    Render(texture->handle, &source, placed);
}

void Graphics::Picture(const std::string& path, SDL_FRect source, const SDL_FRect& target) {
    const Texture* texture = path.empty() ? nullptr : GameFile(path);
    if (!texture) {
        Missing(path.empty() ? "immagine senza nome" : path);
        return;
    }
    const float scale = texture->width < 256 ? 256 / texture->width : 1;
    const SDL_FRect placed = Map(target);
    source = {source.x / scale, source.y / scale, source.w / scale, source.h / scale};
    Render(texture->handle, &source, placed);
}

void Graphics::Sheet(const std::string& path, const SDL_FRect& source, const SDL_FRect& target, bool mirror,
                     float alpha, double angle) {
    const Texture* texture = GameFile(path);
    if (!texture) {
        Missing(path);
        return;
    }
    if (source.w <= 0 || source.h <= 0 || target.w <= 0 || target.h <= 0) return;
    const SDL_FRect placed = Map(target);
    SDL_SetTextureAlphaMod(texture->handle, Faded(alpha * 255));
    SDL_RenderTextureRotated(renderer_, texture->handle, &source, &placed, angle, nullptr,
                             mirror ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
    SDL_SetTextureAlphaMod(texture->handle, 255);
}

void Graphics::Tinted(const std::string& bitmap, SDL_FRect source, const SDL_FRect& target, SDL_Color tint,
                      double angle) {
    int scale = 1;
    const Texture* texture = Bitmap(bitmap, scale);
    if (!texture) {
        if (!bitmap.empty()) Missing(bitmap);
        return;
    }
    const SDL_FRect placed = Map(target);
    source = {source.x / scale, source.y / scale, source.w / scale, source.h / scale};
    SDL_SetTextureColorMod(texture->handle, tint.r, tint.g, tint.b);
    SDL_SetTextureAlphaMod(texture->handle, Faded(tint.a));
    SDL_RenderTextureRotated(renderer_, texture->handle, &source, &placed, angle, nullptr, SDL_FLIP_NONE);
    SDL_SetTextureColorMod(texture->handle, 255, 255, 255);
    SDL_SetTextureAlphaMod(texture->handle, 255);
}

void Graphics::Glow(const std::string& path, const SDL_FRect& target, const std::array<float, 4>& colour, bool additive) {
    std::string file = path;
    if (file.size() > 4 && file.compare(file.size() - 4, 4, ".png") != 0) file += ".png";
    const Texture* texture = GameFile(file);
    if (!texture) {
        Missing(path);
        return;
    }
    const auto part = [](float value) { return std::clamp(value, 0.0f, 1.0f); };
    const SDL_FRect placed = Map(target);
    SDL_SetTextureBlendMode(texture->handle, additive ? SDL_BLENDMODE_ADD : SDL_BLENDMODE_BLEND);
    SDL_SetTextureColorModFloat(texture->handle, part(colour[0]), part(colour[1]), part(colour[2]));
    SDL_SetTextureAlphaModFloat(texture->handle, part(colour[3]));
    SDL_RenderTexture(renderer_, texture->handle, nullptr, &placed);
    SDL_SetTextureBlendMode(texture->handle, SDL_BLENDMODE_BLEND);
    SDL_SetTextureColorMod(texture->handle, 255, 255, 255);
    SDL_SetTextureAlphaMod(texture->handle, 255);
}

std::vector<std::string> Graphics::Wrap(const std::string& font, const std::string& text, int width) const {
    std::vector<std::string> lines;
    std::istringstream paragraphs(text);
    for (std::string paragraph; std::getline(paragraphs, paragraph);) {
        std::istringstream words(paragraph);
        for (std::string word, line;;) {
            const bool more = static_cast<bool>(words >> word);
            const std::string joined = line.empty() ? word : line + " " + word;
            if (more && (line.empty() || Width(font, joined) <= width)) {
                line = joined;
                continue;
            }
            if (!line.empty()) lines.push_back(line);
            if (!more) break;
            line = word;
        }
    }
    return lines;
}

// [Letto] 0x00119858 e 0x00143ab0: ritaglio (462,0,50,50) di bmp_skin_buttmisc all'80%, bordo di 0x0023cec0.
void Graphics::HelpBox(float x, float bottom, float width, const std::string& title, const std::string& text,
                       int title_y, int first, int step, const std::array<int, 4>* costs, const std::string& warning) {
    const std::vector<std::string> lines = Wrap("font_small", text, static_cast<int>(width) - 12);
    // [Verificato in gioco] incantesimi: sotto il nome i costi e, in rosso, la ricarica.
    const int extra = (costs ? 20 : 0) + (warning.empty() ? 0 : 20);
    const float height = static_cast<float>(first + 30 + step * (static_cast<int>(lines.size()) - 1) + extra);
    const float y = std::max(0.0f, bottom - height);
    Tinted("bmp_skin_buttmisc", {462, 0, 50, 50}, {x, y, width, height}, {255, 255, 255, kHelpAlpha}, 0);
    for (const SDL_FRect& edge : {SDL_FRect{x + 1, y + 1, width - 3, 2}, SDL_FRect{x + 1, y + height - 2, width - 3, 2},
                                  SDL_FRect{x + 1, y + 1, 2, height - 3}, SDL_FRect{x + width - 2, y + 1, 2, height - 3}}) {
        Fill(edge, {100, 180, 240, 255});
    }
    const int middle = static_cast<int>(x + width / 2);
    Text("font_system_dark", title, middle, static_cast<int>(y) + title_y, kTextCenter);
    int top = static_cast<int>(y) + first;
    if (costs) {
        std::vector<std::pair<int, int>> paid;  // elemento, punti
        for (int element = 0; element < 4; ++element) {
            if ((*costs)[static_cast<std::size_t>(element)] > 0) paid.emplace_back(element, (*costs)[static_cast<std::size_t>(element)]);
        }
        float left = x + width / 2 - 25.0f * static_cast<float>(paid.size()) - 25.0f * static_cast<float>(std::max<int>(0, static_cast<int>(paid.size()) - 1));
        for (const auto& [element, amount] : paid) {
            Sheet("Assets/Skin/Skin_Dialogs_Character.png", {494, 193 + 19.0f * element, 18, 18}, {left + 8, static_cast<float>(top) + 3, 17, 17});
            Text("font_small", std::to_string(amount), static_cast<int>(left) + 28, top);
            left += 100;
        }
        top += 20;
    }
    if (!warning.empty()) {
        Text("font_small_red", warning, middle, top, kTextCenter);
        top += 20;
    }
    for (std::size_t i = 0; i < lines.size(); ++i) {
        Text("font_small", lines[i], middle, top + step * static_cast<int>(i), kTextCenter);
    }
}

void Graphics::Cover(const std::string& path, const SDL_FRect& target) {
    const Texture* texture = GameFile(path);
    if (!texture) {
        Missing(path);
        return;
    }
    // I fondi sono salvati in immagini quadrate: vale la parte in alto, con le proporzioni del rettangolo.
    const SDL_FRect source{0, 0, texture->width, std::min(texture->height, texture->width * target.h / target.w)};
    const SDL_FRect placed = Map(target);
    Render(texture->handle, &source, placed);
}

void Graphics::Picture(const std::filesystem::path& file, const SDL_FRect& target) {
    const Texture* texture = LoadTexture(file);
    if (!texture) return;
    const SDL_FRect source{0, 0, texture->width, std::min(texture->height, texture->width * target.h / target.w)};
    const SDL_FRect placed = Map(target);
    Render(texture->handle, &source, placed);
}

void Graphics::Logo(const std::filesystem::path& file, float x, float y, float height) {
    const Texture* texture = LoadTexture(file);
    if (!texture) return;
    const float width = height * texture->width / texture->height;
    Render(texture->handle, nullptr, Map({x - width / 2, y, width, height}));
}

void Graphics::Fill(const SDL_FRect& area, SDL_Color colour) {
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer_, colour.r, colour.g, colour.b, Faded(colour.a));
    const SDL_FRect placed = Map(area);
    SDL_RenderFillRect(renderer_, &placed);
}

void Graphics::Line(float x1, float y1, float x2, float y2, SDL_Color colour, float width) {
    x1 = x1 * scale_ + dx_, x2 = x2 * scale_ + dx_, y1 = y1 * scale_ + dy_, y2 = y2 * scale_ + dy_;
    width *= scale_;
    const float length = std::hypot(x2 - x1, y2 - y1);
    if (length <= 0) return;
    const float nx = (y1 - y2) / length * width / 2, ny = (x2 - x1) / length * width / 2;
    const SDL_FColor tint{colour.r / 255.0f, colour.g / 255.0f, colour.b / 255.0f, colour.a * fade_ / 255.0f};
    const SDL_Vertex corners[4] = {{{x1 + nx, y1 + ny}, tint, {}},
                                   {{x2 + nx, y2 + ny}, tint, {}},
                                   {{x2 - nx, y2 - ny}, tint, {}},
                                   {{x1 - nx, y1 - ny}, tint, {}}};
    const int order[6] = {0, 1, 2, 0, 2, 3};
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(renderer_, nullptr, corners, 4, order, 6);
}

void Graphics::SoftDot(float x, float y, float radius, SDL_Color colour) {
    constexpr int kSides = 16;
    x = x * scale_ + dx_, y = y * scale_ + dy_, radius *= scale_;
    SDL_FColor tint{colour.r / 255.0f, colour.g / 255.0f, colour.b / 255.0f, colour.a * fade_ / 255.0f};
    SDL_Vertex points[kSides + 1];
    int order[kSides * 3];
    points[0] = {{x, y}, tint, {}};
    tint.a = 0;
    for (int i = 0; i < kSides; ++i) {
        const float angle = static_cast<float>(i) * 6.2831853f / kSides;
        points[i + 1] = {{x + std::cos(angle) * radius, y + std::sin(angle) * radius}, tint, {}};
        order[i * 3] = 0, order[i * 3 + 1] = i + 1, order[i * 3 + 2] = (i + 1) % kSides + 1;
    }
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(renderer_, nullptr, points, kSides + 1, order, kSides * 3);
}

void Graphics::Frame(const SDL_FRect& area, SDL_Color colour) {
    SDL_SetRenderDrawColor(renderer_, colour.r, colour.g, colour.b, Faded(colour.a));
    const SDL_FRect placed = Map(area);
    SDL_RenderRect(renderer_, &placed);
    const SDL_FRect inner{placed.x + 1, placed.y + 1, placed.w - 2, placed.h - 2};
    SDL_RenderRect(renderer_, &inner);
}

void Graphics::Text(const std::string& font, const std::string& text, int x, int y, int flags, float alpha,
                    float size) {
    text_alpha_ = alpha;
    text_size_ = size;
    Draw(DrawText{font, text, x, y, 0, 0, flags | kTextSingleLine});
    text_alpha_ = 1;
    text_size_ = 1;
}

bool Graphics::Load() {
    const auto document = LoadBinaryXml((data_ / "pak/Assets/ps2/Assets.xml").string());
    if (!document) return false;
    for (const XmlElement* node : All(*document, "Bitmap")) bitmaps_[node->Attribute("tag")] = node->text;
    for (const XmlElement* node : All(*document, "BitmapImage")) {
        Image image{node->Attribute("bitmap"),
                    {static_cast<float>(Number(*node, "x")), static_cast<float>(Number(*node, "y")),
                     static_cast<float>(Number(*node, "width")), static_cast<float>(Number(*node, "height"))}};
        auto& [wide, tall] = extents_[image.bitmap];
        wide = std::max(wide, image.source.x + image.source.w);
        tall = std::max(tall, image.source.y + image.source.h);
        images_[node->Attribute("tag")] = std::move(image);
    }
    for (const XmlElement* node : All(*document, "Animation")) {
        const auto frames = All(*node, "Frame");
        if (frames.empty()) continue;
        // I `Frame` stanno nel file nell'ordine di `sequence`.
        Animation animation;
        for (const XmlElement* frame : frames) {
            const auto found = images_.find(frame->Attribute("image"));
            const int time = Number(*frame, "time");
            if (found == images_.end() || time <= 0) continue;
            animation.frames.emplace_back(found->second, time);
            animation.duration += time;
        }
        if (animation.frames.empty()) continue;
        images_[node->Attribute("tag")] = animation.frames.front().first;
        animations_[node->Attribute("tag")] = std::move(animation);
    }
    // StartupFont dopo: i suoi caratteri restano quelli caricati all'avvio.
    return LoadLanguageFonts();
}

bool Graphics::LoadLanguageFonts() {
    const std::filesystem::path folder = data_ / "pak" / LanguageFolder();
    return LoadFonts(folder / "ps2/Font.xml") && LoadFonts(folder / "StartupFont.xml");
}

bool Graphics::LoadFonts(const std::filesystem::path& file) {
    const auto document = LoadBinaryXml(file.string());
    if (!document) return false;
    for (const XmlElement* node : All(*document, "Font")) {
        if (node->Attribute("file").empty()) continue;
        Font font;
        const std::string source = node->Attribute("file");
        font.file = source.substr(source.find_last_of('\\') + 1);
        font.colour = {static_cast<Uint8>(Number(*node, "r")), static_cast<Uint8>(Number(*node, "g")),
                       static_cast<Uint8>(Number(*node, "b")), 255};
        font.y_offset = Number(*node, "yoffset");
        // [Verificato in memoria] il passo fra le righe è quello di Font.xml, non l'altezza dei glifi.
        const int spacing = Number(*node, "lineheight");
        for (const std::string folder : {"Assets/Fonts/ps2", "Assets/Fonts"}) {
            const auto description = LoadBinaryXml((data_ / "pak" / folder / (font.file + ".xml")).string());
            if (!description) continue;
            for (const XmlElement* data : All(*description, "FontData")) {
                if (!data->Attribute("height").empty()) font.line_height = Number(*data, "height");
                if (spacing > 0) font.line_height = spacing;
            }
            int right = 0;
            for (const XmlElement* glyph : All(*description, "Glyph")) {
                const Glyph value{Number(*glyph, "x"), Number(*glyph, "y"), Number(*glyph, "width"),
                                  Number(*glyph, "height"), Number(*glyph, "leading"), Number(*glyph, "trailing")};
                right = std::max(right, value.x + value.width);
                font.glyphs[static_cast<char32_t>(Number(*glyph, "code"))] = value;
            }
            font.texture = LoadTexture(data_ / "png" / folder / (font.file + ".png.png"));
            while (font.texture && right > font.texture->width * font.scale) font.scale *= 2;
            break;
        }
        if (!font.texture) Missing("carattere " + font.file);
        fonts_[node->Attribute("tag")] = std::move(font);
    }
    return true;
}

const Graphics::Glyph* Graphics::FindGlyph(const Font& font, char32_t code) const {
    auto found = font.glyphs.find(code);
    if (found == font.glyphs.end()) found = font.glyphs.find(U'?');
    return found == font.glyphs.end() ? nullptr : &found->second;
}

// [Letta] 0x0022cb10: il primo e l'ultimo segno sono contati a parte.
int Graphics::Advance(const std::string& font, const std::string& text) const {
    const auto found = fonts_.find(font);
    if (found == fonts_.end()) return 0;
    int pen = 0;
    bool first = true;
    for (const char32_t code : Decode(text)) {
        const Glyph* glyph = FindGlyph(found->second, code);
        if (!glyph) continue;
        pen += glyph->trailing + (first ? glyph->leading : 0);
        first = false;
    }
    return pen;
}

int Graphics::Width(const std::string& font, const std::string& text) const {
    const auto found = fonts_.find(font);
    if (found == fonts_.end()) return 0;
    const std::u32string codes = Decode(text);
    int width = 0;
    for (std::size_t i = 0; i < codes.size(); ++i) {
        const Glyph* glyph = FindGlyph(found->second, codes[i]);
        if (!glyph) continue;
        width += i == 0 ? glyph->leading + glyph->trailing
                 : i + 1 == codes.size() ? glyph->width - glyph->leading
                                         : glyph->trailing;
    }
    return width;
}

int Graphics::LineHeight(const std::string& font) const {
    const auto found = fonts_.find(font);
    return found == fonts_.end() ? 0 : found->second.line_height;
}

void Graphics::BeginFrame(Uint64 now) {
    now_ = now;
    mist_before_ = mist_drawn_;
    mist_drawn_ = false;
}

// [Letta] 0x001317b8: due strati di quattro riquadri 1566x968 di `Mist.png` (ritaglio 1, 1, 254, 254) attorno a due
// punti che girano col tempo; [Verificato] seno per x e coseno per y, orologio in millisecondi, comparsa in 1500 ms.
void Graphics::DrawMist(const SDL_FRect& target) {
    int scale = 1;
    const Texture* texture = Bitmap("bmp_mist", scale);
    if (!texture) {
        Missing("img_mist");
        return;
    }
    // [Ipotesi] la dissolvenza riparte ogni volta che la nebbia ricompare.
    if (!mist_before_ && !mist_drawn_) mist_start_ = now_;
    mist_drawn_ = true;
    const double alpha = std::min(static_cast<double>(now_ - mist_start_) / 1500.0, 1.0);
    const double time = static_cast<double>(now_) / 1000.0, pi = 3.14159265358979;
    const double first = time * 0.5, second = -time * 0.7 + pi * 1.5;
    const float points[2][2] = {
        {static_cast<float>(static_cast<int>((std::sin(first) + 1) * 783)),
         static_cast<float>(static_cast<int>((std::cos(first) + 1) * 484))},
        {static_cast<float>(static_cast<int>((std::sin(second) + 1) * 783) - 150),
         static_cast<float>(static_cast<int>((std::cos(second) + 1) * 484) - 100)}};
    SDL_SetTextureAlphaMod(texture->handle, static_cast<Uint8>(alpha * 255));
    const SDL_FRect source{1, 1, 254, 254};
    for (const auto& point : points) {
        // Porting: una tessera in più a sinistra, o in 16:9 (schermo più largo e spostato) entrano i bordi.
        for (const float left : {point[0] - 3132, point[0] - 1566, point[0]}) {
            for (const float top : {point[1] - 968, point[1]}) {
                const SDL_FRect tile = Map({target.x + left, target.y + top, 1566, 968});
                SDL_RenderTexture(renderer_, texture->handle, &source, &tile);
            }
        }
    }
}

void Graphics::Draw(const DrawImage& command) {
    std::string tag = command.tag;
    const SDL_FRect target{static_cast<float>(command.x), static_cast<float>(command.y),
                           static_cast<float>(command.width), static_cast<float>(command.height)};
    // [Ipotesi] senza la dissolvenza di 0x00157ef8: il fondo è subito pieno.
    if (tag == "img_backdrop_fading") tag = "img_backdrop";
    if (tag == "img_mist") {
        DrawMist(target);
        return;
    }
    // Le ultime due righe di `bmp_cityfull` sono quasi trasparenti: nel gioco sotto c'è il nero, non la mappa.
    if (tag == "img_city_bg" && command.height >= 768) Fill(target, {0, 0, 0, 255});
    const auto image = images_.find(tag);
    if (image == images_.end()) {
        if (tag != "img_blank" && !(user_draw_ && user_draw_(tag, target))) Missing(tag);
        return;
    }
    const Image* shown = &image->second;
    // [Ipotesi] tutte le animazioni seguono l'orologio comune: non si sa se ripartono quando il pulsante è scelto.
    if (const auto animation = animations_.find(tag); animation != animations_.end()) {
        int left = static_cast<int>(now_ % static_cast<Uint64>(animation->second.duration));
        for (const auto& [frame, time] : animation->second.frames) {
            shown = &frame;
            if ((left -= time) < 0) break;
        }
    }
    Blit(shown->bitmap, shown->source, target);
}

// [Letta] 0x0022ce78: le lettere non sono scalate; dopo la prima si arretra di `leading` e si avanza di `trailing`.
void Graphics::Draw(const DrawText& command) {
    const auto found = fonts_.find(command.font);
    if (found == fonts_.end() || !found->second.texture) return;
    const Font& font = found->second;
    DrawText text = command;
    text.text = Unescape(text.text);
    text.x = static_cast<int>(std::lround(static_cast<float>(text.x) * scale_ + dx_));
    text.y = static_cast<int>(std::lround(static_cast<float>(text.y) * scale_ + dy_));
    SDL_SetTextureColorMod(font.texture->handle, font.colour.r, font.colour.g, font.colour.b);
    SDL_SetTextureAlphaModFloat(font.texture->handle, text_alpha_ * fade_);
    for (const TextLine& line : LayoutText(text, *this)) {
        int pen = line.x;
        const int width = Width(command.font, line.text);
        if (command.flags & kTextCenter) {
            pen -= width >> 1;
        } else if (command.flags & kTextRight) {
            pen -= width;
        }
        const std::u32string codes = Decode(line.text);
        for (std::size_t i = 0; i < codes.size(); ++i) {
            const Glyph* glyph = FindGlyph(font, codes[i]);
            if (!glyph) continue;
            const float s = static_cast<float>(font.scale);
            const SDL_FRect source{glyph->x / s, glyph->y / s, glyph->width / s, glyph->height / s};
            const float left = static_cast<float>(pen - (i ? glyph->leading : 0) - text.x);
            const float top = static_cast<float>(line.y + font.y_offset - text.y);
            const SDL_FRect target{static_cast<float>(text.x) + left * text_size_,
                                   static_cast<float>(text.y) + top * text_size_,
                                   static_cast<float>(glyph->width) * text_size_,
                                   static_cast<float>(glyph->height) * text_size_};
            SDL_RenderTexture(renderer_, font.texture->handle, &source, &target);
            pen += glyph->trailing + (i == 0 ? glyph->leading : 0);
        }
    }
}

}  // namespace wargstone::port

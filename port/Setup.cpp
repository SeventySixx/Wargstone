#include "Setup.hpp"

#include <algorithm>
#include <cmath>
#include <deque>
#include <fstream>
#include <map>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

#include "Install.hpp"
#include "Language.hpp"
#include "Remaster.hpp"

namespace wargstone::port {

namespace {

constexpr float kWidth = 1024, kHeight = 768;
constexpr SDL_FRect kBox{152, 204, 720, 360};
constexpr SDL_FRect kPlay{382, 616, 260, 54};
constexpr std::size_t kLines = 11;

constexpr SDL_Color kGold{214, 176, 92, 255}, kGoldDark{120, 92, 42, 255}, kCream{236, 224, 196, 255},
    kDim{150, 138, 116, 255}, kRed{120, 28, 24, 255}, kRedLit{168, 44, 34, 255};

// Text with Windows fonts (the game's are not there yet), drawn once and kept.
class Writer {
public:
    explicit Writer(SDL_Renderer* renderer) : renderer_(renderer) {}
    ~Writer() {
        for (auto& [key, made] : cache_) SDL_DestroyTexture(made.texture);
    }
    Writer(const Writer&) = delete;
    Writer& operator=(const Writer&) = delete;

    // Centred on `x`, or starting from `x` with `left`.
    void Write(const std::string& text, int size, SDL_Color colour, float x, float y, bool left = false,
               float limit = 0) {
        if (text.empty()) return;
        const Made& made = Get(text, size);
        if (!made.texture) return;
        const float width = limit > 0 ? std::min(made.width, limit) : made.width;
        const SDL_FRect source{0, 0, width, made.height};
        const SDL_FRect target{left ? x : std::round(x - width / 2), y, width, made.height};
        SDL_SetTextureColorMod(made.texture, colour.r, colour.g, colour.b);
        SDL_RenderTexture(renderer_, made.texture, &source, &target);
    }

    // The text split between words into lines at most `limit` wide.
    std::vector<std::string> Wrap(const std::string& text, int size, float limit) {
        std::vector<std::string> lines;
        std::string line;
        for (std::size_t at = 0; at < text.size();) {
            const std::size_t space = std::min(text.find(' ', at), text.size());
            const std::string word = text.substr(at, space - at);
            const std::string longer = line.empty() ? word : line + ' ' + word;
            if (!line.empty() && Get(longer, size).width > limit) {
                lines.push_back(line);
                line = word;
            } else {
                line = longer;
            }
            at = space + 1;
        }
        if (!line.empty()) lines.push_back(line);
        return lines;
    }

private:
    struct Made {
        SDL_Texture* texture = nullptr;
        float width = 0, height = 0;
    };

    const Made& Get(const std::string& text, int size) {
        const auto key = std::make_pair(text, size);
        if (const auto found = cache_.find(key); found != cache_.end()) return found->second;
        if (cache_.size() > 200) {  // the log changes continuously
            for (auto& [old, made] : cache_) SDL_DestroyTexture(made.texture);
            cache_.clear();
        }
        return cache_.emplace(key, Render(text, size)).first->second;
    }

    Made Render(const std::string& text, int size) const {
        Made made;
#ifdef _WIN32
        const int length = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
        if (length <= 1) return made;
        std::wstring wide(static_cast<std::size_t>(length), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, wide.data(), length);
        const HDC dc = CreateCompatibleDC(nullptr);
        const HFONT font = CreateFontW(-size, 0, 0, 0, size >= 22 ? FW_BOLD : FW_NORMAL, FALSE, FALSE, FALSE,
                                       DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                                       DEFAULT_PITCH, L"Palatino Linotype");
        const HGDIOBJ old_font = SelectObject(dc, font);
        SIZE extent{};
        GetTextExtentPoint32W(dc, wide.c_str(), length - 1, &extent);
        const int width = std::clamp<int>(extent.cx + 2, 1, 2048), height = std::max<int>(extent.cy, 1);
        BITMAPINFO info{};
        info.bmiHeader = {sizeof(BITMAPINFOHEADER), width, -height, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
        void* bits = nullptr;
        const HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (bitmap) {
            const HGDIOBJ old_bitmap = SelectObject(dc, bitmap);
            SetTextColor(dc, RGB(255, 255, 255));
            SetBkMode(dc, TRANSPARENT);
            TextOutW(dc, 0, 0, wide.c_str(), length - 1);
            GdiFlush();
            // White on black becomes the opacity of a white text, then tinted.
            std::vector<std::uint32_t> pixels(static_cast<std::size_t>(width) * height);
            const auto* drawn = static_cast<const std::uint32_t*>(bits);
            for (std::size_t i = 0; i < pixels.size(); ++i) pixels[i] = (drawn[i] & 0xff) << 24 | 0xffffff;
            made.texture = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, width,
                                             height);
            if (made.texture) {
                SDL_UpdateTexture(made.texture, nullptr, pixels.data(), width * 4);
                SDL_SetTextureBlendMode(made.texture, SDL_BLENDMODE_BLEND);
                made.width = static_cast<float>(width), made.height = static_cast<float>(height);
            }
            SelectObject(dc, old_bitmap);
            DeleteObject(bitmap);
        }
        SelectObject(dc, old_font);
        DeleteObject(font);
        DeleteDC(dc);
#else
        (void)text, (void)size;
#endif
        return made;
    }

    SDL_Renderer* renderer_;
    std::map<std::pair<std::string, int>, Made> cache_;
};

void Fill(SDL_Renderer* renderer, const SDL_FRect& area, SDL_Color colour) {
    SDL_SetRenderDrawColor(renderer, colour.r, colour.g, colour.b, colour.a);
    SDL_RenderFillRect(renderer, &area);
}

SDL_FRect Grow(const SDL_FRect& area, float by) {
    return {area.x - by, area.y - by, area.w + 2 * by, area.h + 2 * by};
}

// Box with a double gold frame and studs at the corners, recalling those of the game.
void Frame(SDL_Renderer* renderer, const SDL_FRect& area, SDL_Color inside, SDL_Color edge) {
    Fill(renderer, Grow(area, 8), kGoldDark);
    Fill(renderer, Grow(area, 6), edge);
    Fill(renderer, Grow(area, 3), {24, 18, 30, 255});
    Fill(renderer, Grow(area, 1), kGoldDark);
    Fill(renderer, area, inside);
    for (const float x : {area.x - 6, area.x + area.w + 6}) {
        for (const float y : {area.y - 6, area.y + area.h + 6}) {
            Fill(renderer, {x - 8, y - 8, 16, 16}, kGoldDark);
            Fill(renderer, {x - 6, y - 6, 12, 12}, edge);
            Fill(renderer, {x - 2, y - 2, 4, 4}, {90, 30, 28, 255});
        }
    }
}

void Disc(SDL_Renderer* renderer, float cx, float cy, float radius, float alpha) {
    constexpr int kSteps = 90;
    const auto ring = [&](float inner, float outer, const auto& colour) {
        std::vector<SDL_Vertex> vertices;
        std::vector<int> indices;
        for (int i = 0; i <= kSteps; ++i) {
            const float angle = static_cast<float>(i) * 6.2831853f / kSteps;
            const SDL_FColor tint = colour(angle);
            for (const float r : {inner, outer}) {
                vertices.push_back({{cx + std::cos(angle) * r, cy + std::sin(angle) * r}, tint, {}});
            }
        }
        for (int i = 0; i < kSteps * 2; ++i) indices.insert(indices.end(), {i, i + 1, i + 2});
        SDL_RenderGeometry(renderer, nullptr, vertices.data(), static_cast<int>(vertices.size()), indices.data(),
                           static_cast<int>(indices.size()));
    };
    // The iridescent reflections of the CD turn with the angle.
    ring(radius * 0.34f, radius, [alpha](float angle) {
        const float shine = 0.55f + 0.25f * std::cos(angle * 2 + 0.8f);
        return SDL_FColor{shine + 0.12f * std::sin(angle * 3), shine + 0.12f * std::sin(angle * 3 + 2.1f),
                          shine + 0.12f * std::sin(angle * 3 + 4.2f), alpha};
    });
    ring(radius * 0.14f, radius * 0.34f, [alpha](float) { return SDL_FColor{0.62f, 0.62f, 0.68f, alpha}; });
    ring(radius, radius + 2, [alpha](float) { return SDL_FColor{0.84f, 0.69f, 0.36f, alpha}; });
}

// What the background job says to the window.
struct Job {
    std::thread thread;
    std::mutex lock;
    std::deque<std::string> lines;
    InstallProgress progress;
    std::atomic<bool> finished{false};
    bool succeeded = false;
};

// The file choice comes from another thread. It lives as long as the program: the file dialog may answer late.
struct Chosen {
    std::mutex lock;
    std::filesystem::path file;
};
Chosen chosen;

void SDLCALL Picked(void*, const char* const* files, int) {
    if (!files || !files[0]) return;
    const std::lock_guard guard(chosen.lock);
    chosen.file = std::filesystem::path(reinterpret_cast<const char8_t*>(files[0]));
}

}  // namespace

bool RunSetup(SDL_Window* window, SDL_Renderer* renderer, const SetupOptions& options) {
    SDL_Texture* logo = nullptr;
    if (SDL_Surface* surface = SDL_LoadPNG(reinterpret_cast<const char*>(options.logo.u8string().c_str()))) {
        logo = SDL_CreateTextureFromSurface(renderer, surface);
        SDL_DestroySurface(surface);
    }
    Writer writer(renderer);
    Job job;
    // The people and companies named: who created and published the game, and Sony for the console.
    const std::vector<std::string> disclaimer = writer.Wrap(
        Tr("Wargstone is an amateur project, made to preserve the original PS2 version of the game. It is "
           "not affiliated with, endorsed or supported in any way by Infinite Interactive, D3Publisher, Sony Interactive "
           "Entertainment or any other rights holder; names, trademarks and game content belong to their owners. No game "
           "data is included: to use it you need a dump of your own original disc."),
        15, 920);
    const std::string filter_name = Tr("PS2 disc image (.chd, .iso)");
    bool installed = options.installed, play = false, running = true;
    Remaster* const pictures = options.remaster;
    bool pictures_started = false, pictures_failed = false;
    const auto enlarging = [&] { return pictures && pictures->state() == Remaster::State::Running; };
    const auto give_up = [&] {
        std::error_code error;
        std::filesystem::create_directories(options.skipped.parent_path(), error);
        std::ofstream(options.skipped) << "skipped\n";
    };
    const auto skip = [&] {
        pictures->Cancel();
        give_up();
    };
    std::filesystem::path pending = options.image;

    const auto start = [&](const std::filesystem::path& image) {
        if (job.thread.joinable()) {
            if (!job.finished) return;
            job.thread.join();
        }
        job.lines.clear();
        job.finished = false;
        job.succeeded = false;
        job.progress.fraction = 0;
        job.progress.log = [&job](std::string line) {
            const std::lock_guard guard(job.lock);
            job.lines.push_back(std::move(line));
            if (job.lines.size() > kLines) job.lines.pop_front();
        };
        job.thread = std::thread([&job, image, destination = options.destination] {
            job.succeeded = InstallGame(image, destination, job.progress);
            job.finished = true;
        });
    };
    const auto busy = [&] { return job.thread.joinable() && !job.finished; };
    const auto browse = [&] {
        if (busy() || installed) return;
        static SDL_DialogFileFilter filters[1];  // must last as long as the file dialog is open
        static std::string name;
        name = filter_name;
        filters[0] = {name.c_str(), "chd;iso;bin"};
        SDL_ShowOpenFileDialog(Picked, nullptr, window, filters, 1, nullptr, false);
    };

    while (running) {
        float mouse_x = 0, mouse_y = 0;
        SDL_GetMouseState(&mouse_x, &mouse_y);
        SDL_RenderCoordinatesFromWindow(renderer, mouse_x, mouse_y, &mouse_x, &mouse_y);
        const SDL_FPoint mouse{mouse_x, mouse_y};
        for (SDL_Event event; SDL_PollEvent(&event);) {
            if (event.type == SDL_EVENT_QUIT) running = false;
            if (event.type == SDL_EVENT_DROP_FILE && event.drop.data && !busy() && !installed) {
                pending = std::filesystem::path(reinterpret_cast<const char8_t*>(event.drop.data));
            }
            const bool confirm = (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat &&
                                  (event.key.key == SDLK_RETURN || event.key.key == SDLK_SPACE)) ||
                                 (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN &&
                                  event.gbutton.button == SDL_GAMEPAD_BUTTON_SOUTH);
            if ((event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE) ||
                (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && event.gbutton.button == SDL_GAMEPAD_BUTTON_EAST &&
                 enlarging())) {
                if (enlarging()) skip();
                else running = false;
                continue;
            }
            if (event.type == SDL_EVENT_GAMEPAD_ADDED) SDL_OpenGamepad(event.gdevice.which);
            if (confirm && !enlarging()) {
                if (installed) play = true, running = false;
                else browse();
            }
            if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT) {
                if (enlarging()) {
                    if (SDL_PointInRectFloat(&mouse, &kPlay)) skip();
                } else if (installed && SDL_PointInRectFloat(&mouse, &kPlay)) play = true, running = false;
                else if (SDL_PointInRectFloat(&mouse, &kBox)) browse();
            }
        }
        {
            const std::lock_guard guard(chosen.lock);
            if (!chosen.file.empty()) pending = std::exchange(chosen.file, {});
        }
        if (!pending.empty()) start(std::exchange(pending, {}));
        const bool done = job.thread.joinable() && job.finished;  // before drawing: the log is complete
        if (job.thread.joinable() && job.finished && job.succeeded) installed = true;
        if (installed && pictures && !pictures_started) {
            pictures_started = true;
            pictures->Start();
        }
        if (pictures) pictures->Poll();
        if (pictures && pictures->state() == Remaster::State::Failed) {
            pictures->Cancel();
            pictures_failed = true;
            give_up();
        }

        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);
        for (int y = 0; y < static_cast<int>(kHeight); y += 4) {  // shaded night background
            const float t = static_cast<float>(y) / kHeight;
            Fill(renderer, {0, static_cast<float>(y), kWidth, 4},
                 {static_cast<Uint8>(22 + 26 * t), static_cast<Uint8>(16 + 6 * t), static_cast<Uint8>(40 - 20 * t),
                  255});
        }
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        if (logo) {
            float w = 0, h = 0;
            SDL_GetTextureSize(logo, &w, &h);
            const float height = 144, width = height * w / h;
            const SDL_FRect at{(kWidth - width) / 2, 24, width, height};
            SDL_RenderTexture(renderer, logo, nullptr, &at);
        }
        writer.Write("© 2026 SeventySixx", 15, kDim, 160, 170, true);  // below the start of the logo's writing
        const bool started = job.thread.joinable();
        const bool failed = started && job.finished && !job.succeeded;
        const bool over = !busy() && !installed && SDL_PointInRectFloat(&mouse, &kBox);
        Frame(renderer, kBox, over ? SDL_Color{52, 36, 56, 255} : SDL_Color{34, 24, 40, 255}, over ? kCream : kGold);
        if (enlarging()) {
            writer.Write(Tr("Preparing the remastered pictures"), 30, kCream, 512, kBox.y + 110);
            writer.Write(std::to_string(pictures->done()) + " / " + std::to_string(pictures->total()), 22, kDim, 512,
                         kBox.y + 164);
            const SDL_FRect bar{kBox.x + 24, kBox.y + kBox.h - 36, kBox.w - 48, 14};
            Fill(renderer, Grow(bar, 2), kGoldDark);
            Fill(renderer, bar, {20, 14, 24, 255});
            const float fraction = static_cast<float>(pictures->done()) / std::max(pictures->total(), 1);
            Fill(renderer, {bar.x, bar.y, bar.w * fraction, bar.h}, kGold);
        } else if (!started && options.installed) {
            Disc(renderer, 512, kBox.y + 122, 82, 1);
            writer.Write(Tr(pictures_failed ? "This graphics card may not be supported" : "Installation complete"), 30,
                         kCream, 512, kBox.y + 250);
        } else if (!started) {
            Disc(renderer, 512, kBox.y + 122, 82, 1);
            writer.Write(Tr("Drop your disc image here (.chd or .iso)"), 30, kCream, 512, kBox.y + 236);
            writer.Write(Tr("or click to choose the file"), 22, kDim, 512, kBox.y + 282);
            writer.Write(Tr("Puzzle Quest: Challenge of the Warlords - PS2, European version (SLES-54995)"), 17, kDim,
                         512, kBox.y + 326);
        } else {
            std::deque<std::string> lines;
            {
                const std::lock_guard guard(job.lock);
                lines = job.lines;
            }
            float y = kBox.y + 18;
            for (std::size_t i = 0; i < lines.size(); ++i, y += 27) {
                const bool last = i + 1 == lines.size();
                writer.Write(lines[i], 18, failed && last ? SDL_Color{240, 120, 100, 255} : last ? kCream : kDim,
                             kBox.x + 24, y, true, kBox.w - 48);
            }
            const float fraction = job.progress.fraction;
            const SDL_FRect bar{kBox.x + 24, kBox.y + kBox.h - 36, kBox.w - 48, 14};
            Fill(renderer, Grow(bar, 2), kGoldDark);
            Fill(renderer, bar, {20, 14, 24, 255});
            Fill(renderer, {bar.x, bar.y, bar.w * fraction, bar.h}, kGold);
        }
        if (installed && !enlarging() && !options.installed) {
            writer.Write(Tr("Installation complete"), 20, kGold, 512, 575);
        } else if (enlarging()) writer.Write(Tr("Skip: they can be made later from the F1 menu"), 20, kDim, 512, 575);
        else if (failed) writer.Write(Tr("Click the box to choose another file"), 20, kCream, 512, 575);
        const bool lit = installed && SDL_PointInRectFloat(&mouse, &kPlay);
        Frame(renderer, kPlay, installed ? (lit ? kRedLit : kRed) : SDL_Color{44, 38, 46, 255},
              installed ? kGold : SDL_Color{96, 88, 92, 255});
        writer.Write(Tr(enlarging() ? "Skip" : "Play"), 28, installed ? kCream : SDL_Color{120, 112, 116, 255}, 512,
                     kPlay.y + 8);
        float line_y = 688;
        for (const std::string& line : disclaimer) {
            writer.Write(line, 15, kDim, 512, line_y);
            line_y += 18;
        }

        if (!options.shot.empty() && !enlarging() && (options.image.empty() || done)) {
            if (SDL_Surface* pixels = SDL_RenderReadPixels(renderer, nullptr)) {
                SDL_SavePNG(pixels, options.shot.c_str());
                SDL_DestroySurface(pixels);
            }
            play = installed, running = false;
        }
        SDL_RenderPresent(renderer);
        SDL_Delay(10);
    }
    if (pictures) pictures->Cancel();
    if (job.thread.joinable()) {
        job.progress.cancel = true;
        job.thread.join();
    }
    SDL_DestroyTexture(logo);
    return play;
}

}  // namespace wargstone::port

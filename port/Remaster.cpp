#include "Remaster.hpp"

#include <algorithm>
#include <string>

namespace wargstone::port {

namespace {

namespace fs = std::filesystem;

constexpr const char* kProgram = "realesrgan-ncnn-vulkan.exe";
constexpr const char* kModel = "realesrgan-x4plus";  // scelto dall'utente sul confronto: resta una pittura

std::string Utf8(const fs::path& path) {
    const std::u8string text = path.u8string();
    return {text.begin(), text.end()};
}

std::vector<fs::path> Images(const fs::path& folder) {
    std::vector<fs::path> names;
    std::error_code error;
    for (const auto& entry : fs::directory_iterator(folder, error)) {
        if (entry.path().extension() == ".png") names.push_back(entry.path().filename());
    }
    std::sort(names.begin(), names.end());
    return names;
}

}  // namespace

void Remaster::Setup(const std::vector<fs::path>& tools, const fs::path& sources, fs::path output) {
    sources_ = sources;
    output_ = std::move(output);
    std::error_code error;
    for (const fs::path& folder : tools) {
#ifdef _WIN32
        if (fs::exists(folder / kProgram, error)) {
            tool_ = folder / kProgram;
            break;
        }
#endif
    }
}

fs::path Remaster::Find(const fs::path& name) const {
    std::error_code error;
    if (output_.empty() || !fs::exists(output_ / name, error)) return {};
    return output_ / name;
}

bool Remaster::Ready() const {
    const std::vector<fs::path> names = Images(sources_);
    return !names.empty() && std::all_of(names.begin(), names.end(), [this](const fs::path& name) {
        return !Find(name).empty();
    });
}

void Remaster::Start() {
    Cancel();
    std::error_code error;
    if (!output_.empty()) fs::create_directories(output_, error);
    queue_.clear();
    const std::vector<fs::path> names = Images(sources_);
    for (const fs::path& name : names) {
        if (Find(name).empty()) queue_.push_back(name);
    }
    total_ = static_cast<int>(names.size());
    done_ = total_ - static_cast<int>(queue_.size());
    if (tool_.empty() || output_.empty() || error || names.empty()) {
        state_ = State::Failed;
        return;
    }
    state_ = State::Running;
    if (queue_.empty()) state_ = State::Idle;
    else if (!Next()) state_ = State::Failed;
}

bool Remaster::Next() {
    // Si scrive con un altro nome: un'immagine a metà non deve sembrare pronta.
    partial_ = output_ / "partial.png";
    const std::string program = Utf8(tool_), input = Utf8(sources_ / queue_.back()), result = Utf8(partial_),
                      models = Utf8(tool_.parent_path() / "models");
    const char* const args[] = {program.c_str(), "-i", input.c_str(), "-o",   result.c_str(), "-m", models.c_str(),
                                "-n",            kModel, "-s",        "4", nullptr};
    process_ = SDL_CreateProcess(args, false);
    if (!process_) SDL_Log("rimasterizzazione: %s", SDL_GetError());
    return process_ != nullptr;
}

void Remaster::Poll() {
    if (state_ != State::Running || !process_) return;
    int code = 0;
    if (!SDL_WaitProcess(process_, false, &code)) return;
    SDL_DestroyProcess(process_);
    process_ = nullptr;
    std::error_code error;
    // Senza una scheda Vulkan adatta lo strumento esce con un errore o non scrive nulla.
    if (code != 0 || fs::file_size(partial_, error) == 0 || error) {
        SDL_Log("rimasterizzazione non riuscita (%d): %s", code, Utf8(queue_.back()).c_str());
        fs::remove(partial_, error);
        state_ = State::Failed;
        return;
    }
    fs::rename(partial_, output_ / queue_.back(), error);
    queue_.pop_back();
    ++done_;
    if (error) state_ = State::Failed;
    else if (queue_.empty()) state_ = State::Idle;
    else if (!Next()) state_ = State::Failed;
}

void Remaster::Cancel() {
    if (process_) {
        SDL_KillProcess(process_, true);
        SDL_WaitProcess(process_, true, nullptr);
        SDL_DestroyProcess(process_);
        process_ = nullptr;
        std::error_code error;
        fs::remove(partial_, error);
    }
    state_ = State::Idle;
}

}  // namespace wargstone::port

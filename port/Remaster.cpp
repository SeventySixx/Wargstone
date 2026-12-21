#include "Remaster.hpp"

#include <algorithm>

#ifdef _WIN32
#include <windows.h>
#endif

namespace wargstone::port {

namespace {

namespace fs = std::filesystem;

constexpr const char* kProgram = "realesrgan-ncnn-vulkan.exe";
constexpr const char* kModel = "realesrgan-x4plus";  // chosen by the user on comparison: it remains a painting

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

void Remaster::Setup(const std::vector<fs::path>& tools, const fs::path& talks, const fs::path& scenes,
                     fs::path output) {
    talks_ = talks;
    scenes_ = scenes;
    output_ = std::move(output);
    found_.clear();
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

std::vector<fs::path> Remaster::Originals() const {
    std::vector<fs::path> files;
    for (const fs::path& name : Images(talks_)) files.push_back(talks_ / name);
    for (const fs::path& name : Images(scenes_)) {
        if (Utf8(name).starts_with("Chap")) files.push_back(scenes_ / name);  // the others are publishers' logos
    }
    return files;
}

fs::path Remaster::Find(const fs::path& name) const {
    // Asked at every frame of a dialogue: the answer is kept until an image is made.
    if (const auto known = found_.find(name); known != found_.end()) return known->second;
    std::error_code error;
    fs::path result;
    if (!output_.empty() && fs::exists(output_ / name, error)) result = output_ / name;
    found_.emplace(name, result);
    return result;
}

bool Remaster::Ready() const {
    const std::vector<fs::path> files = Originals();
    return !files.empty() && std::all_of(files.begin(), files.end(), [this](const fs::path& file) {
        return !Find(file.filename()).empty();
    });
}

void Remaster::Start() {
    found_.clear();
    Cancel();
    std::error_code error;
    if (!output_.empty()) fs::create_directories(output_, error);
    queue_.clear();
    const std::vector<fs::path> files = Originals();
    for (const fs::path& file : files) {
        if (Find(file.filename()).empty()) queue_.push_back(file);
    }
    total_ = static_cast<int>(files.size());
    done_ = total_ - static_cast<int>(queue_.size());
    if (output_.empty() || error || files.empty()) Fail(Problem::Tool);
    else if (queue_.empty()) state_ = State::Idle;
    else if (tool_.empty()) Fail(Problem::Tool);
    else {
        state_ = State::Running;
        if (!Next()) Fail(Problem::Card);
    }
}

void Remaster::Fail(Problem problem) {
    problem_ = problem;
    state_ = State::Failed;
}

// SDL_CreateProcess hides the window only for "background" processes, whose exit code it however loses.
bool Remaster::Spawn(const std::vector<std::string>& args) {
#ifdef _WIN32
    // All between quotes: they are file paths (without quotes or trailing slash) and options.
    std::string line;
    for (const std::string& arg : args) line += (line.empty() ? "\"" : " \"") + arg + '"';
    std::wstring wide(static_cast<std::size_t>(MultiByteToWideChar(CP_UTF8, 0, line.c_str(), -1, nullptr, 0)), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, line.c_str(), -1, wide.data(), static_cast<int>(wide.size()));
    STARTUPINFOW startup{};
    startup.cb = sizeof startup;
    PROCESS_INFORMATION made{};
    if (!CreateProcessW(nullptr, wide.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &startup,
                        &made)) {
        SDL_Log("remaster: program not started (%lu)", GetLastError());
        return false;
    }
    CloseHandle(made.hThread);
    process_ = made.hProcess;
    return true;
#else
    (void)args;
    return false;
#endif
}

bool Remaster::Finished(int& code) {
#ifdef _WIN32
    if (!process_ || WaitForSingleObject(process_, 0) != WAIT_OBJECT_0) return false;
    DWORD status = 1;
    GetExitCodeProcess(process_, &status);
    CloseHandle(process_);
    process_ = nullptr;
    code = static_cast<int>(status);
    return true;
#else
    (void)code;
    return false;
#endif
}

bool Remaster::Next() {
    // It is written under another name: a half image must not look ready.
    partial_ = output_ / "partial.png";
    const std::string program = Utf8(tool_), input = Utf8(queue_.back()), result = Utf8(partial_),
                      models = Utf8(tool_.parent_path() / "models");
    return Spawn({program, "-i", input, "-o", result, "-m", models, "-n", kModel, "-s", "4"});
}

void Remaster::Poll() {
    int code = 0;
    if (!Finished(code)) return;
    std::error_code error;
    // Without a suitable Vulkan card the tool exits with an error or writes nothing.
    if (code != 0 || fs::file_size(partial_, error) == 0 || error) {
        SDL_Log("remaster failed (%d): %s", code, Utf8(queue_.back()).c_str());
        fs::remove(partial_, error);
        Fail(Problem::Card);
        return;
    }
    fs::rename(partial_, output_ / queue_.back().filename(), error);
    found_.clear();
    queue_.pop_back();
    ++done_;
    if (error) Fail(Problem::Card);
    else if (queue_.empty()) state_ = State::Idle;
    else if (!Next()) Fail(Problem::Card);
}

void Remaster::Cancel() {
    if (process_) {
#ifdef _WIN32
        TerminateProcess(process_, 1);
        WaitForSingleObject(process_, INFINITE);
        CloseHandle(process_);
#endif
        process_ = nullptr;
        std::error_code error;
        if (state_ == State::Running) fs::remove(partial_, error);
    }
    state_ = State::Idle;
}

}  // namespace wargstone::port

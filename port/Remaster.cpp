#include "Remaster.hpp"

#include <algorithm>
#include <cstring>
#include <fstream>

#ifdef _WIN32
#include <windows.h>
#include <bcrypt.h>
#endif

namespace wargstone::port {

namespace {

namespace fs = std::filesystem;

constexpr const char* kProgram = "realesrgan-ncnn-vulkan.exe";
constexpr const char* kModel = "realesrgan-x4plus";  // scelto dall'utente sul confronto: resta una pittura

// Il rilascio ufficiale (v0.2.5.0 di xinntao/Real-ESRGAN): dimensione e SHA-256 di quello provato.
constexpr const char* kUrl =
    "https://github.com/xinntao/Real-ESRGAN/releases/download/v0.2.5.0/realesrgan-ncnn-vulkan-20220424-windows.zip";
constexpr std::uintmax_t kBytes = 45474481;
constexpr const char* kSha256 = "abc02804e17982a3be33675e4d471e91ea374e65b70167abc09e31acb412802d";
// I soli file che si estraggono (mai `vcomp140d.dll`); il programma per ultimo: la sua presenza dice «installato».
constexpr const char* kFiles[] = {"models/realesrgan-x4plus.bin", "models/realesrgan-x4plus.param", "vcomp140.dll",
                                  kProgram};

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

// `curl` e `tar` di Windows (dal 10 in poi), per percorso intero: non si cercano nel PATH.
fs::path SystemTool(const char* name) {
#ifdef _WIN32
    wchar_t folder[MAX_PATH];
    const UINT length = GetSystemDirectoryW(folder, MAX_PATH);
    if (length > 0 && length < MAX_PATH) return fs::path(folder) / name;
#endif
    return {};
}

std::string Sha256(const fs::path& file) {
    std::string text;
#ifdef _WIN32
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    std::ifstream in(file, std::ios::binary);
    if (!in || BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0) return text;
    if (BCryptCreateHash(algorithm, &hash, nullptr, 0, nullptr, 0, 0) == 0) {
        std::vector<char> block(1 << 20);
        bool ok = true;
        while (ok && in) {
            in.read(block.data(), static_cast<std::streamsize>(block.size()));
            ok = BCryptHashData(hash, reinterpret_cast<PUCHAR>(block.data()), static_cast<ULONG>(in.gcount()), 0) == 0;
        }
        unsigned char digest[32];
        if (ok && BCryptFinishHash(hash, digest, sizeof digest, 0) == 0) {
            for (const unsigned char byte : digest) {
                text += "0123456789abcdef"[byte >> 4];
                text += "0123456789abcdef"[byte & 15];
            }
        }
        BCryptDestroyHash(hash);
    }
    BCryptCloseAlgorithmProvider(algorithm, 0);
#endif
    return text;
}

}  // namespace

void Remaster::Setup(const std::vector<fs::path>& tools, fs::path download, const fs::path& sources, fs::path output) {
    download_ = std::move(download);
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
    if (output_.empty() || error || names.empty()) Fail(Problem::Tool);
    else if (queue_.empty()) state_ = State::Idle;
    else if (!tool_.empty()) Upscale();
    else if (!download_.empty() && !SystemTool("curl.exe").empty()) state_ = State::Confirm;
    else Fail(Problem::Tool);
}

void Remaster::Upscale() {
    state_ = State::Running;
    if (!Next()) Fail(Problem::Card);
}

void Remaster::Fail(Problem problem) {
    problem_ = problem;
    state_ = State::Failed;
}

// SDL_CreateProcess nasconde la finestra solo ai processi "in background", di cui però perde il codice d'uscita.
bool Remaster::Spawn(const std::vector<std::string>& args) {
#ifdef _WIN32
    // Tutti fra virgolette: sono percorsi di file (senza virgolette né barra finale) e opzioni.
    std::string line;
    for (const std::string& arg : args) line += (line.empty() ? "\"" : " \"") + arg + '"';
    std::wstring wide(static_cast<std::size_t>(MultiByteToWideChar(CP_UTF8, 0, line.c_str(), -1, nullptr, 0)), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, line.c_str(), -1, wide.data(), static_cast<int>(wide.size()));
    STARTUPINFOW startup{};
    startup.cb = sizeof startup;
    PROCESS_INFORMATION made{};
    if (!CreateProcessW(nullptr, wide.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &startup,
                        &made)) {
        SDL_Log("rimasterizzazione: programma non avviato (%lu)", GetLastError());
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

void Remaster::Download() {
    if (state_ != State::Confirm) return;
    // Si lavora in una cartella a parte: uno scaricamento a metà non deve sembrare installato.
    staging_ = download_;
    staging_ += ".partial";
    std::error_code error;
    fs::remove_all(staging_, error);
    fs::create_directories(staging_, error);
    state_ = State::Downloading;
    if (error || !Spawn({Utf8(SystemTool("curl.exe")), "--location", "--fail", "--silent", "--show-error",
                         "--proto", "=https", "--connect-timeout", "20", "--speed-limit", "1", "--speed-time", "60",
                         "--output", Utf8(staging_ / "tool.zip"), kUrl})) {
        Fail(Problem::Download);
    }
}

int Remaster::downloaded() const {
    std::error_code error;
    const std::uintmax_t size = fs::file_size(staging_ / "tool.zip", error);
    return error ? 0 : static_cast<int>(std::min<std::uintmax_t>(size * 100 / kBytes, 100));
}

void Remaster::Extract() {
    const fs::path archive = staging_ / "tool.zip";
    if (Sha256(archive) != kSha256) {
        SDL_Log("rimasterizzazione: l'archivio scaricato non e' quello atteso");
        Fail(Problem::Download);
        return;
    }
    std::vector<std::string> args{Utf8(SystemTool("tar.exe")), "-xf", Utf8(archive), "-C", Utf8(staging_)};
    args.insert(args.end(), std::begin(kFiles), std::end(kFiles));
    state_ = State::Extracting;
    if (!Spawn(args)) Fail(Problem::Download);
}

void Remaster::Install() {
    std::error_code error;
    fs::create_directories(download_ / "models", error);
    for (const char* file : kFiles) {
        if (!error) fs::rename(staging_ / file, download_ / file, error);
    }
    if (error) {
        SDL_Log("rimasterizzazione: strumento non installato: %s", error.message().c_str());
        Fail(Problem::Download);
        return;
    }
    fs::remove_all(staging_, error);
    tool_ = download_ / kProgram;
    Upscale();
}

bool Remaster::Next() {
    // Si scrive con un altro nome: un'immagine a metà non deve sembrare pronta.
    partial_ = output_ / "partial.png";
    const std::string program = Utf8(tool_), input = Utf8(sources_ / queue_.back()), result = Utf8(partial_),
                      models = Utf8(tool_.parent_path() / "models");
    return Spawn({program, "-i", input, "-o", result, "-m", models, "-n", kModel, "-s", "4"});
}

void Remaster::Poll() {
    int code = 0;
    if (!Finished(code)) return;
    if (state_ == State::Downloading || state_ == State::Extracting) {
        if (code != 0) {
            SDL_Log("rimasterizzazione: strumento non scaricato (%d)", code);
            Fail(Problem::Download);
        } else if (state_ == State::Downloading) {
            Extract();
        } else {
            Install();
        }
        return;
    }
    std::error_code error;
    // Senza una scheda Vulkan adatta lo strumento esce con un errore o non scrive nulla.
    if (code != 0 || fs::file_size(partial_, error) == 0 || error) {
        SDL_Log("rimasterizzazione non riuscita (%d): %s", code, Utf8(queue_.back()).c_str());
        fs::remove(partial_, error);
        Fail(Problem::Card);
        return;
    }
    fs::rename(partial_, output_ / queue_.back(), error);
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
    std::error_code error;
    if (!staging_.empty()) fs::remove_all(staging_, error);
    state_ = State::Idle;
}

}  // namespace wargstone::port

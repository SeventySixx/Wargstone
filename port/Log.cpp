#include "Log.hpp"

#include <SDL3/SDL.h>

#include <cstdlib>
#include <ctime>
#include <exception>
#include <fstream>
#include <mutex>
#include <string>

#ifdef _WIN32
#include <windows.h>
#endif

namespace wargstone::port {

namespace {

constexpr std::size_t kLimit = 2 * 1024 * 1024;  // a message repeated at every frame must not fill the disk

std::ofstream file;
std::mutex lock;
std::size_t written = 0;
std::string home;
SDL_LogOutputFunction console = nullptr;

void Write(const std::string& message) {
    const std::lock_guard guard(lock);
    if (!file.is_open() || written > kLimit) return;
    std::string line = message;
    for (std::size_t at = 0; !home.empty() && (at = line.find(home, at)) != std::string::npos; ++at) {
        line.replace(at, home.size(), "~");
    }
    char clock[16] = "";
    const std::time_t now = std::time(nullptr);
    std::strftime(clock, sizeof clock, "%H:%M:%S", std::localtime(&now));
    file << clock << ' ' << line << '\n' << std::flush;  // at once: after a crash nothing is left to flush
    written += line.size();
}

void SDLCALL Output(void*, int category, SDL_LogPriority priority, const char* message) {
    Write(message);
    if (console) console(nullptr, category, priority, message);
}

#ifdef _WIN32
LONG WINAPI Crashed(EXCEPTION_POINTERS* info) {
    // A C++ exception nobody catches: left to the terminate handler, which has its message.
    if (info->ExceptionRecord->ExceptionCode == 0x20474343) return EXCEPTION_CONTINUE_SEARCH;
    // The address inside the module is what llvm-symbolizer takes.
    const void* address = info->ExceptionRecord->ExceptionAddress;
    HMODULE module = nullptr;
    char name[MAX_PATH] = "?";
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           static_cast<LPCSTR>(address), &module)) {
        GetModuleFileNameA(module, name, MAX_PATH);
    }
    const std::string path = name;
    char text[160];
    std::snprintf(text, sizeof text, "crash: exception 0x%08lX at offset 0x%llX of ", info->ExceptionRecord->ExceptionCode,
                  static_cast<unsigned long long>(static_cast<const char*>(address) - reinterpret_cast<const char*>(module)));
    Write(text + path.substr(path.find_last_of('\\') + 1));
    return EXCEPTION_CONTINUE_SEARCH;  // Windows ends the program as it would have
}
#endif

[[noreturn]] void Terminated() {
    if (const std::exception_ptr error = std::current_exception()) {
        try {
            std::rethrow_exception(error);
        } catch (const std::exception& problem) {
            Write(std::string("uncaught exception: ") + problem.what());
        } catch (...) {
            Write("uncaught exception");
        }
    } else {
        Write("terminated");
    }
    std::abort();
}

}  // namespace

LogFile::LogFile(const std::filesystem::path& folder) {
    if (folder.empty()) return;
    std::error_code error;
    std::filesystem::create_directories(folder, error);
    std::filesystem::rename(folder / "wargstone.log", folder / "wargstone.old.log", error);
    file.open(folder / "wargstone.log", std::ios::trunc);
    if (!file) return;
#ifdef _WIN32
    if (const char* profile = std::getenv("USERPROFILE")) home = profile;
    SetUnhandledExceptionFilter(Crashed);
#else
    if (const char* profile = std::getenv("HOME")) home = profile;
#endif
    console = SDL_GetDefaultLogOutputFunction();
    SDL_SetLogOutputFunction(Output, nullptr);
    std::set_terminate(Terminated);
}

LogFile::~LogFile() {
    if (!file.is_open()) return;
    Write("end");
    SDL_SetLogOutputFunction(console, nullptr);
    file.close();
}

}  // namespace wargstone::port

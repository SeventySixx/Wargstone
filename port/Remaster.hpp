// Port addition: the dialogue backgrounds and the paintings of the story scenes enlarged with Real-ESRGAN (`realesrgan-ncnn-vulkan`). The tool does not come
// with the game: on first use, with the player's consent, it is downloaded from the official release. The images are
// generated on the player's PC, from their data, and are not distributed.
#pragma once

#include <SDL3/SDL.h>

#include <filesystem>
#include <string>
#include <vector>

namespace wargstone::port {

class Remaster {
public:
    // How much of the enlarged picture is laid over the original one: the user's choice, a softer effect.
    static constexpr float kShare = 0.4f;
    // Confirm: the tool is missing and consent to download it is awaited.
    enum class State { Idle, Confirm, Downloading, Extracting, Running, Failed };
    enum class Problem { Tool, Download, Card };  // why we are in Failed

    Remaster() = default;
    Remaster(const Remaster&) = delete;
    Remaster& operator=(const Remaster&) = delete;
    ~Remaster() { Cancel(); }

    // `tools`: the folders where to look for the tool; `download`: where to put it if downloaded (empty: not
    // downloaded); `talks` and `scenes`: the folders with the original PNGs (of the scenes only the chapters' paintings
    // are taken); `output`: where the new ones end up (empty: nothing is processed).
    void Setup(const std::vector<std::filesystem::path>& tools, std::filesystem::path download,
               const std::filesystem::path& talks, const std::filesystem::path& scenes, std::filesystem::path output);
    bool Ready() const;  // every original has its enlarged version
    // Processes the missing ones, one image per process. The outcome is seen from state().
    void Start();
    void Download();  // the consent given in Confirm
    void Poll();
    void Cancel();  // stops download and processing, or closes the request and the error
    State state() const { return state_; }
    Problem problem() const { return problem_; }
    int downloaded() const;  // download percentage
    int done() const { return done_; }
    int total() const { return total_; }
    // The enlarged version of `name` (name of the original file), or empty if there is none.
    std::filesystem::path Find(const std::filesystem::path& name) const;

private:
    std::vector<std::filesystem::path> Originals() const;
    bool Next();  // starts the next image
    void Upscale();
    // The program starts without a console window, even if the game has none of its own.
    bool Spawn(const std::vector<std::string>& args);
    bool Finished(int& code);  // true when the started program has exited
    void Fail(Problem problem);
    void Extract();  // checks the downloaded archive and extracts the needed files
    void Install();

    std::filesystem::path tool_, download_, staging_, talks_, scenes_, output_, partial_;
    Problem problem_ = Problem::Tool;
    std::vector<std::filesystem::path> queue_;
    void* process_ = nullptr;  // Windows HANDLE
    State state_ = State::Idle;
    int done_ = 0, total_ = 0;
};

}  // namespace wargstone::port

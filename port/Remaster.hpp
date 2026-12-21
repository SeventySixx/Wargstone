// Port addition: the dialogue backgrounds and the paintings of the story scenes enlarged with Real-ESRGAN
// (`realesrgan-ncnn-vulkan`), which comes with the package in `upscaler/`. The images are generated on the player's PC,
// from their data, and are not distributed.
#pragma once

#include <SDL3/SDL.h>

#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace wargstone::port {

class Remaster {
public:
    // How much of the enlarged picture is laid over the original one: the user's choice, a softer effect.
    static constexpr float kShare = 0.4f;
    enum class State { Idle, Running, Failed };
    enum class Problem { Tool, Card };  // why we are in Failed

    Remaster() = default;
    Remaster(const Remaster&) = delete;
    Remaster& operator=(const Remaster&) = delete;
    ~Remaster() { Cancel(); }

    // `tools`: the folders where to look for the tool; `talks` and `scenes`: the folders with the original PNGs (of the
    // scenes only the chapters' paintings are taken); `output`: where the new ones end up (empty: nothing is
    // processed).
    void Setup(const std::vector<std::filesystem::path>& tools, const std::filesystem::path& talks,
               const std::filesystem::path& scenes, std::filesystem::path output);
    bool Available() const { return !tool_.empty() && !output_.empty(); }
    bool Ready() const;  // every original has its enlarged version
    // Processes the missing ones, one image per process. The outcome is seen from state().
    void Start();
    void Poll();
    void Cancel();  // stops the processing, or closes the error
    State state() const { return state_; }
    Problem problem() const { return problem_; }
    int done() const { return done_; }
    int total() const { return total_; }
    // The enlarged version of `name` (name of the original file), or empty if there is none.
    std::filesystem::path Find(const std::filesystem::path& name) const;

private:
    std::vector<std::filesystem::path> Originals() const;
    bool Next();  // starts the next image
    // The program starts without a console window, even if the game has none of its own.
    bool Spawn(const std::vector<std::string>& args);
    bool Finished(int& code);  // true when the started program has exited
    void Fail(Problem problem);

    mutable std::map<std::filesystem::path, std::filesystem::path> found_;  // Find(): the answers (empty: none)
    std::filesystem::path tool_, talks_, scenes_, output_, partial_;
    Problem problem_ = Problem::Tool;
    std::vector<std::filesystem::path> queue_;
    void* process_ = nullptr;  // Windows HANDLE
    State state_ = State::Idle;
    int done_ = 0, total_ = 0;
};

}  // namespace wargstone::port

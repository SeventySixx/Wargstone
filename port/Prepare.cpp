#include "Prepare.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <string>

#include "Install.hpp"
#include "Language.hpp"
#include "Remaster.hpp"

namespace wargstone::port {

namespace {

// To be raised when what the installation writes changes, so that a new release installs again.
constexpr const char* kLayout = "1";
constexpr float kInstallShare = 0.8f;  // of the progress bar, when the pictures follow

std::filesystem::path Marker(const std::filesystem::path& data) { return data / "prepared.txt"; }

void Report(float fraction, const std::string& text) {
    std::printf("progress %.3f %s\n", static_cast<double>(std::clamp(fraction, 0.0f, 1.0f)), text.c_str());
    std::fflush(stdout);
}

}  // namespace

bool Prepared(const std::filesystem::path& data) {
    std::ifstream in(Marker(data));
    std::string layout;
    return (in >> layout) && layout == kLayout && HasGameData(data);
}

int Prepare(const PrepareOptions& options) {
    const bool enlarge = options.remaster && options.remaster->Available();
    const bool installing = !Prepared(options.data);
    if (!installing && (!enlarge || options.remaster->Ready())) {
        Report(1, "Already built");
        return 0;
    }
    const float share = enlarge ? kInstallShare : 1.0f;
    // Data put there by the game's own window have no marker: they are good as they are.
    std::error_code error;
    if (installing && !(HasGameData(options.data) && !std::filesystem::exists(Marker(options.data), error))) {
        if (options.image.empty()) {
            std::printf("%s\n", Tr("Choose the image of your disc (PAL, SLES-54995).").c_str());
            return 1;
        }
        InstallProgress progress;
        std::string last;
        progress.log = [&](std::string line) {
            last = std::move(line);
            Report(progress.fraction * share, last);
        };
        if (!InstallGame(options.image, options.data, progress)) {
            if (progress.bad_image) {
                std::printf("wrong-input game %s\n", last.c_str());
            } else {
                std::printf("%s\n", last.c_str());
            }
            return 1;
        }
    }
    if (enlarge && !options.remaster->Ready()) {
        Remaster& pictures = *options.remaster;
        pictures.Start();
        int reported = -1;
        while (pictures.state() == Remaster::State::Running) {
            if (pictures.done() != reported) {
                reported = pictures.done();
                const float part = pictures.total() ? static_cast<float>(reported) / static_cast<float>(pictures.total()) : 0;
                Report(share + (1 - share) * part, Tr("Preparing the remastered pictures") + " " + std::to_string(reported) +
                                                       " / " + std::to_string(pictures.total()));
            }
            SDL_Delay(100);
            pictures.Poll();
        }
        if (pictures.state() == Remaster::State::Failed) {
            SDL_Log("remaster: not made, the original pictures are used");
            pictures.Cancel();
        }
    }
    std::ofstream out(Marker(options.data), std::ios::trunc);
    out << kLayout << '\n';
    if (!out.flush()) {
        std::printf("%s\n", Tr("Cannot write: is the drive full?").c_str());
        return 1;
    }
    Report(1, Tr("Installation complete"));
    return 0;
}

}  // namespace wargstone::port

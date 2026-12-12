// Impostazioni di partenza e guadagno dei volumi.
#include <cstdio>

#include "cOptionsManager.hpp"

using namespace wargstone;

static_assert(VolumeGain(0) == 0.0f && VolumeGain(5) == 1.0f && VolumeGain(9) == 1.0f && VolumeGain(-1) == 0.0f);
static_assert(VolumeGain(4) == 0.8f);

int main() {
    const cOptionsManager options;
    if (options.music_volume != 4 || options.sfx_volume != 4 || !options.tutorials) return 1;
    std::printf("impostazioni: tutto bene\n");
    return 0;
}

// MPEG-2 video decoder (ISO/IEC 13818-2, Main profile, 4:2:0, frame pictures) for the `.pss` movies. Replaces
// libmpeg/IPU of the PS2 (`docs/public/TECHNICAL_NOTES.md`). Written from the standard, not from the game's code; the code
// tables are in `Mpeg2Tables.inc`. Does not handle: field pictures, dual prime, scalability, 4:2:2/4:4:4.
#pragma once

#include <cstdint>
#include <memory>
#include <vector>

namespace wargstone {

struct YuvFrame {
    int width = 0;   // coded dimensions (multiples of 16); `y` has stride `width`
    int height = 0;
    std::vector<std::uint8_t> y;  // width * height
    std::vector<std::uint8_t> u;  // (width / 2) * (height / 2)
    std::vector<std::uint8_t> v;
};

class Mpeg2Decoder {
public:
    // `stream`: video elementary stream (sequence of start codes and data).
    explicit Mpeg2Decoder(std::vector<std::uint8_t> stream);
    ~Mpeg2Decoder();
    Mpeg2Decoder(const Mpeg2Decoder&) = delete;
    Mpeg2Decoder& operator=(const Mpeg2Decoder&) = delete;

    // The next frame in display order; nullptr at the end. Throws std::runtime_error if the stream is corrupt or uses
    // unsupported features.
    std::shared_ptr<const YuvFrame> Next();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace wargstone

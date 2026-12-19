// Illustrated scenes (`Assets/CutScenes/*.xml` plus the texts `<language>/CutScenes/*.xml`). The original class is
// cCutScene (RTTI); method and field names are ours. Drawing images and text is left to whoever uses the module.
#pragma once

#include <string>
#include <vector>

#include "BinaryXml.hpp"

namespace wargstone {

struct SlideRect {
    int x = 0, y = 0, width = 0, height = 0;
};

struct SlideImage {
    int id = 0;
    std::string file;  // the whole image
    SlideRect source;  // in the image's logical coordinates (the textures on disc are at half resolution)
};

// [Read] 0x001e2ca8: every parameter is a point at instant 0 (default value), the keys, and the last value written
// repeated at the end.
struct SlideKey {
    int time = 0;
    float value = 0;
};

struct SlideDisplay {
    int image = 0, start = 0, duration = 0;
    int width = 0, height = 0;  // those of the image if the file does not give them
    std::vector<SlideKey> x, y, angle, scale, alpha;
};

struct SlideDraw {
    const SlideImage* image = nullptr;
    int x = 0, y = 0, width = 0, height = 0;
    float angle = 0;  // radians
    float alpha = 1;
};

struct SlideText {
    int time = 0, duration = 0;
    std::string text;
};

class cCutScene {
public:
    // [Read] 0x001e1a10 (slides) and 0x001e0430 (texts and voice).
    bool Load(const XmlElement& slides, const XmlElement& texts);

    // [Read] 0x001e1838 / 0x001e3130: the visible images, in drawing order.
    std::vector<SlideDraw> Draws(int time) const;
    // Black rectangles drawn over the images.
    const std::vector<SlideRect>& Clears() const { return clears_; }
    // [Read] 0x001e0bf8: line of text at that instant, or -1.
    int Line(int time) const;
    // Opacity (0..255) of a line shown for `shown` milliseconds: it appears in one second.
    static int LineAlpha(int shown) { return shown < 1000 ? shown * 255 / 1000 : 255; }
    // [Read] 0x001e0df0: finished when the duration has passed and no image is still on screen.
    bool Finished(int time) const;

    const std::vector<SlideText>& Lines() const { return lines_; }
    const std::string& Voice() const { return voice_; }
    const std::string& Font() const { return font_; }
    int VoiceDelay() const { return voice_delay_; }
    int Duration() const { return duration_; }
    // Horizontal centre and top of the text, and width at which to wrap.
    int TextX() const { return text_x_; }
    int TextY() const { return text_y_; }
    static constexpr int kTextWidth = 800, kTextHeight = 100;  // [Read] 0x001e0430

private:
    SlideRect area_;
    std::vector<SlideImage> images_;
    std::vector<SlideDisplay> displays_;
    std::vector<SlideRect> clears_;
    std::vector<SlideText> lines_;
    std::string voice_, font_;
    int voice_delay_ = 0, duration_ = 0, text_x_ = 0, text_y_ = 0;
};

// [Read] 0x001e28e0: linear interpolation between the points (outside the range, 0).
float SlideValue(const std::vector<SlideKey>& keys, int time);

}  // namespace wargstone

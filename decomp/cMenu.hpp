// Menus from the `Assets/Screens/ps2/*.xml` files: windows, texts, graphics and movement with the pad. The base window
// is cWindow (RTTI), with the subclasses cStaticIcon, cStaticString, cButton, cTextButton, cDoubleTextButton,
// cCheckBox, cDropList, cEditor, cScrollbar and cGamepadButton; here a single type with the kind. Method and field
// names are ours. The module computes what to draw; images, fonts and actions are left to whoever uses it.
#pragma once

#include <map>
#include <string>
#include <vector>

#include "BinaryXml.hpp"

namespace wargstone {

// Text options: [Read] 0x00214210 (reading) and 0x0022a068 (drawing).
enum TextFlag {
    kTextLeft = 1, kTextRight = 2, kTextCenter = 4, kTextTop = 8, kTextVCenter = 0x10, kTextBottom = 0x20,
    kTextSingleLine = 0x800
};

enum class WidgetKind {
    Icon, String, Button, TextButton, DoubleTextButton, Checkbox, Droplist, GamepadDroplist, Editor, Scrollbar,
    Listbox, GamepadButton, Pad
};

// State of a button: index of the graphic.
enum class WidgetState { Normal, Highlighted, Pressed, Disabled };

struct Widget {
    WidgetKind kind = WidgetKind::Icon;
    std::string name;
    int id = 0;
    int x = 0, y = 0, width = 0, height = 0;  // relative to the menu
    std::string text;  // as in the file (`[KEY]` of the text library), replaceable by the program
    std::string key, shown;  // port: key and text given on opening, to change language
    std::string font, graphic;
    int flags = 0;
    bool visible = true, enabled = true, checked = false;
    WidgetState state = WidgetState::Normal;
    std::map<std::string, std::string> attributes;  // all the attributes of the file
    std::vector<std::string> items;  // entries of a drop-down, filled by the program
    int selection = -1;

    int Number(const std::string& key) const;
    std::string Attribute(const std::string& key) const;
};

struct DrawImage {
    std::string tag;  // graphic of `Assets.xml`
    int x, y, width, height;
};

struct DrawText {
    std::string font, text;
    int x, y, width, height, flags;
};

struct DrawCommand {
    bool is_text = false;
    DrawImage image{};
    DrawText text{};
};

class cTextMetrics {
public:
    virtual ~cTextMetrics() = default;
    virtual int Width(const std::string& font, const std::string& text) const = 0;
    virtual int LineHeight(const std::string& font) const = 0;
};

// Line of text with the point from which to align it according to `flags`.
struct TextLine {
    std::string text;
    int x, y;
};

// [Read] 0x0022a068: wraps on spaces, number of lines limited by the height, vertical alignment.
std::vector<TextLine> LayoutText(const DrawText& text, const cTextMetrics& metrics);

class cMenu {
public:
    bool Load(const XmlElement& document);

    int X() const { return x_; }
    int Y() const { return y_; }
    int Width() const { return width_; }
    int Height() const { return height_; }
    bool Modal() const { return modal_; }
    // In drawing order: the reverse of the order in the file.
    const std::vector<Widget>& Widgets() const { return widgets_; }
    std::vector<Widget>& Widgets() { return widgets_; }
    Widget* Find(const std::string& name);
    // Widget chosen on opening (`gp_entry`), or empty.
    const std::string& Entry() const { return entry_; }
    // Neighbour of `from` in that direction (`up`, `down`, `left`, `right`), following the hidden or disabled ones;
    // empty if there is none ([Hypothesis] the skipping of the hidden ones).
    std::string Neighbour(const std::string& from, const std::string& direction) const;
    std::vector<DrawCommand> Draw() const;
    // Graphic of a <Button> or <Drop> of <Assets>, otherwise the name itself.
    std::string Asset(const std::string& name, const std::string& key) const;

private:
    void DrawWidget(const Widget& widget, std::vector<DrawCommand>& commands) const;

    int x_ = 0, y_ = 0, width_ = 0, height_ = 0;
    bool modal_ = false;
    std::string entry_;
    std::vector<Widget> widgets_;
    std::map<std::string, std::map<std::string, std::string>> assets_;
};

}  // namespace wargstone

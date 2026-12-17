#include "cMenu.hpp"

#include <algorithm>
#include <cstdlib>
#include <optional>

namespace wargstone {

namespace {

constexpr const char* kStateNames[] = {"active", "highlight", "pressed", "grayed"};

std::optional<WidgetKind> Kind(const std::string& name) {
    static const std::map<std::string, WidgetKind> kinds = {
        {"Icon", WidgetKind::Icon},
        {"String", WidgetKind::String},
        {"Button", WidgetKind::Button},
        {"TextButton", WidgetKind::TextButton},
        {"DoubleTextButton", WidgetKind::DoubleTextButton},
        {"Checkbox", WidgetKind::Checkbox},
        {"Droplist", WidgetKind::Droplist},
        {"GamepadDroplist", WidgetKind::GamepadDroplist},
        {"Editor", WidgetKind::Editor},
        {"VScrollbar", WidgetKind::Scrollbar},
        {"Listbox", WidgetKind::Listbox},
        {"GamepadButton", WidgetKind::GamepadButton},
        {"Pad", WidgetKind::Pad}};
    const auto found = kinds.find(name);
    if (found == kinds.end()) return std::nullopt;
    return found->second;
}

// [Letta] 0x00214210: `multiline` diverso da "on" tiene una riga sola.
int StringFlags(const Widget& widget) {
    int flags = widget.Attribute("multiline") == "on" ? 0 : kTextSingleLine;
    const std::string justify = widget.Attribute("justify"), vertical = widget.Attribute("vjustify");
    if (justify == "left") flags |= kTextLeft;
    if (justify == "center") flags |= kTextCenter;
    if (justify == "right") flags |= kTextRight;
    if (vertical == "top") flags |= kTextTop;
    if (vertical == "center") flags |= kTextVCenter;
    if (vertical == "bottom") flags |= kTextBottom;
    return flags;
}

std::vector<std::string> Wrap(const std::string& text, const std::string& font, int width,
                              const cTextMetrics& metrics) {
    std::vector<std::string> lines;
    std::string line;
    std::size_t start = 0;
    while (start <= text.size()) {
        const std::size_t end = text.find_first_of(" \n", start);
        const std::string word = text.substr(start, end == std::string::npos ? std::string::npos : end - start);
        std::string longer = line.empty() ? word : line + " " + word;
        if (!line.empty() && metrics.Width(font, longer) > width) {
            lines.push_back(line);
            longer = word;
        }
        line = longer;
        if (end == std::string::npos) break;
        if (text[end] == '\n') {
            lines.push_back(line);
            line.clear();
        }
        start = end + 1;
    }
    lines.push_back(line);
    return lines;
}

}  // namespace

int Widget::Number(const std::string& key) const { return std::atoi(Attribute(key).c_str()); }

std::string Widget::Attribute(const std::string& key) const {
    const auto found = attributes.find(key);
    return found == attributes.end() ? "" : found->second;
}

std::vector<TextLine> LayoutText(const DrawText& text, const cTextMetrics& metrics) {
    std::vector<TextLine> result;
    if (text.text.empty() || text.font.empty()) return result;
    const int height = std::max(metrics.LineHeight(text.font), 1);
    std::vector<std::string> lines;
    if (text.flags & kTextSingleLine) {
        lines = {text.text};
    } else {
        lines = Wrap(text.text, text.font, text.width, metrics);
        const auto most = static_cast<std::size_t>(std::max(std::min(text.height / height, 32), 1));
        if (lines.size() > most) lines.resize(most);
    }
    int x = text.x;
    if (text.flags & kTextCenter) {
        x += text.width / 2;
    } else if (text.flags & kTextRight) {
        x += text.width;
    }
    int y = text.y;
    const int block = height * static_cast<int>(lines.size());
    if (text.flags & kTextVCenter) {
        y += text.height / 2 - (block >> 1);
    } else if (text.flags & kTextBottom) {
        y += text.height - ((block >> 1) + 1);
    }
    for (std::size_t i = 0; i < lines.size(); ++i) {
        if (!lines[i].empty()) result.push_back({lines[i], x, y + static_cast<int>(i) * height});
    }
    return result;
}

bool cMenu::Load(const XmlElement& document) {
    const XmlElement* root = document.Child("Menu");
    if (!root) return false;
    x_ = std::atoi(root->Attribute("x").c_str());
    y_ = std::atoi(root->Attribute("y").c_str());
    width_ = std::atoi(root->Attribute("width").c_str());
    height_ = std::atoi(root->Attribute("height").c_str());
    modal_ = root->Attribute("modal") == "on";
    entry_ = root->Attribute("gp_entry");
    widgets_.clear();
    assets_.clear();
    for (const XmlElement& node : root->children) {
        if (node.name == "Assets") {
            for (const XmlElement& asset : node.children) {
                auto& values = assets_[asset.Attribute("name")];
                for (const auto& [key, value] : asset.attributes) values[key] = value;
            }
            continue;
        }
        const auto kind = Kind(node.name);
        if (!kind) continue;
        Widget widget;
        widget.kind = *kind;
        for (const auto& [key, value] : node.attributes) widget.attributes[key] = value;
        widget.name = widget.Attribute("name");
        widget.id = widget.Number("id");
        widget.x = widget.Number("x");
        widget.y = widget.Number("y");
        widget.width = widget.Number("width");
        widget.height = widget.Number("height");
        widget.text = widget.Attribute("text");
        widget.font = widget.Attribute("font");
        widget.graphic = widget.Attribute("graphic");
        switch (widget.kind) {
            case WidgetKind::String: widget.flags = StringFlags(widget); break;
            // [Verificate] in memoria (+0x88 dei pulsanti con testo, +0x78 di quelli del pad).
            case WidgetKind::TextButton: widget.flags = kTextCenter | kTextVCenter; break;
            case WidgetKind::GamepadButton: widget.flags = kTextLeft | kTextVCenter; break;
            case WidgetKind::Checkbox: widget.flags = kTextLeft | kTextVCenter; break;  // [Ipotesi]
            default: break;
        }
        widgets_.push_back(std::move(widget));
    }
    std::reverse(widgets_.begin(), widgets_.end());
    return true;
}

Widget* cMenu::Find(const std::string& name) {
    for (Widget& widget : widgets_) {
        if (widget.name == name) return &widget;
    }
    return nullptr;
}

std::string cMenu::Neighbour(const std::string& from, const std::string& direction) const {
    const std::string key = "gp_" + direction;
    std::string name = from;
    for (std::size_t step = 0; step <= widgets_.size(); ++step) {
        const Widget* current = nullptr;
        for (const Widget& widget : widgets_) {
            if (widget.name == name) current = &widget;
        }
        if (!current) return "";
        if (step > 0 && current->visible && current->enabled) return name;
        name = current->Attribute(key);
        if (name.empty() || name == "null") return "";
    }
    return "";
}

std::string cMenu::Asset(const std::string& name, const std::string& key) const {
    const auto asset = assets_.find(name);
    if (asset == assets_.end()) return name;
    const auto value = asset->second.find(key);
    return value == asset->second.end() ? "" : value->second;
}

void cMenu::DrawWidget(const Widget& w, std::vector<DrawCommand>& commands) const {
    const int x = x_ + w.x, y = y_ + w.y;
    const int state = static_cast<int>(w.enabled ? w.state : WidgetState::Disabled);
    const auto image = [&](const std::string& tag, int left, int top, int width, int height) {
        if (!tag.empty()) commands.push_back({false, {tag, left, top, width, height}, {}});
    };
    const auto text = [&](const std::string& font, const std::string& value, int left, int top, int width,
                          int height, int flags) {
        if (!value.empty()) commands.push_back({true, {}, {font, value, left, top, width, height, flags}});
    };
    const int pushed = w.state == WidgetState::Pressed ? 1 : 0;
    switch (w.kind) {
        case WidgetKind::Icon: image(w.graphic, x, y, w.width, w.height); break;
        case WidgetKind::String: text(w.font, w.text, x, y, w.width, w.height, w.flags); break;
        case WidgetKind::Button:
            image(Asset(w.graphic, kStateNames[state]), x, y, w.width, w.height);
            break;
        case WidgetKind::TextButton:  // [Letta] 0x00234738: il testo scende di un punto quando è premuto
            image(Asset(w.graphic, kStateNames[state]), x, y, w.width, w.height);
            text(w.font, w.text, x, y + w.Number("textoffsety") + 1 + pushed, w.width, w.height, w.flags);
            break;
        case WidgetKind::DoubleTextButton:
            image(Asset(w.graphic, kStateNames[state]), x, y, w.width, w.height);
            text(w.Attribute("font1"), w.text, x + w.Number("offX1"), y + w.Number("offY1") + 1 + pushed,
                 w.width, w.height, 9);
            text(w.Attribute("font2"), w.Attribute("text2"), x + w.Number("offX2"),
                 y + w.Number("offY2") + 1 + pushed, w.width, w.height, 9);
            break;
        case WidgetKind::Checkbox: {  // [Letta] 0x00225708
            const int box = w.Number("buttonwidth");
            image(Asset(w.Attribute(w.checked ? "graphic_on" : "graphic_off"), kStateNames[state]), x, y, box,
                  w.height);
            text(w.font, w.text, x + box + 4, y + w.Number("textoffsety"), w.width - box - 4, w.height, w.flags);
            break;
        }
        case WidgetKind::GamepadButton:  // [Letta]: si disegna solo nello stato normale
            if (w.state != WidgetState::Normal || !w.enabled) break;
            image(w.Attribute("graphic_button"), x, y, w.Number("buttonwidth"), w.height);
            text(w.font, w.text, x + w.Number("textoffsetx"), y + w.Number("textoffsety"),
                 w.width - w.Number("textoffsetx"), w.height, w.flags);
            break;
        case WidgetKind::Droplist:
        case WidgetKind::GamepadDroplist:  // [Letta] 0x00227868, lista chiusa
            image(Asset(w.graphic, kStateNames[state]), x, y, w.width, w.height);
            {
                // Con il pad il testo si sposta dopo l'icona.
                const int shift =
                    w.kind == WidgetKind::GamepadDroplist ? w.Number("buttonx") + w.Number("buttonwidth") : 0;
                text(w.font, w.text, x + shift + w.Number("leftedge"), y + w.Number("topedge"),
                     w.width - 2 * w.Number("leftedge"), w.height - 2 * w.Number("topedge"),
                     kTextVCenter | kTextSingleLine);
            }
            // [Letta] 0x0021ee30: con il pad l'icona del pulsante a (buttonx, buttony).
            if (w.kind == WidgetKind::GamepadDroplist && w.enabled) {
                image(w.Attribute("graphic_button"), x + w.Number("buttonx"), y + w.Number("buttony"),
                      w.Number("buttonwidth"), w.Number("buttonheight"));
            }
            break;
        case WidgetKind::Editor: {  // [Letta] 0x002285a8; il cursore lo disegna il programma
            image(w.graphic, x, y, w.width, w.height);
            // Col pad l'icona del cerchio sposta il testo.
            image(w.Attribute("graphic_button"), x + w.Number("buttonx"), y + w.Number("buttony"),
                  w.Number("buttonwidth"), w.Number("buttonheight"));
            const int shift = 2 * w.Number("buttonx") + w.Number("buttonwidth");  // [Verificato in gioco]
            text(w.font, w.text, x + shift + w.Number("textx"), y + w.Number("texty"), w.width - 2 * w.Number("textx"),
                 w.height - 2 * w.Number("texty"), kTextSingleLine | kTextVCenter);
            break;
        }
        default: break;  // Scrollbar, Listbox e Pad: li disegna o li usa il programma
    }
}

std::vector<DrawCommand> cMenu::Draw() const {
    std::vector<DrawCommand> commands;
    // [Verificato in gioco] nella scheda del mostro i comandi del pad stanno sopra le due figure grandi
    // (`img_mimpics`), che nell'ordine del file verrebbero per ultime.
    bool pictures = false;
    for (const Widget& widget : widgets_) pictures = pictures || widget.graphic == "img_mimpics";
    for (const bool buttons : {false, true}) {
        for (const Widget& widget : widgets_) {
            if (widget.visible && (pictures && widget.kind == WidgetKind::GamepadButton) == buttons) {
                DrawWidget(widget, commands);
            }
        }
    }
    return commands;
}

}  // namespace wargstone

// Menu dai file `Assets/Screens/ps2/*.xml`: finestre, testi, grafiche e spostamento col pad. La finestra di base è
// cWindow (RTTI), con le sottoclassi cStaticIcon, cStaticString, cButton, cTextButton, cDoubleTextButton,
// cCheckBox, cDropList, cEditor, cScrollbar e cGamepadButton; qui un solo tipo con il genere. Nomi di metodi e campi
// nostri. Il modulo calcola cosa disegnare; immagini, caratteri e azioni restano a chi lo usa.
#pragma once

#include <map>
#include <string>
#include <vector>

#include "BinaryXml.hpp"

namespace wargstone {

// Opzioni di testo: [Letta] 0x00214210 (lettura) e 0x0022a068 (disegno).
enum TextFlag {
    kTextLeft = 1, kTextRight = 2, kTextCenter = 4, kTextTop = 8, kTextVCenter = 0x10, kTextBottom = 0x20,
    kTextSingleLine = 0x800
};

enum class WidgetKind {
    Icon, String, Button, TextButton, DoubleTextButton, Checkbox, Droplist, GamepadDroplist, Editor, Scrollbar,
    Listbox, GamepadButton, Pad
};

// Stato di un pulsante: indice della grafica.
enum class WidgetState { Normal, Highlighted, Pressed, Disabled };

struct Widget {
    WidgetKind kind = WidgetKind::Icon;
    std::string name;
    int id = 0;
    int x = 0, y = 0, width = 0, height = 0;  // rispetto al menu
    std::string text;  // come nel file (`[CHIAVE]` della libreria dei testi), sostituibile dal programma
    std::string key, shown;  // porting: chiave e testo dato all'apertura, per cambiare lingua
    std::string font, graphic;
    int flags = 0;
    bool visible = true, enabled = true, checked = false;
    WidgetState state = WidgetState::Normal;
    std::map<std::string, std::string> attributes;  // tutti gli attributi del file
    std::vector<std::string> items;  // voci di una tendina, riempite dal programma
    int selection = -1;

    int Number(const std::string& key) const;
    std::string Attribute(const std::string& key) const;
};

struct DrawImage {
    std::string tag;  // grafica di `Assets.xml`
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

// Riga di testo con il punto da cui allinearla secondo `flags`.
struct TextLine {
    std::string text;
    int x, y;
};

// [Letta] 0x0022a068: a capo sugli spazi, numero di righe limitato dall'altezza, allineamento verticale.
std::vector<TextLine> LayoutText(const DrawText& text, const cTextMetrics& metrics);

class cMenu {
public:
    bool Load(const XmlElement& document);

    int X() const { return x_; }
    int Y() const { return y_; }
    int Width() const { return width_; }
    int Height() const { return height_; }
    bool Modal() const { return modal_; }
    // Nell'ordine di disegno: l'inverso dell'ordine nel file.
    const std::vector<Widget>& Widgets() const { return widgets_; }
    std::vector<Widget>& Widgets() { return widgets_; }
    Widget* Find(const std::string& name);
    // Widget scelto all'apertura (`gp_entry`), o vuoto.
    const std::string& Entry() const { return entry_; }
    // Vicino di `from` in quella direzione (`up`, `down`, `left`, `right`), seguendo quelli nascosti o spenti; vuoto
    // se non c'è ([Ipotesi] il salto dei nascosti).
    std::string Neighbour(const std::string& from, const std::string& direction) const;
    std::vector<DrawCommand> Draw() const;
    // Grafica di un <Button> o <Drop> di <Assets>, altrimenti il nome stesso.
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

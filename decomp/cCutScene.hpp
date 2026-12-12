// Scene illustrate (`Assets/CutScenes/*.xml` più i testi `<lingua>/CutScenes/*.xml`). La classe originale è cCutScene
// (RTTI); i nomi di metodi e campi sono nostri. Il disegno di immagini e testo resta a chi usa il modulo.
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
    std::string file;  // l'immagine intera
    SlideRect source;  // in coordinate logiche dell'immagine (le texture sul disco sono a metà risoluzione)
};

// [Letta] 0x001e2ca8: ogni parametro è un punto all'istante 0 (valore predefinito), le chiavi, e l'ultimo valore
// scritto ripetuto alla fine.
struct SlideKey {
    int time = 0;
    float value = 0;
};

struct SlideDisplay {
    int image = 0, start = 0, duration = 0;
    int width = 0, height = 0;  // quelle dell'immagine se il file non le dà
    std::vector<SlideKey> x, y, angle, scale, alpha;
};

struct SlideDraw {
    const SlideImage* image = nullptr;
    int x = 0, y = 0, width = 0, height = 0;
    float angle = 0;  // radianti
    float alpha = 1;
};

struct SlideText {
    int time = 0, duration = 0;
    std::string text;
};

class cCutScene {
public:
    // [Letta] 0x001e1a10 (diapositive) e 0x001e0430 (testi e voce).
    bool Load(const XmlElement& slides, const XmlElement& texts);

    // [Letta] 0x001e1838 / 0x001e3130: le immagini visibili, nell'ordine di disegno.
    std::vector<SlideDraw> Draws(int time) const;
    // Rettangoli neri disegnati sopra le immagini.
    const std::vector<SlideRect>& Clears() const { return clears_; }
    // [Letta] 0x001e0bf8: riga di testo in quell'istante, o -1.
    int Line(int time) const;
    // Opacità (0..255) di una riga mostrata da `shown` millisecondi: compare in un secondo.
    static int LineAlpha(int shown) { return shown < 1000 ? shown * 255 / 1000 : 255; }
    // [Letta] 0x001e0df0: finita quando è passata la durata e nessuna immagine è ancora in mostra.
    bool Finished(int time) const;

    const std::vector<SlideText>& Lines() const { return lines_; }
    const std::string& Voice() const { return voice_; }
    const std::string& Font() const { return font_; }
    int VoiceDelay() const { return voice_delay_; }
    int Duration() const { return duration_; }
    // Centro orizzontale e cima del testo, e larghezza a cui andare a capo.
    int TextX() const { return text_x_; }
    int TextY() const { return text_y_; }
    static constexpr int kTextWidth = 800, kTextHeight = 100;  // [Letta] 0x001e0430

private:
    SlideRect area_;
    std::vector<SlideImage> images_;
    std::vector<SlideDisplay> displays_;
    std::vector<SlideRect> clears_;
    std::vector<SlideText> lines_;
    std::string voice_, font_;
    int voice_delay_ = 0, duration_ = 0, text_x_ = 0, text_y_ = 0;
};

// [Letta] 0x001e28e0: interpolazione lineare fra i punti (fuori dall'intervallo, 0).
float SlideValue(const std::vector<SlideKey>& keys, int time);

}  // namespace wargstone

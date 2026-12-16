// Decodificatore video MPEG-2 (ISO/IEC 13818-2, profilo Main, 4:2:0, immagini a fotogramma) per i filmati `.pss`.
// Sostituisce libmpeg/IPU della PS2 (`docs/analysis/movies.md`). Scritto dallo standard, non dal codice del gioco;
// le tabelle dei codici sono in `Mpeg2Tables.inc`. Non gestisce: immagini a campo, dual prime, scalabilità, 4:2:2/4:4:4.
#pragma once

#include <cstdint>
#include <memory>
#include <vector>

namespace wargstone {

struct YuvFrame {
    int width = 0;   // dimensioni codificate (multipli di 16); `y` ha passo `width`
    int height = 0;
    std::vector<std::uint8_t> y;  // width * height
    std::vector<std::uint8_t> u;  // (width / 2) * (height / 2)
    std::vector<std::uint8_t> v;
};

class Mpeg2Decoder {
public:
    // `stream`: flusso elementare video (sequenza di codici di avvio e dati).
    explicit Mpeg2Decoder(std::vector<std::uint8_t> stream);
    ~Mpeg2Decoder();
    Mpeg2Decoder(const Mpeg2Decoder&) = delete;
    Mpeg2Decoder& operator=(const Mpeg2Decoder&) = delete;

    // Il fotogramma successivo in ordine di visualizzazione; nullptr alla fine. Lancia std::runtime_error se il flusso
    // è corrotto o usa funzioni non gestite.
    std::shared_ptr<const YuvFrame> Next();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace wargstone

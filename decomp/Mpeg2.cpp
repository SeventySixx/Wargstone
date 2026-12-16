#include "Mpeg2.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <deque>
#include <stdexcept>
#include <string>

namespace wargstone {

namespace {

struct Code {
    const char* bits;
    int a;
    int b;
};

#include "Mpeg2Tables.inc"

// Tabella di ricerca: i primi `width` bit del flusso danno valori e lunghezza del codice.
class Vlc {
public:
    struct Entry {
        std::int16_t a = 0;
        std::int16_t b = 0;
        std::uint8_t len = 0;
    };

    template <std::size_t N>
    explicit Vlc(const Code (&codes)[N]) {
        Build(codes, N);
    }
    Vlc(const std::vector<Code>& codes) { Build(codes.data(), codes.size()); }

    int width() const { return width_; }
    const Entry& At(std::uint32_t bits) const { return lut_[bits]; }

private:
    void Build(const Code* codes, std::size_t count) {
        for (std::size_t i = 0; i < count; ++i) width_ = std::max<int>(width_, static_cast<int>(std::strlen(codes[i].bits)));
        lut_.assign(std::size_t{1} << width_, Entry{});
        for (std::size_t i = 0; i < count; ++i) {
            const int length = static_cast<int>(std::strlen(codes[i].bits));
            std::uint32_t value = 0;
            for (int bit = 0; bit < length; ++bit) value = (value << 1) | (codes[i].bits[bit] == '1');
            const std::uint32_t first = value << (width_ - length);
            for (std::uint32_t k = 0; k < (1u << (width_ - length)); ++k)
                lut_[first + k] = {static_cast<std::int16_t>(codes[i].a), static_cast<std::int16_t>(codes[i].b),
                                   static_cast<std::uint8_t>(length)};
        }
    }

    int width_ = 0;
    std::vector<Entry> lut_;
};

struct Tables {
    Vlc mba{kMba}, mb_i{kMbI}, mb_p{kMbP}, mb_b{kMbB}, cbp{kCbp}, motion{kMotion}, dc_luma{kDcLuma}, dc_chroma{kDcChroma};
    Vlc dct_b14{kDctB14}, dct_b15{kDctB15};
    Vlc dct_first;

    Tables() : dct_first(FirstTable()) {}

    // Primo coefficiente di un blocco non intra: «1s» al posto di «11s» e senza fine blocco.
    static std::vector<Code> FirstTable() {
        std::vector<Code> codes;
        for (const Code& code : kDctB14)
            if (std::strcmp(code.bits, "10") != 0 && std::strcmp(code.bits, "11") != 0) codes.push_back(code);
        codes.push_back({"1", 0, 1});
        return codes;
    }
};

const Tables& GetTables() {
    static const Tables tables;
    return tables;
}

constexpr std::array<std::uint8_t, 64> kZigzag = {
    0,  1,  8,  16, 9,  2,  3,  10, 17, 24, 32, 25, 18, 11, 4,  5,  12, 19, 26, 33, 40, 48,
    41, 34, 27, 20, 13, 6,  7,  14, 21, 28, 35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23,
    30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63};
constexpr std::array<std::uint8_t, 64> kAlternate = {
    0,  8,  16, 24, 1,  9,  2,  10, 17, 25, 32, 40, 48, 56, 57, 49, 41, 33, 26, 18, 3,  11,
    4,  12, 19, 27, 34, 42, 50, 58, 35, 43, 51, 59, 20, 28, 5,  13, 6,  14, 21, 29, 36, 44,
    52, 60, 37, 45, 53, 61, 22, 30, 7,  15, 23, 31, 38, 46, 54, 62, 39, 47, 55, 63};

constexpr std::array<std::uint8_t, 64> kDefaultIntra = {
    8,  16, 19, 22, 26, 27, 29, 34, 16, 16, 22, 24, 27, 29, 34, 37, 19, 22, 26, 27, 29, 34,
    34, 38, 22, 22, 26, 27, 29, 34, 37, 40, 22, 26, 27, 29, 32, 35, 40, 48, 26, 27, 29, 32,
    35, 40, 48, 58, 26, 27, 29, 34, 38, 46, 56, 69, 27, 29, 35, 38, 46, 56, 69, 83};

constexpr std::array<int, 32> kNonLinearScale = {0,  1,  2,  3,  4,  5,  6,  7,  8,  10, 12, 14, 16, 18, 20, 22,
                                                 24, 28, 32, 36, 40, 44, 48, 52, 56, 64, 72, 80, 88, 96, 104, 112};

// Coseni della DCT inversa: kCos[x][u] = c(u)/2 * cos((2x + 1) u pi / 16).
const std::array<std::array<double, 8>, 8>& CosTable() {
    static const auto table = [] {
        std::array<std::array<double, 8>, 8> t{};
        for (int x = 0; x < 8; ++x)
            for (int u = 0; u < 8; ++u)
                t[x][u] = (u == 0 ? std::sqrt(0.5) : 1.0) / 2.0 * std::cos((2 * x + 1) * u * 3.14159265358979323846 / 16.0);
        return t;
    }();
    return table;
}

// DCT inversa 8x8 (coefficienti in ordine di riga); risultato arrotondato.
void InverseDct(const int* coefficients, int* out) {
    const auto& cos_table = CosTable();
    double rows[64];
    for (int v = 0; v < 8; ++v) {  // trasformata sulle righe
        for (int x = 0; x < 8; ++x) {
            double sum = 0;
            for (int u = 0; u < 8; ++u) sum += cos_table[x][u] * coefficients[v * 8 + u];
            rows[v * 8 + x] = sum;
        }
    }
    for (int x = 0; x < 8; ++x) {
        for (int y = 0; y < 8; ++y) {
            double sum = 0;
            for (int v = 0; v < 8; ++v) sum += cos_table[y][v] * rows[v * 8 + x];
            out[y * 8 + x] = static_cast<int>(std::floor(sum + 0.5));
        }
    }
}

inline std::uint8_t Clamp8(int value) { return static_cast<std::uint8_t>(value < 0 ? 0 : (value > 255 ? 255 : value)); }

class BitReader {
public:
    void Reset(const std::vector<std::uint8_t>* data) {
        data_ = data;
        position_ = 0;
        size_ = data->size() - 16;  // il flusso ha 16 byte di margine a zero
    }
    std::uint32_t Peek(int count) const {
        const std::size_t byte = position_ >> 3;
        std::uint64_t value;
        std::memcpy(&value, data_->data() + std::min(byte, size_), 8);
        value = __builtin_bswap64(value);
        return static_cast<std::uint32_t>((value << (position_ & 7)) >> (64 - count));
    }
    std::uint32_t Get(int count) {
        const std::uint32_t value = Peek(count);
        position_ += count;
        return value;
    }
    void Skip(int count) { position_ += count; }
    bool Get1() { return Get(1) != 0; }
    bool AtEnd() const { return (position_ >> 3) >= size_; }
    std::size_t position() const { return position_; }
    void Seek(std::size_t position) { position_ = position; }
    void Align() { position_ = (position_ + 7) & ~std::size_t{7}; }

    // Porta il lettore subito dopo il prossimo codice di avvio e ne restituisce il byte; -1 se finiti i dati.
    int NextStartCode() {
        Align();
        std::size_t at = position_ >> 3;
        while (at + 3 < size_) {
            const std::uint8_t* p = data_->data() + at;
            if (p[0] == 0 && p[1] == 0 && p[2] == 1) {
                position_ = (at + 4) * 8;
                return p[3];
            }
            ++at;
        }
        position_ = size_ * 8;
        return -1;
    }

private:
    const std::vector<std::uint8_t>* data_ = nullptr;
    std::size_t position_ = 0;
    std::size_t size_ = 0;
};

constexpr int kIntra = 1, kPattern = 2, kBackward = 4, kForward = 8, kQuant = 16;
constexpr int kIFrame = 1, kPFrame = 2, kBFrame = 3;
constexpr int kMotionFrame = 2, kMotionDualPrime = 3;

}  // namespace

struct Mpeg2Decoder::Impl {
    std::vector<std::uint8_t> data;
    BitReader bits;
    const Tables& tables = GetTables();

    // Sequenza
    int width = 0, height = 0, mb_width = 0, mb_height = 0;
    std::array<int, 64> intra_matrix{}, non_intra_matrix{};  // in ordine di riga
    bool have_sequence = false;

    // Immagine
    struct Picture {
        int coding_type = 0;
        int f_code[2][2] = {{15, 15}, {15, 15}};
        int intra_dc_precision = 0;
        int structure = 3;
        bool frame_pred_frame_dct = false, concealment = false, q_scale_type = false, intra_vlc_format = false,
             alternate_scan = false;
        bool active = false;
    } picture;
    std::shared_ptr<YuvFrame> current;
    std::shared_ptr<YuvFrame> older, newer;  // riferimenti: precedente e successivo
    std::shared_ptr<YuvFrame> held;          // riferimento decodificato, in attesa di essere mostrato
    std::deque<std::shared_ptr<const YuvFrame>> ready;

    // Fetta
    int quantiser_scale = 0;
    int dc_pred[3] = {0, 0, 0};
    int pmv[2][2][2] = {};
    // Ultimo movimento (per i macroblock saltati nelle B)
    int last_modes = 0, last_motion_type = kMotionFrame;
    int vector[2][2][2] = {};        // [r][s][t] in unità della propria predizione
    int field_select[2][2] = {};     // [r][s]

    explicit Impl(std::vector<std::uint8_t> stream) : data(std::move(stream)) {
        data.resize(data.size() + 16, 0);
        bits.Reset(&data);
    }

    [[noreturn]] static void Fail(const char* what) { throw std::runtime_error(std::string("MPEG-2: ") + what); }

    int Lookup(const Vlc& table) {
        const Vlc::Entry& e = table.At(bits.Peek(table.width()));
        if (e.len == 0) Fail("codice non valido");
        bits.Skip(e.len);
        return e.a;
    }

    // ---- intestazioni ----
    void SequenceHeader() {
        width = static_cast<int>(bits.Get(12));
        height = static_cast<int>(bits.Get(12));
        bits.Skip(4 + 4 + 18 + 1 + 10 + 1);
        for (int i = 0; i < 64; ++i) intra_matrix[i] = kDefaultIntra[i];
        non_intra_matrix.fill(16);
        if (bits.Get1()) LoadMatrix(intra_matrix);
        if (bits.Get1()) LoadMatrix(non_intra_matrix);
        mb_width = (width + 15) / 16;
        mb_height = (height + 15) / 16;
        have_sequence = true;
    }
    void LoadMatrix(std::array<int, 64>& matrix) {
        for (int i = 0; i < 64; ++i) matrix[kZigzag[i]] = static_cast<int>(bits.Get(8));
    }
    void Extension() {
        const int id = static_cast<int>(bits.Get(4));
        if (id == 1) {  // sequenza
            bits.Skip(8);  // profilo e livello
            bits.Skip(1);  // progressive_sequence
            if (bits.Get(2) != 1) Fail("solo 4:2:0");
        } else if (id == 3) {  // matrici
            if (bits.Get1()) LoadMatrix(intra_matrix);
            if (bits.Get1()) LoadMatrix(non_intra_matrix);
            if (bits.Get1()) bits.Skip(64 * 8);
            if (bits.Get1()) bits.Skip(64 * 8);
        } else if (id == 8) {  // codifica dell'immagine
            for (auto& s : picture.f_code)
                for (int& f : s) f = static_cast<int>(bits.Get(4));
            picture.intra_dc_precision = static_cast<int>(bits.Get(2));
            picture.structure = static_cast<int>(bits.Get(2));
            bits.Skip(1);  // top_field_first
            picture.frame_pred_frame_dct = bits.Get1();
            picture.concealment = bits.Get1();
            picture.q_scale_type = bits.Get1();
            picture.intra_vlc_format = bits.Get1();
            picture.alternate_scan = bits.Get1();
        }
    }

    void BeginPicture() {
        bits.Skip(10);  // temporal_reference
        picture = Picture{};
        picture.coding_type = static_cast<int>(bits.Get(3));
        bits.Skip(16);  // vbv_delay
        if (picture.coding_type == kPFrame || picture.coding_type == kBFrame) bits.Skip(4);
        if (picture.coding_type == kBFrame) bits.Skip(4);
        if (picture.coding_type < kIFrame || picture.coding_type > kBFrame) Fail("tipo di immagine non gestito");
        if (!have_sequence) Fail("immagine prima della sequenza");
        picture.active = true;
        current = std::make_shared<YuvFrame>();
        current->width = mb_width * 16;  // dimensioni codificate (multipli di 16)
        current->height = mb_height * 16;
        current->y.assign(static_cast<std::size_t>(mb_width) * 16 * mb_height * 16, 0);
        current->u.assign(static_cast<std::size_t>(mb_width) * 8 * mb_height * 8, 0);
        current->v = current->u;
    }

    // Fine dell'immagine corrente: riferimenti e ordine di visualizzazione.
    void FinishPicture() {
        if (!picture.active) return;
        picture.active = false;
        if (picture.coding_type == kBFrame) {
            ready.push_back(current);
        } else {
            if (held) ready.push_back(held);
            held = current;
            older = newer;
            newer = current;
        }
        current.reset();
    }

    void Flush() {
        FinishPicture();
        if (held) ready.push_back(held);
        held.reset();
    }

    // ---- decodifica ----
    int QuantiserScale(int code) const {
        if (code == 0) Fail("quantiser_scale_code nullo");
        return picture.q_scale_type ? kNonLinearScale[code] : code * 2;
    }

    void ResetDc() {
        dc_pred[0] = dc_pred[1] = dc_pred[2] = 128 << picture.intra_dc_precision;
    }
    void ResetMotion() { std::memset(pmv, 0, sizeof pmv); }

    void Slice(int row) {
        if (!picture.active) return;
        if (picture.structure != 3) Fail("immagini a campo non gestite");
        quantiser_scale = QuantiserScale(static_cast<int>(bits.Get(5)));
        if (bits.Get1()) {
            bits.Skip(8);
            while (bits.Get1()) bits.Skip(8);
        }
        ResetDc();
        ResetMotion();
        int address = row * mb_width - 1;
        bool first = true;
        while (true) {
            int increment = 0;
            while (true) {
                if (bits.Peek(11) == 8) {  // macroblock_escape
                    bits.Skip(11);
                    increment += 33;
                    continue;
                }
                increment += Lookup(tables.mba);
                break;
            }
            if (!first) {
                for (int skipped = 1; skipped < increment; ++skipped) SkipMacroblock(++address);
            }
            address += first ? increment : 1;
            first = false;
            if (address >= mb_width * mb_height) Fail("macroblock oltre l'immagine");
            Macroblock(address);
            if (bits.Peek(23) == 0) break;
            if (bits.AtEnd()) break;
        }
    }

    void SkipMacroblock(int address) {
        ResetDc();
        if (picture.coding_type == kPFrame) {
            ResetMotion();
            vector[0][0][0] = vector[0][0][1] = 0;
            Predict(address, kForward, kMotionFrame);
            last_modes = kForward;
            last_motion_type = kMotionFrame;
        } else {  // B: stessi modi e vettori del precedente
            Predict(address, last_modes & (kForward | kBackward), last_motion_type);
        }
    }

    void Macroblock(int address) {
        const Vlc& type_table = picture.coding_type == kIFrame ? tables.mb_i : (picture.coding_type == kPFrame ? tables.mb_p : tables.mb_b);
        int modes = Lookup(type_table);
        int motion_type = kMotionFrame;
        bool dct_interlaced = false;
        if (modes & (kForward | kBackward)) {
            if (!picture.frame_pred_frame_dct) motion_type = static_cast<int>(bits.Get(2));
        }
        if (!picture.frame_pred_frame_dct && (modes & (kIntra | kPattern))) dct_interlaced = bits.Get1();
        if (modes & kQuant) quantiser_scale = QuantiserScale(static_cast<int>(bits.Get(5)));

        if (modes & kIntra) {
            if (picture.concealment) Fail("vettori di occultamento non gestiti");
            ResetMotion();
        } else {
            if (motion_type == kMotionDualPrime) Fail("dual prime non gestito");
            if (motion_type == 0) Fail("tipo di movimento non valido");
            if (modes & kForward) MotionVectors(0, motion_type);
            if (modes & kBackward) MotionVectors(1, motion_type);
            if (!(modes & (kForward | kBackward))) {
                // P senza vettore: predizione nulla dal riferimento
                ResetMotion();
                vector[0][0][0] = vector[0][0][1] = 0;
                modes |= kForward;  // solo per la predizione; il bit non è tra i codici della tabella
                motion_type = kMotionFrame;
            }
            last_modes = modes & (kForward | kBackward);
            last_motion_type = motion_type;
        }

        const bool intra = modes & kIntra;
        if (!intra) {
            Predict(address, modes & (kForward | kBackward), motion_type);
            ResetDc();  // un macroblock non intra azzera i predittori del DC
        }
        DecodeBlocks(address, intra, dct_interlaced, modes);
    }

    void DecodeBlocks(int address, bool intra, bool dct_interlaced, int modes);
    void MotionVectors(int s, int motion_type);
    int DecodeComponent(int f_code, int prediction);
    void Predict(int address, int directions, int motion_type);
    void PredictBlock(const YuvFrame& ref, int plane, int x, int y, int mvx, int mvy, int parity_src, bool field, int w, int h,
                      std::uint8_t* out, int out_stride, bool average);
    void Block(int address, int index, bool intra, bool interlaced);

    std::shared_ptr<const YuvFrame> Next() {
        while (ready.empty()) {
            if (!Step()) {
                Flush();
                if (ready.empty()) return nullptr;
            }
        }
        auto frame = ready.front();
        ready.pop_front();
        return frame;
    }

    // Una unità del flusso. false = fine dei dati.
    bool Step() {
        const int code = bits.NextStartCode();
        if (code < 0) return false;
        if (code == 0x00 || code == 0xB3 || code == 0xB8 || code == 0xB7) {
            if (picture.active) {  // il nuovo gruppo chiude l'immagine in corso
                bits.Seek(bits.position() - 32);
                FinishPicture();
                return true;
            }
            if (code == 0x00) BeginPicture();
            else if (code == 0xB3) SequenceHeader();
            return true;
        }
        if (code == 0xB5) Extension();
        else if (code >= 0x01 && code <= 0xAF) Slice(code - 1);
        return true;
    }
};

// ---- vettori di movimento ----
int Mpeg2Decoder::Impl::DecodeComponent(int f_code, int prediction) {
    const Vlc::Entry& e = tables.motion.At(bits.Peek(tables.motion.width()));
    if (e.len == 0) Fail("codice di movimento non valido");
    bits.Skip(e.len);
    const int magnitude = e.a;
    const int r_size = f_code - 1;
    int delta = 0;
    if (magnitude != 0) {
        const bool negative = bits.Get1();
        delta = ((magnitude - 1) << r_size) + 1;
        if (r_size > 0) delta += static_cast<int>(bits.Get(r_size));
        if (negative) delta = -delta;
    }
    const int f = 1 << r_size;
    int value = prediction + delta;
    if (value < -16 * f) value += 32 * f;
    else if (value > 16 * f - 1) value -= 32 * f;
    return value;
}

void Mpeg2Decoder::Impl::MotionVectors(int s, int motion_type) {
    if (motion_type == kMotionFrame) {
        const int x = DecodeComponent(picture.f_code[s][0], pmv[0][s][0]);
        const int y = DecodeComponent(picture.f_code[s][1], pmv[0][s][1]);
        pmv[0][s][0] = pmv[1][s][0] = x;
        pmv[0][s][1] = pmv[1][s][1] = y;
        vector[0][s][0] = x;
        vector[0][s][1] = y;
    } else {  // campo: due vettori, uno per campo
        for (int r = 0; r < 2; ++r) {
            field_select[r][s] = bits.Get1();
            const int x = DecodeComponent(picture.f_code[s][0], pmv[r][s][0]);
            const int y = DecodeComponent(picture.f_code[s][1], pmv[r][s][1] >> 1);
            pmv[r][s][0] = x;
            pmv[r][s][1] = y * 2;
            vector[r][s][0] = x;
            vector[r][s][1] = y;
        }
    }
}

// ---- predizione ----
// Blocco w x h a (x, y) nel piano, spostato di (mvx, mvy) in mezzi campioni. Con `field` si legge il campo `parity_src`
// (le righe y sono righe di campo); altrimenti il fotogramma.
void Mpeg2Decoder::Impl::PredictBlock(const YuvFrame& ref, int plane, int x, int y, int mvx, int mvy, int parity_src,
                                      bool field, int w, int h, std::uint8_t* out, int out_stride, bool average) {
    const std::vector<std::uint8_t>& source = plane == 0 ? ref.y : (plane == 1 ? ref.u : ref.v);
    const int stride = (plane == 0 ? mb_width * 16 : mb_width * 8);
    const int rows = (plane == 0 ? mb_height * 16 : mb_height * 8);
    const int row_step = field ? stride * 2 : stride;
    const int row_count = field ? rows / 2 : rows;
    const std::uint8_t* base = source.data() + (field ? parity_src * stride : 0);
    const int fx = mvx & 1, fy = mvy & 1;
    const int x0 = x + (mvx >> 1), y0 = y + (mvy >> 1);
    auto at = [&](int xx, int yy) {
        xx = std::clamp(xx, 0, stride - 1);
        yy = std::clamp(yy, 0, row_count - 1);
        return static_cast<int>(base[yy * row_step + xx]);
    };
    for (int j = 0; j < h; ++j) {
        for (int i = 0; i < w; ++i) {
            const int a = at(x0 + i, y0 + j);
            int value;
            if (!fx && !fy) value = a;
            else if (fx && !fy) value = (a + at(x0 + i + 1, y0 + j) + 1) >> 1;
            else if (!fx && fy) value = (a + at(x0 + i, y0 + j + 1) + 1) >> 1;
            else value = (a + at(x0 + i + 1, y0 + j) + at(x0 + i, y0 + j + 1) + at(x0 + i + 1, y0 + j + 1) + 2) >> 2;
            std::uint8_t& target = out[j * out_stride + i];
            target = average ? static_cast<std::uint8_t>((target + value + 1) >> 1) : static_cast<std::uint8_t>(value);
        }
    }
}

void Mpeg2Decoder::Impl::Predict(int address, int directions, int motion_type) {
    const int mbx = address % mb_width, mby = address / mb_width;
    const int luma_stride = mb_width * 16, chroma_stride = mb_width * 8;
    bool first = true;
    for (int s = 0; s < 2; ++s) {
        if (!(directions & (s == 0 ? kForward : kBackward))) continue;
        const std::shared_ptr<YuvFrame>& ref = (picture.coding_type == kPFrame) ? newer : (s == 0 ? older : newer);
        // In una P il riferimento è l'ultimo I/P decodificato (`newer` prima che questa immagine lo sostituisca).
        if (!ref) Fail("riferimento mancante");
        const bool average = !first;
        first = false;
        std::uint8_t* luma = current->y.data() + (mby * 16) * luma_stride + mbx * 16;
        std::uint8_t* cb = current->u.data() + (mby * 8) * chroma_stride + mbx * 8;
        std::uint8_t* cr = current->v.data() + (mby * 8) * chroma_stride + mbx * 8;
        if (motion_type == kMotionFrame) {
            const int mvx = vector[0][s][0], mvy = vector[0][s][1];
            const int cx = mvx / 2, cy = mvy / 2;
            PredictBlock(*ref, 0, mbx * 16, mby * 16, mvx, mvy, 0, false, 16, 16, luma, luma_stride, average);
            PredictBlock(*ref, 1, mbx * 8, mby * 8, cx, cy, 0, false, 8, 8, cb, chroma_stride, average);
            PredictBlock(*ref, 2, mbx * 8, mby * 8, cx, cy, 0, false, 8, 8, cr, chroma_stride, average);
        } else {
            for (int r = 0; r < 2; ++r) {
                const int mvx = vector[r][s][0], mvy = vector[r][s][1];
                const int cx = mvx / 2, cy = mvy / 2;
                const int parity = field_select[r][s];
                PredictBlock(*ref, 0, mbx * 16, mby * 8, mvx, mvy, parity, true, 16, 8, luma + r * luma_stride,
                             luma_stride * 2, average);
                PredictBlock(*ref, 1, mbx * 8, mby * 4, cx, cy, parity, true, 8, 4, cb + r * chroma_stride,
                             chroma_stride * 2, average);
                PredictBlock(*ref, 2, mbx * 8, mby * 4, cx, cy, parity, true, 8, 4, cr + r * chroma_stride,
                             chroma_stride * 2, average);
            }
        }
    }
}

// ---- blocchi ----
void Mpeg2Decoder::Impl::DecodeBlocks(int address, bool intra, bool dct_interlaced, int modes) {
    int cbp = 63;  // intra: tutti i sei blocchi
    if (!intra) cbp = (modes & kPattern) ? Lookup(tables.cbp) : 0;
    for (int block = 0; block < 6; ++block) {
        if (!(cbp & (32 >> block))) continue;
        Block(address, block, intra, dct_interlaced);
    }
}

void Mpeg2Decoder::Impl::Block(int address, int index, bool intra, bool interlaced) {
    int coefficients[64] = {};
    const int component = index < 4 ? 0 : index - 3;
    const std::array<std::uint8_t, 64>& scan = picture.alternate_scan ? kAlternate : kZigzag;
    int position = 0;
    int sum = 0;
    if (intra) {
        const int size = Lookup(component == 0 ? tables.dc_luma : tables.dc_chroma);
        int diff = 0;
        if (size) {
            diff = static_cast<int>(bits.Get(size));
            if (!(diff & (1 << (size - 1)))) diff -= (1 << size) - 1;
        }
        dc_pred[component] += diff;
        coefficients[0] = dc_pred[component] * (8 >> picture.intra_dc_precision);
        sum = coefficients[0];
        position = 1;
    }
    const Vlc& table = intra ? (picture.intra_vlc_format ? tables.dct_b15 : tables.dct_b14) : tables.dct_b14;
    bool first = !intra;
    while (true) {
        const Vlc& use = first ? tables.dct_first : table;
        first = false;
        const Vlc::Entry& e = use.At(bits.Peek(use.width()));
        if (e.len == 0) Fail("codice DCT non valido");
        bits.Skip(e.len);
        if (e.a == 64) break;  // fine blocco
        int run, level;
        if (e.a == 65) {  // escape
            run = static_cast<int>(bits.Get(6));
            level = static_cast<int>(bits.Get(12));
            if (level >= 2048) level -= 4096;
        } else {
            run = e.a;
            level = e.b;
            if (bits.Get1()) level = -level;
        }
        position += run;
        if (position >= 64) Fail("coefficiente oltre il blocco");
        const int at = scan[position];
        const int magnitude = std::abs(level);
        int value;
        if (intra) value = (magnitude * quantiser_scale * intra_matrix[at]) >> 4;
        else value = ((2 * magnitude + 1) * quantiser_scale * non_intra_matrix[at]) >> 5;
        if (level < 0) value = -value;
        value = std::clamp(value, -2048, 2047);
        coefficients[at] = value;
        sum += value;
        ++position;
    }
    if (!(sum & 1)) coefficients[63] += (coefficients[63] & 1) ? -1 : 1;  // controllo del disadattamento

    int samples[64];
    InverseDct(coefficients, samples);

    // destinazione
    std::vector<std::uint8_t>* plane;
    int stride, x0, y0, row_step = 1;
    const int mbx = address % mb_width, mby = address / mb_width;
    if (component == 0) {
        plane = &current->y;
        stride = mb_width * 16;
        x0 = mbx * 16 + (index & 1) * 8;
        if (interlaced) {
            y0 = mby * 16 + (index >> 1);
            row_step = 2;
        } else {
            y0 = mby * 16 + (index >> 1) * 8;
        }
    } else {
        plane = component == 1 ? &current->u : &current->v;
        stride = mb_width * 8;
        x0 = mbx * 8;
        y0 = mby * 8;
    }
    for (int j = 0; j < 8; ++j) {
        std::uint8_t* row = plane->data() + (y0 + j * row_step) * stride + x0;
        for (int i = 0; i < 8; ++i) row[i] = intra ? Clamp8(samples[j * 8 + i]) : Clamp8(row[i] + samples[j * 8 + i]);
    }
}

Mpeg2Decoder::Mpeg2Decoder(std::vector<std::uint8_t> stream) : impl_(std::make_unique<Impl>(std::move(stream))) {}
Mpeg2Decoder::~Mpeg2Decoder() = default;
std::shared_ptr<const YuvFrame> Mpeg2Decoder::Next() { return impl_->Next(); }

}  // namespace wargstone

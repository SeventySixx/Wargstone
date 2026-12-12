// Movimenti delle gemme sul tabellone: cGemMovementGravity (caduta), cGemMovementSwap (scambio),
// cGemMovementIllegal (mossa non valida), cGemMovementManaDrain (nessuna mossa possibile) e il loro
// cGemMovementManager (nomi originali, RTTI). Metodi e campi nostri.
//
// Un movimento non sposta la gemma nel modello: dà lo scostamento in punti da sommare alla cella (lato 50).
#pragma once

#include <vector>

namespace wargstone {

struct GemOffset {
    int x = 0, y = 0;
};

enum class GemEventKind {
    Landed,  // caduta finita con velocità sopra 2: il gioco suona `snd_stopgem0..3`, al più una volta ogni 50 ms
    Swap,    // scambio arrivato: le due celle vanno scambiate nel modello
    Drain    // gemma uscita dallo schermo: la cella va svuotata
};

struct GemEvent {
    GemEventKind kind;
    int column, row;                    // cella del movimento
    int other_column = 0, other_row = 0;  // solo per Swap
};

class cGemMovementManager {
public:
    // [Letta] 0x001a72d8: la gemma è già nella cella `row`, viene da `from_row`; `roll` in [0, 1].
    void AddGravity(int column, int from_row, int row, float roll);
    // [Letta] 0x001a7518. `commit`: all'arrivo chiede di scambiare le celle (uno solo dei due lo fa).
    void AddSwap(int column, int row, int target_column, int target_row, bool commit);
    // [Letta] 0x001a7858: va verso la cella vicina e torna, mezzo secondo in tutto.
    void AddIllegal(int column, int row, int target_column, int target_row);
    // [Letta] 0x001a7980: `roll` in [0, 1], `speed_x` in [-4, 4], `speed_y` in [-2, 6] (punti per fotogramma).
    void AddManaDrain(int column, int row, float roll, int speed_x, int speed_y);

    // [Letta] 0x001a7fb8: aggiorna tutti i movimenti, poi toglie quelli finiti. `screen_height` è 768.
    std::vector<GemEvent> Update(float seconds, int screen_height = 768);

    // [Letta] 0x001a8148: scostamento del movimento che ora sta in quella cella.
    GemOffset Offset(int column, int row) const;
    bool Busy() const { return !movements_.empty(); }  // 0x001a8100

private:
    enum class Kind { Gravity, Swap, Illegal, ManaDrain };
    struct Movement {
        Kind kind;
        int column, row;
        float x = 0, y = 0;    // scostamento
        float vx = 0, vy = 0;  // velocità
        float acceleration = 0;
        int from_column = 0, from_row = 0, target_column = 0, target_row = 0;
        float time = 0;
        bool started = false, turned = false, commit = false;
    };
    static void Step(Movement& movement, float seconds);

    std::vector<Movement> movements_;
};

}  // namespace wargstone

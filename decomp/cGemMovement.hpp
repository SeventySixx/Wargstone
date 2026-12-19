// Gem movements on the board: cGemMovementGravity (fall), cGemMovementSwap (swap), cGemMovementIllegal (invalid move),
// cGemMovementManaDrain (no move possible) and their cGemMovementManager (original names, RTTI). Methods and fields are
// ours.
//
// A movement does not move the gem in the model: it gives the offset in points to add to the cell (side 50).
#pragma once

#include <vector>

namespace wargstone {

struct GemOffset {
    int x = 0, y = 0;
};

enum class GemEventKind {
    Landed,  // fall ended with speed above 2: the game plays `snd_stopgem0..3`, at most once every 50 ms
    Swap,    // swap arrived: the two cells must be swapped in the model
    Drain    // gem gone off screen: the cell must be emptied
};

struct GemEvent {
    GemEventKind kind;
    int column, row;                    // cell of the movement
    int other_column = 0, other_row = 0;  // only for Swap
};

class cGemMovementManager {
public:
    // [Read] 0x001a72d8: the gem is already in cell `row`, comes from `from_row`; `roll` in [0, 1].
    void AddGravity(int column, int from_row, int row, float roll);
    // [Read] 0x001a7518. `commit`: on arrival asks to swap the cells (only one of the two does it).
    void AddSwap(int column, int row, int target_column, int target_row, bool commit);
    // [Read] 0x001a7858: goes towards the neighbouring cell and returns, half a second in all.
    void AddIllegal(int column, int row, int target_column, int target_row);
    // [Read] 0x001a7980: `roll` in [0, 1], `speed_x` in [-4, 4], `speed_y` in [-2, 6] (points per frame).
    void AddManaDrain(int column, int row, float roll, int speed_x, int speed_y);

    // [Read] 0x001a7fb8: updates all the movements, then removes the finished ones. `screen_height` is 768.
    std::vector<GemEvent> Update(float seconds, int screen_height = 768);

    // [Read] 0x001a8148: offset of the movement that is now in that cell.
    GemOffset Offset(int column, int row) const;
    bool Busy() const { return !movements_.empty(); }  // 0x001a8100

private:
    enum class Kind { Gravity, Swap, Illegal, ManaDrain };
    struct Movement {
        Kind kind;
        int column, row;
        float x = 0, y = 0;    // offset
        float vx = 0, vy = 0;  // speed
        float acceleration = 0;
        int from_column = 0, from_row = 0, target_column = 0, target_row = 0;
        float time = 0;
        bool started = false, turned = false, commit = false;
    };
    static void Step(Movement& movement, float seconds);

    std::vector<Movement> movements_;
};

}  // namespace wargstone

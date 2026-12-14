#include "cGemMovement.hpp"

#include <algorithm>

namespace wargstone {

namespace {

constexpr float kCell = 50.0f;
constexpr float kSwapSpeed = 250.0f;
constexpr float kIllegalTurn = 0.25f, kIllegalEnd = 0.5f;
constexpr float kDrainSpeedLimit = 400.0f;

float Toward(int from, int to) { return from < to ? kSwapSpeed : from > to ? -kSwapSpeed : 0.0f; }

}  // namespace

void cGemMovementManager::AddGravity(int column, int from_row, int row, float roll) {
    Movement movement{Kind::Gravity, column, row};
    movement.y = static_cast<float>(from_row - row) * kCell;
    movement.acceleration = (roll * 3.0f + 9.0f) * 100.0f;  // 0x001aa438: casuale in [9, 12], per 100
    movements_.push_back(movement);
}

void cGemMovementManager::AddSwap(int column, int row, int target_column, int target_row, bool commit) {
    Movement movement{Kind::Swap, column, row};
    movement.vx = Toward(column, target_column);
    movement.vy = Toward(row, target_row);
    movement.from_column = column;
    movement.from_row = row;
    movement.target_column = target_column;
    movement.target_row = target_row;
    movement.commit = commit;
    movements_.push_back(movement);
}

void cGemMovementManager::AddIllegal(int column, int row, int target_column, int target_row) {
    AddSwap(column, row, target_column, target_row, false);
    movements_.back().kind = Kind::Illegal;
}

void cGemMovementManager::AddManaDrain(int column, int row, float roll, int speed_x, int speed_y) {
    Movement movement{Kind::ManaDrain, column, row};
    movement.acceleration = roll * 8.0f + 10.0f;  // 0x001a9e78
    movement.vx = static_cast<float>(speed_x);
    movement.vy = static_cast<float>(speed_y);
    movements_.push_back(movement);
}

void cGemMovementManager::Step(Movement& m, float seconds) {
    switch (m.kind) {
        case Kind::Gravity:  // 0x001a7498: il primo aggiornamento non muove
            if (!m.started) {
                m.started = true;
                return;
            }
            m.vy += seconds * m.acceleration;
            m.y = std::min(m.y + m.vy * seconds, 0.0f);
            return;
        case Kind::ManaDrain:  // 0x001a7a78: la velocità è per fotogramma, non moltiplicata per il tempo
            m.vy = std::min(m.vy + seconds * m.acceleration, kDrainSpeedLimit);
            m.vx = std::min(m.vx, kDrainSpeedLimit);
            // A 60 fotogrammi al secondo ([Ipotesi]) come l'originale, qualunque sia la frequenza dello schermo.
            m.y += m.vy * seconds * 60.0f;
            m.x += m.vx * seconds * 60.0f;
            return;
        case Kind::Illegal:  // 0x001a78d8
            m.time += seconds;
            if (m.time > kIllegalEnd) {
                m.x = m.y = 0;
            } else if (m.time > kIllegalTurn && !m.turned) {
                m.turned = true;
                m.vx = -m.vx;
                m.vy = -m.vy;
            }
            [[fallthrough]];
        case Kind::Swap:  // 0x001a7670: passata una cella, la cella avanza e lo scostamento riparte da zero
            m.x += m.vx * seconds;
            m.y += m.vy * seconds;
            if (m.vx > 0 && m.x > kCell) {
                m.x = 0;
                ++m.column;
            }
            if (m.vx < 0 && m.x < -kCell) {
                m.x = 0;
                --m.column;
            }
            if (m.vy > 0 && m.y > kCell) {
                m.y = 0;
                ++m.row;
            }
            if (m.vy < 0 && m.y < -kCell) {
                m.y = 0;
                --m.row;
            }
            return;
    }
}

std::vector<GemEvent> cGemMovementManager::Update(float seconds, int screen_height) {
    for (Movement& movement : movements_) Step(movement, seconds);
    std::vector<GemEvent> events;
    const auto done = [&](const Movement& m) {
        switch (m.kind) {
            case Kind::Gravity:
                if (m.y < 0) return false;
                if (m.vy > 2.0f) events.push_back({GemEventKind::Landed, m.column, m.row});
                return true;
            case Kind::Swap:
                if (m.column != m.target_column || m.row != m.target_row) return false;
                if (m.commit) {
                    events.push_back({GemEventKind::Swap, m.from_column, m.from_row, m.target_column, m.target_row});
                }
                return true;
            case Kind::Illegal: return m.time > kIllegalEnd;
            case Kind::ManaDrain:
                if (m.y < static_cast<float>(screen_height)) return false;
                events.push_back({GemEventKind::Drain, m.column, m.row});
                return true;
        }
        return true;
    };
    movements_.erase(std::remove_if(movements_.begin(), movements_.end(), done), movements_.end());
    return events;
}

GemOffset cGemMovementManager::Offset(int column, int row) const {
    for (const Movement& m : movements_) {
        if (m.column == column && m.row == row) return {static_cast<int>(m.x), static_cast<int>(m.y)};
    }
    return {};
}

}  // namespace wargstone

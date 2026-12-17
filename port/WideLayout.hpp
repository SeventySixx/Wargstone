// Aggiunta del porting: la battaglia in 16:9 (1366x768), disposizione approvata dall'utente. Il programma ragiona
// sempre sulle coordinate 4:3 del gioco; qui si dice dove finisce ciascuna.
#pragma once

#include <SDL3/SDL.h>

namespace wargstone::port::wide {

constexpr float kWidth = 1366;
constexpr float kShift = kWidth - 1024;      // il riquadro del nemico va al bordo destro
constexpr float kCentre = kShift / 2;        // le schermate 4:3 restano al centro
constexpr float kScale = 1.36f;              // caselle di 68 invece di 50
constexpr float kGridX = 411, kGridY = 130;  // angolo della griglia
constexpr float kGridSide = 8 * 50 * kScale;
constexpr float kShiftX = kGridX - 312 * kScale, kShiftY = kGridY - 196 * kScale;

// Vero per i punti 4:3 nella zona della griglia, che si ingrandisce.
inline bool InGrid(float x, float y) { return x >= 303 && x < 721 && y >= 190 && y < 600; }

// Le scritte del tabellone: comprende quelle che nascono poco sopra la prima riga.
inline bool OnBoard(float x, float y) { return x >= 303 && x < 721 && y >= 150 && y < 600; }

// Il punto 4:3 del tabellone che, ingrandito con lui, finisce in `at`.
inline SDL_FPoint ToBoard(SDL_FPoint at) { return {(at.x - kShiftX) / kScale, (at.y - kShiftY) / kScale}; }

// I riquadri restano ai bordi, la griglia si ingrandisce, il resto della zona centrale si sposta al centro.
inline SDL_FPoint Place(float x, float y) {
    if (x >= 721) return {x + kShift, y};
    if (x < 303) return {x, y};
    if (InGrid(x, y)) return {x * kScale + kShiftX, y * kScale + kShiftY};
    return {x + kCentre, y};
}

}  // namespace wargstone::port::wide

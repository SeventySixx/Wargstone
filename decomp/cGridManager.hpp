// cGridManager (nome di classe originale, RTTI) - griglia, compatibilità, linee e gemme casuali.
// Nomi di metodi e campi ricostruiti; i nomi delle gemme vengono dagli script (GEM_*).
// Evidenze: docs/analysis/board.md
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <utility>
#include <vector>

#include "cDice.hpp"

namespace wargstone {

// I passi di una mossa nei giochi senza avversario, per chi la vuole mostrare: scambio, linee tolte, caduta.
enum class BoardStep { Swapped, Cleared, Fallen };
using BoardObserver = std::function<void(BoardStep)>;

// Ciò che una prova annuncia a schermo in un passo ([Letto] i creatori dei messaggi: 0x001ac2d8, 0x001ab6d8,
// 0x00154a98, 0x0012e830). Per le linee lunghe (x, y) è la casella di mezzo.
struct BoardNote {
    enum class Kind { LongLine, HeroicEffort, Category, Hammer };
    Kind kind;
    int x = 0, y = 0, length = 0;
};

enum class Gem : std::int32_t {
    Empty = 0,
    Earth = 1,
    Fire = 2,
    Air = 3,
    Water = 4,
    Skull = 5,
    Star = 6,
    Gold = 7,
    WildcardX2 = 8,
    WildcardX3 = 9,
    WildcardX4 = 10,
    WildcardX5 = 11,
    WildcardX6 = 12,
    WildcardX7 = 13,  // valore dal codice (×7); negli script non visto
    WildcardX8 = 14,  // valore dal codice (×8); negli script non visto
    RedSkull = 15,
    Scroll = 16,      // pergamena dello studio degli incantesimi (nome nostro)
    Hammer = 17,      // martelli e incudini della forgia (nome nostro)
};

constexpr bool IsMana(Gem gem) { return gem >= Gem::Earth && gem <= Gem::Water; }
// [Letta] 0x001aba90
constexpr bool IsWildcard(Gem gem) { return gem >= Gem::WildcardX2 && gem <= Gem::WildcardX8; }
// [Verificata] 0x001aba00 (nei casi delle linee osservate in gioco)
bool Compatible(Gem a, Gem b);

struct LineMatch {
    int length = 0;
    // Contatori per voce, già moltiplicati. Indici: 0-3 mana, 4 teschi, 5 oro, 6 stelle,
    // 7 teschi rossi presenti, 8 gemma 16, 9 gemma 17.
    std::array<int, 10> totals{};
    std::vector<std::pair<int, int>> red_skulls;  // posizioni (x, y)
    int multiplier = 1;
};

struct Match {
    int x = 0;
    int y = 0;
    bool horizontal = false;
    LineMatch line;
};

// Coda delle gemme in arrivo (+0x248), indice [x*8 + i]: entra per prima la posizione 7.
using IncomingGems = std::array<Gem, 64>;

class cGridManager {
public:
    static constexpr int kWidth = 8;
    static constexpr int kRows = 9;  // gli script usano le righe 1-8

    // [Letta] 0x001bf008 / 0x001c16c0: qui x parte da 0 (Lua passa x+1).
    Gem at(int x, int y) const { return cells_.at(x).at(y); }
    void set(int x, int y, Gem gem) { cells_.at(x).at(y) = gem; }

    // [Verificata] 0x001abad8 e 0x001ac118 (bonus ai jolly solo [Letta]): linea di almeno 3 gemme che inizia in (x, y).
    // wildcard_bonus è la percentuale BonusCurve(abilità 5) del personaggio, usata solo se la
    // linea contiene un jolly. [Ipotesi] l'arrotondamento in virgola mobile coincide con la FPU PS2.
    std::optional<LineMatch> MatchLine(int x, int y, bool horizontal, float wildcard_bonus = 0.0f) const;

    // [Letta] 0x001a95a8 (DESTROY_GEM): gruppo di una sola cella, da risolvere come una linea.
    Match SingleGem(int x, int y) const;

    // Parte 2. Stato: [Ipotesi] dove non indicato; le condizioni di modalità 5 e 6 non sono ricostruite.

    // [Ipotesi] 0x001aa6f8: righe 1-8, da sinistra, orizzontale prima di verticale.
    std::vector<Match> FindMatches(float wildcard_bonus = 0.0f) const;

    // [Letta] 0x001ad768: scambia due celle (l'adiacenza è controllata altrove).
    void Swap(int x1, int y1, int x2, int y2) { std::swap(cells_.at(x1).at(y1), cells_.at(x2).at(y2)); }
    // [Ipotesi] 0x0015c7b8: lo scambio è lecito se dopo di esso esiste una linea qualsiasi.
    bool IsLegalMove(int x1, int y1, int x2, int y2) const;
    // [Ipotesi] che 0x0015e018 usi lo stesso criterio sulle coppie adiacenti.
    bool HasLegalMove() const;

    // [Ipotesi] 0x001ac2d8, battaglia normale: svuota le linee nell'ordine dato; da 5 gemme in su
    // mette un jolly casuale nella terza cella. Restituisce true se spetta un turno extra
    // (linea di almeno 4). Le due regole dipendono dal flag +0x389, qui supposto attivo.
    // [Verificata] 0x001acd38 (due casi): i teschi rossi abbinati esplodono, svuotando il
    // quadrato 3x3 (righe 1-8) salvo le celle appartenenti a linee; i teschi rossi colpiti
    // esplodono a loro volta ([Letta]). I premi delle gemme distrutte non sono ricostruiti.
    // exploded, se fornito, riceve le gemme distrutte dai teschi rossi.
    // long_lines = indicatore +0x389 ([Letta] 0x001ac2d8, SET_45_PATTERN_ENABLED): spento, le linee da 4 e 5 non danno
    // turno extra né la gemma al centro.
    bool RemoveMatches(const std::vector<Match>& matches, cDice& dice, std::vector<Gem>* exploded = nullptr,
                       bool long_lines = true);

    // Le due parti di RemoveMatches per la risoluzione con i premi, che nel gioco avviene una linea alla volta:
    // celle della linea (ed eventuale jolly da 5), premi, poi l'esplosione. [Verificato] nel gioco: durante i premi
    // le gemme accanto ai teschi rossi sono ancora sul tabellone, e un oggetto può cambiarle.
    void ClearLine(const Match& match, cDice& dice, bool long_lines = true);
    struct Caught {
        int x, y;
        Gem gem;
    };
    // [Letta] 0x001acd38 (voce 7): svuota insieme le celle nei quadrati 3x3 dei teschi rossi, salvo quelle delle
    // linee del passo, e le restituisce nell'ordine dei premi. I teschi rossi tra queste esplodono quando premiati.
    std::vector<Caught> Blast(const std::vector<std::pair<int, int>>& red_skulls, const std::vector<Match>& matches);

    // [Letta] 0x001ad308..0x001ad460: jolly casuale di una linea sotto 5, nella cella lunghezza/2 della
    // linea se è vuota (dopo la rimozione). [Verificato] nel gioco (posizione). true se piazzato.
    bool PlaceChanceWildcard(const Match& match, cDice& dice);

    // [Letta] 0x001a92d8 (usata da TUTORIAL_GAME_SET_GEMS, 0x001c3948): gemma di un carattere del testo.
    // '*' stella, '2'..'8' jolly ×2..×8, 'B' acqua, 'G' terra, 'O' oro, 'R' fuoco, 'S' teschio, 'X' teschio
    // rosso, 'Y' aria; ogni altro carattere (anche la fine del testo) lascia la cella vuota.
    static Gem GemFromTutorialChar(char c);
    // [Letta] 0x001a92d8: scrive la riga y = index + 1 (index 0..7) con un carattere per colonna x = 0..7.
    // Un testo più corto dà celle vuote; [Ipotesi] oltre la fine l'originale legge dati non definiti.
    void SetTutorialRow(int index, const std::string& text);
    // [Letta] 0x001ac2d8 (primo ciclo, 0x001a97a8): i premi si applicano linea per linea e ognuna svuota
    // per prima le proprie celle. [Verificato] nel gioco: in linee sovrapposte il jolly casuale della
    // prima viene cancellato dalla seconda. Chiamarla prima dei premi di ciascuna linea.
    void ClearMatchCells(const Match& match);

    // [Verificata] 0x001aa438: le gemme scendono verso la riga 8 e dalla coda ne entrano altre
    // finché le righe 1-8 sono piene. Le animazioni non sono riprodotte.
    void Settle(IncomingGems& incoming);

private:
    using Marks = std::array<std::array<bool, kRows>, kWidth>;
    void Explode(const std::vector<std::pair<int, int>>& red_skulls, const Marks& matched,
                 std::vector<Gem>* exploded);

    std::array<std::array<Gem, kRows>, kWidth> cells_{};
};

// [Letta] 0x001a8408 e 0x001a8570: se lo script globale di battaglia (QUEST_BATTLE_CUSTOM, quinta stringa)
// definisce una funzione per le gemme, la si chiama prima di estrarre ([Letta] 0x001bb468): argomento 1 per il
// riempimento iniziale, 0 per le gemme in arrivo; un risultato maggiore o uguale a 0 è la gemma e non si estrae
// nulla dal dado del tabellone. Valore negativo = nessuna sostituzione. Vuota = nessuno script.
using GemSource = std::function<int(bool initial)>;
void SetGemSource(GemSource source);

// [Letta] 0x001a84f0
Gem RandomWildcard(cDice& dice);
// [Letta] 0x001a8408 senza la sostituzione da script (0x001bb468).
Gem RandomInitialGem(cDice& dice);
// [Verificata] 0x001a8570 (soglie, modalità normale) senza la sostituzione da script. mode_five: campo +0x1c del singleton
// di 0x00165ab8 uguale a 5.
Gem RandomIncomingGem(cDice& dice, bool mode_five);

// [Letta] 0x001a8ac0: blocco 8x8 iniziale senza linee di tre, con la disposizione di
// IncomingGems (indice x*8+i); scendendo, la posizione i finisce nella riga i+1.
std::array<Gem, 64> MakeInitialGems(cDice& dice);

// [Ipotesi] 0x001a8d50: rigenera tutta la coda, per posizione e poi per colonna.
IncomingGems MakeIncomingGems(cDice& dice, bool mode_five = false);

}  // namespace wargstone

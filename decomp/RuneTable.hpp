// Tabella delle rune (Assets/Runes/Runes.xml) e calcolo dei dati letti dagli script con
// GET_CURRENT_RUNE_BASEDATA (0x001beba8) e GET_CURRENT_RUNE_POWERDATA (0x001bedd0).
// Una runa è un oggetto con codice di 4 caratteri: 'J', base, modificatore, potere ([Letta] 0x00199948,
// 0x001c6d60: parola = c0 | c1<<8 | c2<<16 | c3<<24). Tutti gli oggetti 'J' usano la tabella Lua `JXXX`.
#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace wargstone {

class RuneTable {
public:
    struct Base {
        char code = 0;
        int data = 0;
        std::string id;
        float diff_add = 0, diff_mult = 1;
        int location = 0;  // 0 testa, 1 corpo, 2 arma, 3 varie
    };
    struct Modifier {
        char code = 0;
        float data_add = 0, data_mult = 1, power_add = 0, power_mult = 1;
        std::string id;
        float diff_add = 0, diff_mult = 1;
    };
    struct Power {
        char code = 0;
        int data = 0;
        std::string id;
        float diff_add = 0, diff_mult = 1;
    };
    // Un oggetto forgiabile: il codice, le tre rune e l'icona della coppia base-modifica (<BaseModifier>).
    struct Forged {
        std::string code, base, modifier, power;
        int location = 0, icon = 0;
    };
    std::vector<Forged> AllForged() const;
    // Il numero di una runa da sola, per la sua descrizione (basi e potenze; 0 per le modifiche).
    int DataOf(const std::string& id) const {
        for (const Base& rune : bases_) if (rune.id == id) return rune.data;
        for (const Power& rune : powers_) if (rune.id == id) return rune.data;
        return 0;
    }

    struct Recipe {
        std::string item;  // codice dell'oggetto: 'J' e i caratteri delle tre rune
        int difficulty = 0;
    };

    // Legge il file binario del gioco. Se il formato non è quello atteso restituisce false.
    // [Verificato] sul file: stringhe UTF-16LE terminate da zero dopo 8 + il primo u32, a coppie
    // nome/valore per elemento; il file contiene due copie dello stesso insieme (si legge la prima).
    bool Load(const std::string& path);
    bool LoadFromBytes(const std::string& bytes);

    // Per i test: costruzione diretta.
    void Add(Base base) { bases_.push_back(base); }
    void Add(Modifier modifier) { modifiers_.push_back(modifier); }
    void Add(Power power) { powers_.push_back(power); }

    // [Letta] 0x001beba8: int((dato della base + aggiunta del modificatore) * moltiplicatore + 0.5).
    // [Letta] 0x00146830 e 0x001476a0: oggetto e difficoltà di una runa di base, una di modifica e una di
    // potenza (identificativi come nel salvataggio). Vuoto se una non è del tipo richiesto.
    std::optional<Recipe> Craft(const std::string& base, const std::string& modifier, const std::string& power) const;
    int BaseData(const std::string& item_code) const;
    // Il tipo di una runa per identificativo: 0 base, 1 modifica, 2 potenza, -1 sconosciuta.
    int KindOf(const std::string& id) const {
        for (const Base& rune : bases_) if (rune.id == id) return 0;
        for (const Modifier& rune : modifiers_) if (rune.id == id) return 1;
        for (const Power& rune : powers_) if (rune.id == id) return 2;
        return -1;
    }
    // [Letta] 0x001bedd0: come sopra con il dato del potere e i campi `power_*` del modificatore.
    int PowerData(const std::string& item_code) const;

private:
    // [Letta] 0x0017f5e0: un codice sconosciuto dà il primo record.
    const Base& FindBase(char code) const;
    const Modifier& FindModifier(char code) const;
    const Power& FindPower(char code) const;

    std::vector<Base> bases_;
    std::vector<Modifier> modifiers_;
    std::vector<Power> powers_;
    std::map<std::string, int> icons_;  // identificativi di base e modifica -> icona
};

}  // namespace wargstone

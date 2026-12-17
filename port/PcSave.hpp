// Salvataggio per PC (D-014): un file per eroe e uno per la tabella dei record, in una cartella dell'utente.
// Aggiunta del porting: il gioco usa la memory card. Il record dell'eroe è quello del gioco (`WriteHero`), invariato.
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "HeroSave.hpp"

namespace wargstone::port {

// Contenitore, interi a 32 bit little-endian: "WGSV", versione, tipo (1 eroe, 2 record), posto nell'elenco, byte del
// contenuto, contenuto, CRC-32 di tutto ciò che precede.
class PcSave {
public:
    explicit PcSave(std::filesystem::path folder) : folder_(std::move(folder)) {}

    struct Content {
        std::vector<SaveHero> heroes;       // nell'ordine dell'elenco
        std::vector<std::uint8_t> records;  // vuoto se non c'è
        std::vector<std::string> problems;  // file rovinati o non leggibili
    };
    // Un file rovinato è sostituito dalla sua copia `.bak`.
    Content Load();

    // Vero se qui si è già salvato: il salvataggio PS2 non va più importato.
    bool HasData() const;

    // Riscrive i soli file cambiati, ognuno passando da un file temporaneo e tenendo la versione di prima in `.bak`.
    // Un eroe che non c'è più diventa `.deleted`. Gli eroi si riconoscono dal nome, unico nel gioco.
    // Falso se qualcosa non è stato scritto (`error` dice che cosa).
    bool Write(const std::vector<SaveHero>& heroes, const std::vector<std::uint8_t>& records, std::string& error);

private:
    struct File {
        std::u16string name;
        std::filesystem::path path;
    };

    std::filesystem::path NewHeroPath() const;

    std::filesystem::path folder_;
    std::vector<File> files_;  // i file degli eroi letti o scritti: i soli che si possono togliere
};

}  // namespace wargstone::port

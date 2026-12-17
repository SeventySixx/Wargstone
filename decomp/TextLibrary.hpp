// Libreria dei testi localizzati. Oggetto originale creato da 0x0021b470 (dizionario chiave -> testo); nome preso
// dall'elemento radice dei file (`TextLibrary`), non dall'RTTI.
#pragma once

#include <map>
#include <string>
#include <vector>

namespace wargstone {

class TextLibrary {
public:
    // [Letta] 0x0021b4c8: carica un file una sola volta; ogni `Text` con `tag` non vuoto aggiunge una voce. Con la
    // stessa chiave vale la prima inserita (std::map::insert, 0x002aba78). Nel gioco un percorso senza `\` è preceduto
    // dalla cartella della lingua: qui il chiamante passa il percorso completo.
    bool Load(const std::string& path);
    // [Letta] 0x0021bc48: toglie un file e le sue chiavi.
    void Unload(const std::string& path);

    // [Letta] 0x0021bba0: testo della chiave; se manca, la chiave stessa. Confronto esatto (0x0027d488).
    const std::string& Get(const std::string& key) const;
    // [Letta] 0x001c08c8: il testo usato come formato di printf con un intero. Qui sono espansi `%d`, `%i` (con opzioni e
    // larghezza) e `%%`; il resto resta com'è (il gioco passerebbe tutto alla sua libreria C).
    std::string FormatInt(const std::string& key, int value) const;

    // Aggiunge un testo composto dal programma (nomi e descrizioni degli oggetti forgiati).
    void Add(const std::string& key, const std::string& value) { texts_.emplace(key, value); }

    // I file caricati (serve al porting per cambiare lingua).
    std::vector<std::string> Files() const {
        std::vector<std::string> paths;
        for (const auto& [path, keys] : files_) paths.push_back(path);
        return paths;
    }

    // La chiave di un testo già scritto, o una stringa vuota (serve al porting per cambiare lingua).
    std::string KeyOf(const std::string& value) const {
        for (const auto& [key, text] : texts_) {
            if (text == value) return key;
        }
        return {};
    }

    std::size_t size() const { return texts_.size(); }

private:
    std::map<std::string, std::string> texts_;
    std::map<std::string, std::vector<std::string>> files_;  // percorso -> chiavi del file
};

}  // namespace wargstone

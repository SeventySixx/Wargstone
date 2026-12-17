// Creazione dell'eroe (cCreateHeroMenu, RTTI).
#pragma once

#include <string>
#include <vector>

#include "cSageMenu.hpp"

namespace wargstone {

class cCreateHeroMenu : public cSageMenu {
public:
    void Retext(const TextLibrary& before) override;  // porting
    cCreateHeroMenu() : cSageMenu("CreateHeroMenu") {}
    void OnOpen() override;                     // 0x0010bf60
    void OnCommand(int id) override;            // 0x0010c4a0, 0x0010c090
    void OnSelect(int id, int index) override;  // 0x0010c600

    // Il nome scritto con la tastiera a video (richiesta `OpenScreen`, "Keyboard").
    void SetName(const std::u16string& name);
    const std::u16string& HeroName() const { return name_; }

    // Scrittura del nome col pad (`cEditor`, `0x00228ac8`): il nome più la lettera sotto il cursore.
    // Su e giù cambiano la lettera (tabella `0x002ea9e8`), R1 avanza, L1 cancella.
    void BeginEdit();
    void StepLetter(int direction);
    void Advance();
    void Erase();
    void Type(char16_t letter);  // dalla tastiera del computer
    void EndEdit(bool accept);
    bool editing() const { return !buffer_.empty(); }
    // Il file del ritratto scelto (bitmap `bmp_portraits`), o vuoto.
    std::string PortraitFile() const;

private:
    void Refresh();  // 0x0010bab8
    const ProfessionData& Profession() const;
    void ShowEditor();

    std::vector<std::string> codes_;  // professioni nell'ordine della tendina
    int profession_ = 0, portrait_ = 0;
    bool female_ = false, named_ = false;
    std::u16string name_;
    std::u16string buffer_, before_;  // in scrittura: nome e lettera corrente; nome di prima
};

}  // namespace wargstone

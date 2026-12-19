// Hero creation (cCreateHeroMenu, RTTI).
#pragma once

#include <string>
#include <vector>

#include "cSageMenu.hpp"

namespace wargstone {

class cCreateHeroMenu : public cSageMenu {
public:
    void Retext(const TextLibrary& before) override;  // port
    cCreateHeroMenu() : cSageMenu("CreateHeroMenu") {}
    void OnOpen() override;                     // 0x0010bf60
    void OnCommand(int id) override;            // 0x0010c4a0, 0x0010c090
    void OnSelect(int id, int index) override;  // 0x0010c600

    // The name written with the on-screen keyboard (request `OpenScreen`, "Keyboard").
    void SetName(const std::u16string& name);
    const std::u16string& HeroName() const { return name_; }

    // Writing the name with the pad (`cEditor`, `0x00228ac8`): the name plus the letter under the cursor. Up and down
    // change the letter (table `0x002ea9e8`), R1 advances, L1 deletes.
    void BeginEdit();
    void StepLetter(int direction);
    void Advance();
    void Erase();
    void Type(char16_t letter);  // from the computer keyboard
    void EndEdit(bool accept);
    bool editing() const { return !buffer_.empty(); }
    // The file of the chosen portrait (`bmp_portraits` bitmap), or empty.
    std::string PortraitFile() const;

private:
    void Refresh();  // 0x0010bab8
    const ProfessionData& Profession() const;
    void ShowEditor();
    bool Fits(const std::u16string& name);  // port: short and narrow enough

    std::vector<std::string> codes_;  // professions in drop-down order
    int profession_ = 0, portrait_ = 0;
    bool female_ = false, named_ = false;
    std::u16string name_;
    std::u16string buffer_, before_;  // while writing: name and current letter; previous name
};

}  // namespace wargstone

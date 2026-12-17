// Finestre di avviso e di conferma: cMessageMenu e cYesNoMenu (nomi originali, RTTI).
#pragma once

#include "cSageMenu.hpp"

namespace wargstone {

// Titolo e testo sono chiavi della libreria.
class cMessageMenu : public cSageMenu {
public:
    void Retext(const TextLibrary& before) override;  // porting
    // `screen`: cMessageMenu o cQuestMessageMenu, che hanno gli stessi widget.
    cMessageMenu(std::string title, std::string text, std::function<void()> done = {},
                 std::string screen = "MessageMenu");
    void OnOpen() override;
    void OnCommand(int id) override;

private:
    std::string title_, text_;
    std::function<void()> done_;
};

class cYesNoMenu : public cSageMenu {
public:
    void Retext(const TextLibrary&) override { OnOpen(); }  // porting
    // `yes` e `no`: chiavi delle scritte dei pulsanti.
    cYesNoMenu(std::string title, std::string text, std::function<void(bool)> answer, std::string yes = "[YES]",
               std::string no = "[NO]");
    void OnOpen() override;
    void OnCommand(int id) override;  // [Letta] 0x0015bb20: 0 no, 1 sì

private:
    std::string title_, text_;
    std::function<void(bool)> answer_;
    std::string yes_, no_;
};

}  // namespace wargstone

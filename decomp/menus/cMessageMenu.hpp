// Notice and confirmation windows: cMessageMenu and cYesNoMenu (original names, RTTI).
#pragma once

#include "cSageMenu.hpp"

namespace wargstone {

// Title and text are library keys.
class cMessageMenu : public cSageMenu {
public:
    void Retext(const TextLibrary& before) override;  // port
    // `screen`: cMessageMenu or cQuestMessageMenu, which have the same widgets.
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
    void Retext(const TextLibrary&) override { OnOpen(); }  // port
    // `yes` and `no`: keys of the button writings.
    cYesNoMenu(std::string title, std::string text, std::function<void(bool)> answer, std::string yes = "[YES]",
               std::string no = "[NO]");
    void OnOpen() override;
    void OnCommand(int id) override;  // [Read] 0x0015bb20: 0 no, 1 yes

private:
    std::string title_, text_;
    std::function<void(bool)> answer_;
    std::string yes_, no_;
};

}  // namespace wargstone

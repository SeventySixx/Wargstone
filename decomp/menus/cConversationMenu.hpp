// The dialogue window (cConversationMenu), the short popups and the two-player duel (cHeadToHeadMenu); original names,
// RTTI.
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "../cConversation.hpp"
#include "cSageMenu.hpp"

namespace wargstone {

class cConversationMenu : public cSageMenu {
public:
    void Retext(const TextLibrary& before) override;  // port
    using ScriptCall = std::function<void(const std::string& object, const std::string& function)>;
    cConversationMenu(cConversation conversation, bool male, bool young, ScriptCall call, std::function<void()> done)
        : cSageMenu("ConversationMenu"), conversation_(std::move(conversation)), male_(male), young_(young),
          call_(std::move(call)), done_(std::move(done)) {}
    void OnOpen() override;
    void OnCommand(int id) override;  // 0x00109f88: 10 skips

    // Button 0 (0x0010a060): on an incomplete page it completes it, then moves to the next page or line.
    void Advance();
    // 0x0010a7d0: opening (state 0), entrance of the balloon at every line (1), then writing, one letter every 25 ms
    // (2).
    void Update(double seconds);
    float Opening() const;   // how open the window is, from 0 to 1
    float Entrance() const;  // how far the balloon has entered, from 0 to 1
    const std::string& Line() const { return line_; }
    std::vector<std::string> Visible() const;  // the rows of the page, up to the last letter written
    bool More() const;  // page complete and the line continues (state 4)
    // [Read] 0x0010b0c8: the balloon's arrow blinks, on for 24 frames out of 40 (at 50 Hz).
    bool Arrow() const;
    int Speaker() const { return speaker_; }
    const cConversation& Conversation() const { return conversation_; }

private:
    bool Step();  // false when the dialogue is over
    void Finish();
    void Wrap();  // splits the line into rows
    std::size_t PageEnd() const;
    std::size_t PageLetters() const;
    bool Ready() const;  // window open and balloon in its place
    bool Typed() const { return Ready() && typed_ >= PageLetters(); }

    cConversation conversation_;
    bool male_, young_;
    ScriptCall call_;
    std::function<void()> done_;
    std::string line_, line_key_;
    std::vector<std::string> rows_;
    std::size_t page_ = 0, typed_ = 0;  // first row of the page and letters written
    double clock_ = 0, blink_ = 0, opened_ = 0, entered_ = 0;  // seconds
    int speaker_ = 0;
};

// A notice without buttons, closed by the program when it is time (cShortMessageMenu, cOppTuteMenu).
class cShortMessageMenu : public cSageMenu {
public:
    void Retext(const TextLibrary&) override { OnOpen(); }  // port
    explicit cShortMessageMenu(std::string text, std::string screen = "ShortMessageMenu")
        : cSageMenu(std::move(screen)), text_(std::move(text)) {}
    void OnOpen() override { SetText("str_message", Game().Text(text_)); }

private:
    std::string text_;
};

class cSmallMessageMenu : public cSageMenu {
public:
    void Retext(const TextLibrary&) override { OnOpen(); }  // port
    cSmallMessageMenu(std::string heading, std::string text, std::function<void()> done = {})
        : cSageMenu("SmallMessageMenu"), heading_(std::move(heading)), text_(std::move(text)), done_(std::move(done)) {}
    void OnOpen() override;
    void OnCommand(int id) override;  // 0x00138b80

private:
    std::string heading_, text_;
    std::function<void()> done_;
};

class cHeadToHeadMenu : public cSageMenu {
public:
    void Retext(const TextLibrary& before) override;  // port
    cHeadToHeadMenu() : cSageMenu("HeadToHeadMenu") {}
    // Port: reopened when the duel is over, with the previous choices.
    cHeadToHeadMenu(int first, int second, bool handicap)
        : cSageMenu("HeadToHeadMenu"), hero_{first, second}, handicap_(handicap), chosen_(true) {}
    int Hero(int player) const { return hero_[player]; }
    void OnOpen() override;                     // 0x0011d490
    void OnCommand(int id) override;            // 0x0011d9f8
    void OnSelect(int id, int index) override;  // id of the two drop-downs

    void OnFocusBack() override { Refresh(); }  // points spent in the meantime

    void NextHero(int player, int direction);  // cross of the respective pad
    // [Read] 0x0011dc88: `x` opens the inventory of the hero of whoever presses (0x00120368), `y` the points to spend
    // (0x0011eeb0, not if they already said they are ready). False if nothing opens.
    bool OpenInventory(int player);
    bool OpenLevelUp(int player);
    // [Read] 0x0011e410: for whoever is ready the arrows, "Inventory" and "Level Up" disappear.
    void SetReady(int player, bool ready);
    int HeroOf(int player) const { return hero_[player]; }
    bool handicap() const { return handicap_; }

private:
    void Refresh();
    bool CanLevelUp(int player);  // 0x0011ee28
    void FillLimits();  // the time drop-down

    int hero_[2] = {0, -1};
    bool handicap_ = false;
    bool chosen_ = false;  // the heroes are already chosen
    bool ready_[2] = {};   // +0x80, +0x81
};

}  // namespace wargstone

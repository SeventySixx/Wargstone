// La finestra dei dialoghi (cConversationMenu), i popup brevi e la sfida a due (cHeadToHeadMenu); nomi originali, RTTI.
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "../cConversation.hpp"
#include "cSageMenu.hpp"

namespace wargstone {

class cConversationMenu : public cSageMenu {
public:
    void Retext(const TextLibrary& before) override;  // porting
    using ScriptCall = std::function<void(const std::string& object, const std::string& function)>;
    cConversationMenu(cConversation conversation, bool male, bool young, ScriptCall call, std::function<void()> done)
        : cSageMenu("ConversationMenu"), conversation_(std::move(conversation)), male_(male), young_(young),
          call_(std::move(call)), done_(std::move(done)) {}
    void OnOpen() override;
    void OnCommand(int id) override;  // 0x00109f88: 10 salta

    // Tasto 0 (0x0010a060): a pagina incompleta la completa, poi passa alla pagina o alla battuta seguente.
    void Advance();
    // 0x0010a7d0: apertura (stato 0), entrata del fumetto a ogni battuta (1), poi scrittura, una lettera ogni 25 ms (2).
    void Update(double seconds);
    float Opening() const;   // quanto è aperta la finestra, da 0 a 1
    float Entrance() const;  // quanto è entrato il fumetto, da 0 a 1
    const std::string& Line() const { return line_; }
    std::vector<std::string> Visible() const;  // le righe della pagina, fino all'ultima lettera scritta
    bool More() const;  // pagina completa e la battuta continua (stato 4)
    // [Letto] 0x0010b0c8: la freccia del fumetto lampeggia, accesa 24 fotogrammi su 40 (a 50 Hz).
    bool Arrow() const;
    int Speaker() const { return speaker_; }
    const cConversation& Conversation() const { return conversation_; }

private:
    bool Step();  // falso a dialogo finito
    void Finish();
    void Wrap();  // divide la battuta in righe
    std::size_t PageEnd() const;
    std::size_t PageLetters() const;
    bool Ready() const;  // finestra aperta e fumetto al suo posto
    bool Typed() const { return Ready() && typed_ >= PageLetters(); }

    cConversation conversation_;
    bool male_, young_;
    ScriptCall call_;
    std::function<void()> done_;
    std::string line_, line_key_;
    std::vector<std::string> rows_;
    std::size_t page_ = 0, typed_ = 0;  // prima riga della pagina e lettere scritte
    double clock_ = 0, blink_ = 0, opened_ = 0, entered_ = 0;  // secondi
    int speaker_ = 0;
};

// Un avviso senza tasti, chiuso dal programma quando è il momento (cShortMessageMenu, cOppTuteMenu).
class cShortMessageMenu : public cSageMenu {
public:
    void Retext(const TextLibrary&) override { OnOpen(); }  // porting
    explicit cShortMessageMenu(std::string text, std::string screen = "ShortMessageMenu")
        : cSageMenu(std::move(screen)), text_(std::move(text)) {}
    void OnOpen() override { SetText("str_message", Game().Text(text_)); }

private:
    std::string text_;
};

class cSmallMessageMenu : public cSageMenu {
public:
    void Retext(const TextLibrary&) override { OnOpen(); }  // porting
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
    void Retext(const TextLibrary& before) override;  // porting
    cHeadToHeadMenu() : cSageMenu("HeadToHeadMenu") {}
    // Porting: riaperta a sfida finita, con le scelte di prima.
    cHeadToHeadMenu(int first, int second, bool handicap)
        : cSageMenu("HeadToHeadMenu"), hero_{first, second}, handicap_(handicap), chosen_(true) {}
    int Hero(int player) const { return hero_[player]; }
    void OnOpen() override;                     // 0x0011d490
    void OnCommand(int id) override;            // 0x0011d9f8
    void OnSelect(int id, int index) override;  // id delle due tendine

    void OnFocusBack() override { Refresh(); }  // punti spesi nel frattempo

    void NextHero(int player, int direction);  // croce del rispettivo pad
    // [Letta] 0x0011dc88: `x` apre l'inventario dell'eroe di chi preme (0x00120368), `y` i punti da spendere
    // (0x0011eeb0, non se ha già detto di essere pronto). Falso se non si apre nulla.
    bool OpenInventory(int player);
    bool OpenLevelUp(int player);
    // [Letta] 0x0011e410: a chi è pronto spariscono frecce, «Inventario» e «Liv. Succ.».
    void SetReady(int player, bool ready);
    int HeroOf(int player) const { return hero_[player]; }
    bool handicap() const { return handicap_; }

private:
    void Refresh();
    bool CanLevelUp(int player);  // 0x0011ee28
    void FillLimits();  // la tendina del tempo

    int hero_[2] = {0, -1};
    bool handicap_ = false;
    bool chosen_ = false;  // gli eroi sono già scelti
    bool ready_[2] = {};   // +0x80, +0x81
};

}  // namespace wargstone

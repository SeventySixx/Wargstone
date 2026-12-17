// Le schermate di sola lettura e le scelte prima di uno scontro; nomi originali, RTTI.
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "cSageMenu.hpp"

namespace wargstone {

// Il nemico che sbarra la strada: di una missione, di un incontro o di un custode di rune.
class cMonsterInfoMenu : public cSageMenu {
public:
    void Retext(const TextLibrary&) override { OnOpen(); }  // porting
    enum class Source { Quest, Encounter, RuneKeeper };
    enum class Choice { Fight, Cancel, Capture, Avoid };
    struct Setup {
        Source source = Source::Quest;
        std::string monster;
        std::string speech;   // chiave: la frase dell'incontro (str_message2)
        bool capturable = false;
        int level = 0;        // del nemico, per «Evita»
        std::string name;     // chiave: il nome che la missione dà al nemico
    };
    cMonsterInfoMenu(int hero, Setup setup, std::function<void(Choice)> chosen)
        : cSageMenu("MonsterInfoMenu"), hero_(hero), setup_(std::move(setup)), chosen_(std::move(chosen)) {}
    void OnOpen() override;           // 0x00139358, 0x00139a60
    void OnCommand(int id) override;  // 0x00139740
    const std::string& monster() const { return setup_.monster; }

private:
    int hero_;
    Setup setup_;
    std::function<void(Choice)> chosen_;
};

struct RewardRow {
    enum class Kind { Gold, Experience, Award, Item };
    Kind kind = Kind::Gold;
    std::string code, text;  // premio o oggetto; la riga scritta
};

// La ricompensa di una missione; alla chiusura lo script continua (0x0013faf8).
class cQuestRewardMenu : public cSageMenu {
public:
    void Retext(const TextLibrary&) override { OnOpen(); }  // porting
    cQuestRewardMenu(std::string title, std::string text, std::vector<RewardRow> rows, std::function<void()> done)
        : cSageMenu("QuestRewardMenu"), title_(std::move(title)), text_(std::move(text)),
          rows_(std::move(rows)), done_(std::move(done)) {}
    void OnOpen() override;
    void OnCommand(int id) override;
    const std::vector<RewardRow>& Rows() const { return rows_; }

private:
    std::string title_, text_;
    std::vector<RewardRow> rows_;
    std::function<void()> done_;
};

// Un suggerimento (cTutorialMenu): A lo chiude; l'altro tasto chiede di non mostrarne più.
class cTutorialMenu : public cSageMenu {
public:
    cTutorialMenu() : cSageMenu("TutorialMenu") {}
    void OnCommand(int id) override;  // 0x001df558
};

class cSplashMenu : public cSageMenu {
public:
    void Retext(const TextLibrary&) override { OnOpen(); }  // porting
    explicit cSplashMenu(std::function<void()> done) : cSageMenu("SplashMenu"), done_(std::move(done)) {}
    void OnOpen() override;           // 0x00157b08
    void OnCommand(int id) override;

private:
    std::function<void()> done_;
};

class cCreditsMenu : public cSageMenu {
public:
    // `ending`: alla fine della storia, con l'avviso che si può continuare a giocare.
    explicit cCreditsMenu(bool ending = false) : cSageMenu("CreditsMenu"), ending_(ending) {}
    void OnCommand(int id) override;  // 0x0010e618

private:
    bool ending_;
};

}  // namespace wargstone

// The read-only screens and the choices before a fight; original names, RTTI.
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "cSageMenu.hpp"

namespace wargstone {

// The enemy blocking the way: of a quest, of an encounter or of a rune keeper.
class cMonsterInfoMenu : public cSageMenu {
public:
    void Retext(const TextLibrary&) override { OnOpen(); }  // port
    enum class Source { Quest, Encounter, RuneKeeper };
    enum class Choice { Fight, Cancel, Capture, Avoid };
    struct Setup {
        Source source = Source::Quest;
        std::string monster;
        std::string speech;   // key: the encounter's sentence (str_message2)
        bool capturable = false;
        int level = 0;        // of the enemy, for "Avoid"
        std::string name;     // key: the name the quest gives the enemy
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
    std::string code, text;  // award or item; the written row
};

// The reward of a quest; on closing the script continues (0x0013faf8).
class cQuestRewardMenu : public cSageMenu {
public:
    void Retext(const TextLibrary&) override { OnOpen(); }  // port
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

// A hint (cTutorialMenu): A closes it; the other button asks not to show any more.
class cTutorialMenu : public cSageMenu {
public:
    cTutorialMenu() : cSageMenu("TutorialMenu") {}
    void OnCommand(int id) override;  // 0x001df558
};

class cSplashMenu : public cSageMenu {
public:
    void Retext(const TextLibrary&) override { OnOpen(); }  // port
    explicit cSplashMenu(std::function<void()> done) : cSageMenu("SplashMenu"), done_(std::move(done)) {}
    void OnOpen() override;           // 0x00157b08
    void OnCommand(int id) override;

private:
    std::function<void()> done_;
};

class cCreditsMenu : public cSageMenu {
public:
    // `ending`: at the end of the story, with the notice that you can keep playing.
    explicit cCreditsMenu(bool ending = false) : cSageMenu("CreditsMenu"), ending_(ending) {}
    void OnCommand(int id) override;  // 0x0010e618
    bool ending() const { return ending_; }

private:
    bool ending_;
};

}  // namespace wargstone

// The quests offered by a city (cGetQuestMenu, cGetQuestConfirmMenu) and the box of the one in progress
// (cQuestInfoMenu); original names, RTTI.
#pragma once

#include <string>
#include <vector>

#include "cSageMenu.hpp"

namespace wargstone {

struct QuestRow {
    const QuestData* quest = nullptr;
    bool repeat = false;  // already succeeded: [_REPEAT_]
    bool locked = false;  // level too low: [_LEVELN_]
};

constexpr std::size_t kQuestRows = 10;

// [Read] 0x0011bbb0 and 0x0011c898: first the accessible ones, the important ones at the top, then the new ones, by
// name; at the end those of too high a level, by level. [Hypothesis] beyond ten rows the others are left out.
std::vector<QuestRow> CityQuests(const MenuGame& game, const SaveHero& hero, const std::string& place);

class cGetQuestMenu : public cSageMenu {
public:
    void Retext(const TextLibrary& before) override;  // port
    cGetQuestMenu(int hero, std::string place)
        : cSageMenu("GetQuestMenu"), hero_(hero), place_(std::move(place)) {}
    void OnOpen() override;                     // 0x0011bbb0
    void OnCommand(int id) override;            // 0x0011c950
    void OnSelect(int id, int index) override;  // chosen row

    const std::vector<QuestRow>& Rows() const { return rows_; }

private:
    int hero_, selected_ = 0;
    std::string place_;
    std::vector<QuestRow> rows_;
};

class cGetQuestConfirmMenu : public cSageMenu {
public:
    void Retext(const TextLibrary&) override { OnOpen(); }  // port
    cGetQuestConfirmMenu(int hero, const QuestData& quest)
        : cSageMenu("GetQuestConfirmMenu"), hero_(hero), quest_(&quest) {}
    void OnOpen() override;           // 0x0011b5f0
    void OnCommand(int id) override;  // 0x0011b768

private:
    int hero_;
    const QuestData* quest_;
};

class cQuestInfoMenu : public cSageMenu {
public:
    void Retext(const TextLibrary&) override { OnOpen(); }  // port
    cQuestInfoMenu(int hero, const QuestData& quest, QuestStatus status)
        : cSageMenu("QuestInfoMenu"), hero_(hero), quest_(&quest), status_(std::move(status)) {}
    void OnOpen() override;           // 0x0013e130
    void OnCommand(int id) override;  // 0x0013e7a8

private:
    int hero_;
    const QuestData* quest_;
    QuestStatus status_;
};

}  // namespace wargstone

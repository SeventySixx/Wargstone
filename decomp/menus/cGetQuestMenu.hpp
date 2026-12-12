// Le missioni offerte da una città (cGetQuestMenu, cGetQuestConfirmMenu) e il riquadro di quella in corso
// (cQuestInfoMenu); nomi originali, RTTI.
#pragma once

#include <string>
#include <vector>

#include "cSageMenu.hpp"

namespace wargstone {

struct QuestRow {
    const QuestData* quest = nullptr;
    bool repeat = false;  // già riuscita: [_REPEAT_]
    bool locked = false;  // livello troppo basso: [_LEVELN_]
};

constexpr std::size_t kQuestRows = 10;

// [Letta] 0x0011bbb0 e 0x0011c898: prima quelle accessibili, le importanti in testa, poi le nuove, per nome; in coda
// quelle di livello troppo alto, per livello. [Ipotesi] oltre le dieci righe le altre restano fuori.
std::vector<QuestRow> CityQuests(const MenuGame& game, const SaveHero& hero, const std::string& place);

class cGetQuestMenu : public cSageMenu {
public:
    cGetQuestMenu(int hero, std::string place)
        : cSageMenu("GetQuestMenu"), hero_(hero), place_(std::move(place)) {}
    void OnOpen() override;                     // 0x0011bbb0
    void OnCommand(int id) override;            // 0x0011c950
    void OnSelect(int id, int index) override;  // riga scelta

    const std::vector<QuestRow>& Rows() const { return rows_; }

private:
    int hero_, selected_ = 0;
    std::string place_;
    std::vector<QuestRow> rows_;
};

class cGetQuestConfirmMenu : public cSageMenu {
public:
    cGetQuestConfirmMenu(int hero, const QuestData& quest)
        : cSageMenu("GetQuestConfirmMenu"), hero_(hero), quest_(&quest) {}
    void OnOpen() override;           // 0x0011b5f0
    void OnCommand(int id) override;  // 0x0011b768

private:
    int hero_;
    const QuestData* quest_;
};

// Quello che lo script della missione sa dire di sé.
struct QuestStatus {
    std::string progress;  // OnQueryProgress
    int percentage = 0;    // OnQueryPercentage
    int difficulty = 0;    // 0..4
};

class cQuestInfoMenu : public cSageMenu {
public:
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

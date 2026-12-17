// La scheda di un compagno (cCompanionMenu) e il congedo (cDepartureMenu); nomi originali, RTTI.
#pragma once

#include <string>

#include "cSageMenu.hpp"

namespace wargstone {

class cCompanionMenu : public cSageMenu {
public:
    void Retext(const TextLibrary&) override { Refresh(); }  // porting
    // `joined`: compagno appena arrivato (da una missione), senza azioni.
    cCompanionMenu(int hero, const CompanionData& companion, bool joined = false,
                   std::function<void()> done = {})
        : cSageMenu("CompanionMenu"), hero_(hero), companion_(&companion), joined_(joined), done_(std::move(done)) {}
    void OnOpen() override;           // 0x00108818
    void OnCommand(int id) override;  // 0x00109188
    void OnFocusBack() override { Refresh(); }

private:
    void Refresh();

    int hero_;
    const CompanionData* companion_;
    bool joined_;
    std::function<void()> done_;
};

class cDepartureMenu : public cSageMenu {
public:
    void Retext(const TextLibrary&) override { OnOpen(); }  // porting
    cDepartureMenu(int hero, const CompanionData& companion)
        : cSageMenu("DepartureMenu"), hero_(hero), companion_(&companion) {}
    void OnOpen() override;           // 0x0010ec70
    void OnCommand(int id) override;  // 0x0010ee90, 0x0010ef90

private:
    int hero_;
    const CompanionData* companion_;
};

}  // namespace wargstone

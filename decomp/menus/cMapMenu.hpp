// La mappa (cMapMenu) e il menu del luogo (cCampaignPopupMenu); nomi originali, RTTI.
#pragma once

#include <string>
#include <vector>

#include "cSageMenu.hpp"

namespace wargstone {

class cMapMenu : public cSageMenu {
public:
    void Retext(const TextLibrary&) override { Refresh(); }  // porting
    explicit cMapMenu(int hero) : cSageMenu("MapMenu"), hero_(hero) {}
    void OnOpen() override;           // 0x001335e8, 0x00135928
    void OnCommand(int id) override;  // 0x001337f0
    void OnFocusBack() override { Refresh(); }

    // Il cursore della mappa: nome e descrizione del luogo indicato.
    void Point(const std::string& place);
    // Confermare un luogo: se l'eroe è lì si apre il suo menu, altrimenti parte il viaggio.
    void Choose(const std::string& place);

private:
    SaveHero& Hero() { return Game().heroes.at(static_cast<std::size_t>(hero_)); }
    void Refresh();

    int hero_;
    std::string pointed_;
};

class cCampaignPopupMenu : public cSageMenu {
public:
    void Retext(const TextLibrary&) override { OnOpen(); }  // porting
    struct Entry {
        PlaceAction action = PlaceAction::Inventory;
        bool cancel = false;
        std::string label;
        std::string quest;  // QuestStep
    };
    cCampaignPopupMenu(int hero, std::string place)
        : cSageMenu("CampaignPopupMenu"), hero_(hero), place_(std::move(place)) {}
    bool HasLayout() const override { return false; }  // [Letta] costruito dal codice
    void OnOpen() override;           // 0x00172e28
    void OnCommand(int index) override;  // la voce scelta

    const std::vector<Entry>& Entries() const { return entries_; }

private:
    int hero_;
    std::string place_;
    std::vector<Entry> entries_;
};

}  // namespace wargstone

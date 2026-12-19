// The map (cMapMenu) and the place menu (cCampaignPopupMenu); original names, RTTI.
#pragma once

#include <string>
#include <vector>

#include "cSageMenu.hpp"

namespace wargstone {

class cMapMenu : public cSageMenu {
public:
    void Retext(const TextLibrary&) override { Refresh(); }  // port
    explicit cMapMenu(int hero) : cSageMenu("MapMenu"), hero_(hero) {}
    void OnOpen() override;           // 0x001335e8, 0x00135928
    void OnCommand(int id) override;  // 0x001337f0
    void OnFocusBack() override { Refresh(); }

    // The map cursor: name and description of the pointed place.
    void Point(const std::string& place);
    // Confirming a place: if the hero is there its menu opens, otherwise the journey starts.
    void Choose(const std::string& place);

private:
    SaveHero& Hero() { return Game().heroes.at(static_cast<std::size_t>(hero_)); }
    void Refresh();

    int hero_;
    std::string pointed_;
};

class cCampaignPopupMenu : public cSageMenu {
public:
    void Retext(const TextLibrary&) override { OnOpen(); }  // port
    struct Entry {
        PlaceAction action = PlaceAction::Inventory;
        bool cancel = false;
        std::string label;
        std::string quest;  // QuestStep
    };
    cCampaignPopupMenu(int hero, std::string place)
        : cSageMenu("CampaignPopupMenu"), hero_(hero), place_(std::move(place)) {}
    bool HasLayout() const override { return false; }  // [Read] built by the code
    void OnOpen() override;           // 0x00172e28
    void OnCommand(int index) override;  // the chosen entry

    const std::vector<Entry>& Entries() const { return entries_; }

private:
    int hero_;
    std::string place_;
    std::vector<Entry> entries_;
};

}  // namespace wargstone

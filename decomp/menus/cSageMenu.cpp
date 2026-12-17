#include "cSageMenu.hpp"

#include <algorithm>

namespace wargstone {

MenuGame& cSageMenu::Game() { return stack_->Game(); }

void cSageMenu::Show(const std::string& widget, bool shown) {
    if (Widget* found = layout_.Find(widget)) found->visible = found->enabled = shown;
}

void cSageMenu::Enable(const std::string& widget, bool enabled) {
    if (Widget* found = layout_.Find(widget)) found->enabled = enabled;
}

// Aggiunta del porting: dopo un cambio di lingua. I testi scritti dal programma restano fino alla riapertura.
void cMenuStack::Retranslate(const TextLibrary& before) {
    for (const auto& menu : menus_) {
        for (Widget& widget : menu->layout_.Widgets()) {
            if (!widget.key.empty() && widget.text == widget.shown) widget.text = widget.shown = game_.Text(widget.key);
        }
        menu->Retext(before);
        menu->HideTwinButtons();
    }
}

void cSageMenu::SetText(const std::string& widget, const std::string& text) {
    if (Widget* found = layout_.Find(widget)) found->text = text;
}

void cSageMenu::SetItems(const std::string& widget, const std::vector<std::string>& keys, int selection) {
    Widget* found = layout_.Find(widget);
    if (!found) return;
    found->items.clear();
    for (const std::string& key : keys) found->items.push_back(Game().Text(key));
    found->selection = std::clamp(selection, -1, static_cast<int>(keys.size()) - 1);
    found->text = found->selection < 0 ? "" : found->items[static_cast<std::size_t>(found->selection)];
}

void cSageMenu::Close() { stack_->Close(name_); }

std::string cSageMenu::Format(const std::string& key, int value) {
    return Game().texts ? Game().texts->FormatInt(key, value) : key;
}

std::string Utf8(const std::u16string& text) {
    std::string out;
    for (const char16_t unit : text) {
        const unsigned value = unit;
        if (value < 0x80) {
            out += static_cast<char>(value);
        } else if (value < 0x800) {
            out += static_cast<char>(0xC0 | (value >> 6));
            out += static_cast<char>(0x80 | (value & 0x3F));
        } else {
            out += static_cast<char>(0xE0 | (value >> 12));
            out += static_cast<char>(0x80 | ((value >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (value & 0x3F));
        }
    }
    return out;
}

void cSageMenu::HideTwinButtons() {
    // [Verificato in gioco] (conferma di uscita) su PS2 un bottone a schermo che ripete un comando del pad non si vede.
    for (const Widget& pad : layout_.Widgets()) {
        if (pad.kind != WidgetKind::GamepadButton || !pad.visible) continue;
        for (const Widget& button : layout_.Widgets()) {
            if (button.kind == WidgetKind::TextButton && button.id == pad.id) layout_.Find(button.name)->visible = false;
        }
    }
}

cSageMenu* cMenuStack::Find(const std::string& name) {
    for (auto& menu : menus_) {
        if (menu->name_ == name) return menu.get();
    }
    return nullptr;
}

cSageMenu* cMenuStack::Open(std::unique_ptr<cSageMenu> menu) {
    if (cSageMenu* open = Find(menu->name_)) return open;
    if (menu->HasLayout() && !loader_(menu->name_, menu->layout_)) return nullptr;
    menu->stack_ = this;
    menu->focus_ = menu->layout_.Entry();
    // Il testo dei file è una chiave della libreria.
    // Uno per uno: più caselle possono avere lo stesso nome (le intestazioni dei record).
    for (Widget& widget : menu->layout_.Widgets()) {
        if (widget.text.empty()) continue;
        widget.key = widget.text;
        widget.text = widget.shown = game_.Text(widget.key);
    }
    cSageMenu* opened = menu.get();
    menus_.push_back(std::move(menu));
    ++depth_;
    const std::string name = opened->name_;  // OnOpen può chiudere la schermata stessa
    opened->OnOpen();
    --depth_;
    opened->HideTwinButtons();
    Collect();
    return Find(name);
}

void cMenuStack::Close(const std::string& name) {
    for (std::size_t i = 0; i < menus_.size(); ++i) {
        if (menus_[i]->name_ != name) continue;
        const bool top = i + 1 == menus_.size();
        closed_.push_back(std::move(menus_[i]));
        menus_.erase(menus_.begin() + static_cast<std::ptrdiff_t>(i));
        if (top && !menus_.empty()) menus_.back()->OnFocusBack();
        break;
    }
    Collect();
}

void cMenuStack::Collect() {
    if (depth_ == 0) closed_.clear();
}

void cMenuStack::Move(const std::string& direction) {
    cSageMenu* menu = Top();
    if (!menu) return;
    const std::string next = menu->layout_.Neighbour(menu->focus_, direction);
    if (next.empty()) return;
    menu->focus_ = next;
    menu->OnFocusMoved();
}

bool cMenuStack::Press(const std::string& widget) {
    cSageMenu* menu = Top();
    if (!menu) return false;
    const Widget* found = menu->layout_.Find(widget);
    if (!found || !found->visible || !found->enabled) return false;
    const int id = found->id;
    // [Letto] i file dei menu: <Sound name="asset_buttsound" pressed="snd_buttdown" released="snd_buttup"/>.
    if (!found->Attribute("sound").empty()) {
        Sound("snd_buttdown");
        Sound("snd_buttup");
    }
    ++depth_;
    menu->OnCommand(id);
    --depth_;
    Collect();
    return true;
}

bool cMenuStack::Button(const std::string& button) {
    cSageMenu* menu = Top();
    if (!menu) return false;
    for (const Widget& widget : menu->layout_.Widgets()) {
        if ((widget.kind == WidgetKind::GamepadButton || widget.kind == WidgetKind::Editor) && widget.visible && widget.enabled &&
            widget.Attribute("gp_button") == button) {
            return Press(widget.name);
        }
    }
    return false;
}

void cMenuStack::Select(const std::string& widget, int index) {
    cSageMenu* menu = Top();
    if (!menu) return;
    Widget* found = menu->layout_.Find(widget);
    if (!found || !found->enabled || index < 0 || index >= static_cast<int>(found->items.size())) return;
    found->selection = index;
    found->text = found->items[static_cast<std::size_t>(index)];
    const int id = found->id;
    ++depth_;
    menu->OnSelect(id, index);
    --depth_;
    Collect();
}

void cMenuStack::Run(const std::function<void(cSageMenu&)>& action) {
    cSageMenu* menu = Top();
    if (!menu) return;
    ++depth_;
    action(*menu);
    --depth_;
    Collect();
}

void cMenuStack::Activate() {
    if (Top()) Press(Top()->focus_);
}

std::vector<MenuRequest> cMenuStack::TakeRequests() {
    std::vector<MenuRequest> requests;
    requests.swap(requests_);
    return requests;
}

cMenuStack::Loader LoadFrom(const std::string& directory) {
    return [directory](const std::string& name, cMenu& menu) {
        const auto document = LoadBinaryXml(directory + "/" + name + ".xml");
        return document && menu.Load(*document);
    };
}

}  // namespace wargstone

// The settings screen as data: tabs of items that read and change a Settings. The UI draws them; this is what is tested.
#pragma once

#include "core/Settings.h"

#include <functional>
#include <string>
#include <vector>

namespace dusa {

enum class ItemKind { Choice, Toggle, Slider, Binding, Action };

struct MenuItem {
    std::string label;
    ItemKind kind = ItemKind::Choice;
    Act act = Act::kCount;                                   // Binding items: the action they bind
    std::function<std::string(const Settings&)> text;        // the current value as shown
    std::function<void(Settings&, int)> adjust;              // dir -1 / +1 (left/right); Toggle: either flips; Action: runs it
};

struct MenuTab {
    std::string name;
    std::vector<MenuItem> items;
};

std::vector<MenuTab> settingsTabs();   // Display, Audio, Controls

// Binds `act` to `pad`, taking `pad` off any other action that had it (Pad::None just clears).
void rebind(Settings&, Act act, Pad pad);

} // namespace dusa

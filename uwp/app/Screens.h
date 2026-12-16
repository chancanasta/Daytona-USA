// The screens drawn with ImGui. Each draws one frame's worth and reports what the player chose.
#pragma once

#include "core/InputMapper.h"
#include "core/PadCapture.h"
#include "core/Settings.h"
#include "core/SettingsMenu.h"

#include <string>
#include <vector>

namespace dusa {

enum class Screen { Setup, Importing, RomError, Title, Settings, Playing, Paused };

enum class TitleChoice { None, Play, Settings, Exit };
enum class PauseChoice { None, Resume, Settings, Reset, TestMenu, Quit };
enum class RomErrorChoice { None, Retry, Exit };

struct SettingsState {
    int tab = 0;
    bool focusFirst = true;
    bool capturing = false;
    Act captureAct = Act::kCount;
    BindingCapture capture;
    std::vector<MenuTab> tabs = settingsTabs();
};

namespace screens {

TitleChoice title(bool first);
PauseChoice paused(bool first);
RomErrorChoice romError(const std::vector<std::string>& lines, bool first);   // Try again or Exit
void busy(const std::string& message, float progress);              // progress < 0: none shown
// Draws the settings. `changed` is set when a value changed this frame. Returns true when the player backs out.
bool settings(Settings&, SettingsState&, const PadState* activePad, double nowSeconds, bool& changed);

} // namespace screens
} // namespace dusa

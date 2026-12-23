#include "lab.hpp"

#include <Geode/Geode.hpp>
#include <Geode/loader/SettingV3.hpp>

using namespace geode::prelude;

$on_mod(Loaded) {
    // The key arms and disarms the lab of the level being played. Outside
    // practice mode and on a platformer Lab::toggle does nothing, so the key
    // does nothing.
    listenForKeybindSettingPresses("arm-key", [](Keybind const&, bool down, bool repeat, double) {
        if (!down || repeat) return;
        if (auto* lab = engram::lab::gd::Lab::active()) lab->toggle();
    });
}

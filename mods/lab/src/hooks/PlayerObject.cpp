// The hooks that record and replay an input inside a step.
//
// Click Between Frames applies an input inside the game's update of the
// first player: it updates the players by the part of the step before the
// input, applies the input, and updates them by the rest. The hooks here
// watch that while the lab records, and do the same for a replay's inputs
// while the lab plays back. A replay passes none of its inputs through the
// game's queue, so Click Between Frames splits no step of a replay, and the
// lab splits no step that Click Between Frames is splitting.
//
// The split in `LabStepPlayer::update`, `LabStepPlayer::updateRotation`,
// `LabStepPlayer::updateShipRotation`, `slerp2D`, `updatesInParts` and
// `resetCollisionLog` are derived from Click Between Frames 1.5.2
// (https://github.com/theyareonit/Click-Between-Frames, src/main.cpp):
//
// MIT License
//
// Copyright (c) 2025 theyareonit
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.

#include "../lab.hpp"

#include <Geode/Geode.hpp>
#include <Geode/modify/PlayerObject.hpp>

#include <span>
#include <vector>

using namespace geode::prelude;
using engram::lab::Planned;
using engram::lab::gd::Lab;
using engram::lab::gd::StepSplit;

namespace {

constexpr const char* kClickBetweenFrames = "syzzi.click_between_frames";

#ifdef GEODE_IS_WINDOWS
// The game's function that turns a ship towards its course, in Geometry Dash
// 2.2091 for Windows. The address is the one Click Between Frames 1.5.2
// hooks for the same purpose, which it does on Windows only, and so does
// the lab.
constexpr std::uintptr_t kSlerp2D = 0x84c80;
#endif

// The hooks of this file. Geode does not turn them on with the mod: they are
// turned on when Click Between Frames is loaded, and stay off without it.
std::vector<Hook*>& stepHooks() {
    static std::vector<Hook*> hooks;
    return hooks;
}

bool s_stepHooksOn = false;

void holdBack(Hook* hook) {
    hook->setAutoEnable(false);
    stepHooks().push_back(hook);
}

void holdBack(auto& self) {
    for (Hook* hook : self.getAllHooks()) holdBack(hook);
}

// Whether Click Between Frames updates `player` in parts around a step's
// inputs. It does not for a player that buffers them: that one gets the
// inputs first and one whole update after.
bool updatesInParts(PlayerObject* player, PlayerObject* other, bool dual, bool press, bool release) {
    return player->m_isOnGround
        || player->m_isDashing
        || (player->m_isDart || player->m_isBird || player->m_isShip || player->m_isSwing)
        || (player->m_isRobot && release)
        || (player->m_touchingRings->count() && press)
        || (dual && other->m_touchingRings->count() && press);
}

void resetCollisionLog(PlayerObject* player) {
    player->m_collisionLogTop->removeAllObjects();
    player->m_collisionLogBottom->removeAllObjects();
    player->m_collisionLogLeft->removeAllObjects();
    player->m_collisionLogRight->removeAllObjects();
    player->m_lastCollisionLeft = -1;
    player->m_lastCollisionRight = -1;
    player->m_lastCollisionBottom = -1;
    player->m_lastCollisionTop = -1;
}

// What Click Between Frames does to a player after a part of a step that an
// input follows.
void afterPart(
    GJBaseGameLayer* layer, PlayerObject* player, float part, float whole, bool firstPart, bool startedOnGround
) {
    if (firstPart && ((player->m_yVelocity < 0) ^ player->m_isUpsideDown)) player->m_isOnGround = startedOnGround;
    if (!player->m_isOnSlope || player->m_isDart) {
        layer->checkCollisions(player, 0.0f, true);
    } else {
        layer->checkCollisions(player, whole, true);
    }
    player->updateRotation(part);
    resetCollisionLog(player);
}

#ifdef GEODE_IS_WINDOWS
float slerp2D(float from, float to, float t) {
    auto original = reinterpret_cast<float (*)(float, float, float)>(geode::base::get() + kSlerp2D);
    if (Lab* lab = Lab::active()) {
        // Inside the ship's rotation of a step the lab split, the rotation
        // takes the step's own time.
        float& rotation = lab->split().shipRotation;
        if (rotation != 0.0f) {
            rotation *= t * 1024;
            return original(from, to, rotation);
        }
    }
    return original(from, to, t);
}
#endif

void enableStepHooks() {
    bool on = true;
    for (Hook* hook : stepHooks()) {
        if (const auto enabled = hook->enable(); enabled.isErr()) {
            log::error("The hook {} could not be turned on: {}", hook->getDisplayName(), enabled.unwrapErr());
            on = false;
        }
    }
    s_stepHooksOn = on;
}

} // namespace

namespace engram::lab::gd {

bool stepHooksOn() {
    return s_stepHooksOn;
}

} // namespace engram::lab::gd

// Around the game's own update of the first player, before Click Between
// Frames takes it apart. It calls the original with the arguments it
// received.
class $modify(LabStepBracket, PlayerObject) {
    static void onModify(auto& self) {
        holdBack(self);
        // No Click Between Frames is no error: the hook then stays off.
        (void) self.setHookPriorityBefore("PlayerObject::update", kClickBetweenFrames);
    }

    void update(float dt) {
        Lab* lab = Lab::active();
        // An update that the game starts from inside a split is no step's
        // own update of the first player.
        if (!lab || lab->playerOf(this) != 1 || lab->split().midStep) {
            PlayerObject::update(dt);
            return;
        }
        lab->updateBegan(dt);
        PlayerObject::update(dt);
        // The level can be left from inside the original, which takes the
        // lab with it.
        if (Lab::active() == lab) lab->updateEnded();
    }
};

// Behind Click Between Frames, where each part it updates a player by
// arrives. Outside playback these hooks call the original with the arguments
// they received. During playback, in practice mode, a step that has inputs
// of the replay inside it is updated in the recording's parts instead of
// whole, with each input applied between two parts.
class $modify(LabStepPlayer, PlayerObject) {
    static void onModify(auto& self) {
        holdBack(self);
        (void) self.setHookPriorityAfter("PlayerObject::update", kClickBetweenFrames);
    }

    void update(float dt) {
        Lab* lab = Lab::active();
        const int player = lab ? lab->playerOf(this) : 0;
        if (player == 0 || lab->split().midStep) {
            PlayerObject::update(dt);
            return;
        }
        // The split of a step updates both players, so the game's own update
        // of the second in that step is left out.
        if (player == 2 && lab->split().active) return;

        const std::span<const Planned> inputs = lab->updating(player, dt);
        if (inputs.empty()) {
            PlayerObject::update(dt);
            return;
        }

        PlayLayer* layer = lab->layer();
        // The level always has a second player, in dual mode or not.
        PlayerObject* second = layer->m_player2;
        StepSplit& split = lab->split();

        bool press = false;
        bool release = false;
        for (const Planned& input : inputs) (input.kind.push ? press : release) = true;

        const bool dual = layer->m_gameState.m_isDualMode;
        const bool firstOnGround = m_isOnGround;
        const bool secondOnGround = second->m_isOnGround;
        // Read before anything moves, and kept here as well: a respawn from
        // inside the update clears what the lab keeps of the step.
        const bool first = updatesInParts(this, second, dual, press, release);
        const bool both = dual && updatesInParts(second, this, dual, press, release);
        lab->splitting(first, both);
        split.firstFrom = this->getPosition();
        split.secondFrom = second->getPosition();
        split.first = first;
        split.second = both;
        split.active = true;
        split.midStep = true;

        // One part before each input and one after the last. Calls to the
        // update from here go on to the original: the game's own update of
        // the first player is this one, in progress.
        const std::size_t count = inputs.size();
        for (std::size_t i = 0; i <= count; ++i) {
            const bool last = i == count;
            if (i > 0) lab->applyInStep(inputs[i - 1]);
            const float part = engram::lab::partOf(dt, last ? inputs[count - 1].after : inputs[i].before);
            split.lastPart = part;

            if (first) {
                PlayerObject::update(part);
                if (!last) afterPart(layer, this, part, dt, i == 0, firstOnGround);
            } else if (last) {
                PlayerObject::update(dt);
            }

            if (both) {
                second->update(part);
                if (!last) afterPart(layer, second, part, dt, i == 0, secondOnGround);
            } else if (last) {
                second->update(dt);
            }
        }
        split.midStep = false;
    }

    void updateRotation(float t) {
        Lab* lab = Lab::active();
        const int player = lab ? lab->playerOf(this) : 0;
        if (player != 0) {
            const StepSplit& split = lab->split();
            if (!split.midStep && (player == 1 ? split.first : split.second)) {
                // The rotation of the step's last part, which the split left
                // to the game's call at the end of the step.
                PlayerObject::updateRotation(split.lastPart);
                m_lastPosition = player == 1 ? split.firstFrom : split.secondFrom;
                return;
            }
        }
        PlayerObject::updateRotation(t);
    }

#ifdef GEODE_IS_WINDOWS
    void updateShipRotation(float t) {
        Lab* lab = Lab::active();
        if (lab && lab->playerOf(this) != 0 && lab->split().active) {
            StepSplit& split = lab->split();
            split.shipRotation = t;
            PlayerObject::updateShipRotation(1.0f / 1024);
            split.shipRotation = 0.0f;
            return;
        }
        PlayerObject::updateShipRotation(t);
    }
#endif
};

$on_mod(Loaded) {
    Mod* cbf = Loader::get()->getInstalledMod(kClickBetweenFrames);
    if (!cbf) return;

#ifdef GEODE_IS_WINDOWS
    auto hook = Hook::create(
        reinterpret_cast<void*>(geode::base::get() + kSlerp2D), &slerp2D, "Slerp2D",
        tulip::hook::TulipConvention::Default
    );
    hook->setAutoEnable(false);
    if (const auto claimed = Mod::get()->claimHook(hook); claimed.isOk()) {
        stepHooks().push_back(claimed.unwrap());
    } else {
        log::error("The hook Slerp2D could not be made: {}", claimed.unwrapErr());
        return;
    }
#endif

    if (cbf->isLoaded()) {
        enableStepHooks();
        return;
    }
    ModStateEvent(ModEventType::Loaded, cbf).listen([] { enableStepHooks(); }).leak();
}

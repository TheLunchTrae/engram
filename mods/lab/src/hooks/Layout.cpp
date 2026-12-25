#include "../lab.hpp"

#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/RandTriggerGameObject.hpp>
#include <Geode/modify/SpawnTriggerGameObject.hpp>

#include <bit>
#include <cstdint>
#include <vector>

using namespace geode::prelude;
using engram::lab::gd::Lab;

// Hooks that tell the lab what the level does by itself, so that it notices a
// replay in which the level is laid out another way than in the recorded run.
// They only read the game: each calls the original with the arguments it
// received.

namespace {

// Stands for a group and what happens to it.
std::uint64_t groupEvent(int group, unsigned event) {
    return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(group)) << 8) | event;
}

// The lab of the level being played while it watches, or null.
Lab* watching(GJBaseGameLayer* layer) {
    Lab* lab = Lab::of(layer);
    return lab && lab->watching() ? lab : nullptr;
}

// Whether any value of the trigger is drawn from a range. Which of them a
// function draws is not visible in the bindings, so each counts.
bool varies(const AdvancedFollowTriggerObject* trigger) {
    if (!trigger) return false;
    for (const float variance : {
             trigger->m_delayVariance, trigger->m_startSpeedVariance, trigger->m_startDirectionVariance,
             trigger->m_maxSpeedVariance, trigger->m_maxRangeVariance, trigger->m_accelerationVariance,
             trigger->m_steerForceVariance, trigger->m_steerForceLowVariance, trigger->m_steerFroceHighVariance,
             trigger->m_speedRangeLowVariance, trigger->m_speedRangeHighVariance, trigger->m_breakForceVariance,
             trigger->m_breakAngleVariance, trigger->m_breakSteerForceVariance,
             trigger->m_breakSteerSpeedLimitVariance, trigger->m_nearAccelerationVariance,
             trigger->m_nearDistanceVariance, trigger->m_nearFrictionVariance,
             trigger->m_frictionVariance, trigger->m_easingVariance,
         }) {
        if (variance != 0) return true;
    }
    return false;
}

} // namespace

class $modify(LabRandTrigger, RandTriggerGameObject) {
    void triggerObject(GJBaseGameLayer* layer, int uniqueID, std::vector<int> const* remapKeys) {
        // Before the original: it draws, and then sets off the group it
        // picked, which can hold another random trigger.
        if (Lab* lab = watching(layer)) lab->picked(m_uniqueID, GameToolbox::getfast_srand());
        RandTriggerGameObject::triggerObject(layer, uniqueID, remapKeys);
    }
};

class $modify(LabSpawnTrigger, SpawnTriggerGameObject) {
    void triggerObject(GJBaseGameLayer* layer, int uniqueID, std::vector<int> const* remapKeys) {
        // A spawn trigger with a range for its delay picks the delay.
        if (m_delayRange != 0) {
            if (Lab* lab = watching(layer)) lab->picked(m_uniqueID, GameToolbox::getfast_srand());
        }
        SpawnTriggerGameObject::triggerObject(layer, uniqueID, remapKeys);
    }
};

class $modify(LabLayoutLayer, GJBaseGameLayer) {
    void spawnGroup(
        int group, bool ordered, double delay, std::vector<int> const& remapKeys, int triggerID, int controlID
    ) {
        if (Lab* lab = watching(this)) {
            lab->acted(groupEvent(group, ordered ? 1 : 0));
            // A spawn trigger can have a random delay.
            lab->acted(std::bit_cast<std::uint64_t>(delay));
        }
        GJBaseGameLayer::spawnGroup(group, ordered, delay, remapKeys, triggerID, controlID);
    }

    void toggleGroupTriggered(
        int group, bool activate, std::vector<int> const& remapKeys, int triggerID, int controlID
    ) {
        if (Lab* lab = watching(this)) lab->acted(groupEvent(group, activate ? 3 : 2));
        GJBaseGameLayer::toggleGroupTriggered(group, activate, remapKeys, triggerID, controlID);
    }

    // An advanced follow trigger draws the speed and direction it gives an
    // object, in these two functions. It draws without a variance too, and
    // then the draw decides nothing. A state that has moved on is a draw.
    void processAdvancedFollowAction(AdvancedFollowInstance& instance, bool started, float dt) {
        Lab* lab = watching(this);
        if (lab && !varies(instance.m_gameObject)) lab = nullptr;
        const std::uint64_t before = lab ? GameToolbox::getfast_srand() : 0;
        GJBaseGameLayer::processAdvancedFollowAction(instance, started, dt);
        if (lab && GameToolbox::getfast_srand() != before) lab->picked(0, before);
    }

    void triggerAdvancedFollowEditCommand(AdvancedFollowEditObject* object) {
        Lab* lab = watching(this);
        if (lab && !varies(object) && object->m_modXVariance == 0 && object->m_modYVariance == 0) lab = nullptr;
        const std::uint64_t before = lab ? GameToolbox::getfast_srand() : 0;
        GJBaseGameLayer::triggerAdvancedFollowEditCommand(object);
        if (lab && GameToolbox::getfast_srand() != before) lab->picked(0, before);
    }
};

#include "cues.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>

using namespace geode::prelude;

namespace engram::gd {

namespace {

// A marker is one unit wide and tall enough to cross the screen wherever the
// camera is.
constexpr float kMarkerWidth = 1.f;
constexpr float kMarkerBottom = -6000.f;
constexpr float kMarkerHeight = 42000.f;
constexpr int kMarkerZ = 10000;         // above the level's objects

constexpr ccColor4B kPressColor = {255, 255, 255, 150};
constexpr ccColor4B kReleaseColor = {255, 170, 70, 150};

constexpr int kTickRate = 48000;
constexpr int kTickSamples = kTickRate * 20 / 1000;

// A 20 ms burst of a 1760 Hz sine that dies away, as 16-bit mono samples.
std::array<std::int16_t, kTickSamples> tickSamples() {
    std::array<std::int16_t, kTickSamples> samples{};
    for (int i = 0; i < kTickSamples; ++i) {
        const double t = static_cast<double>(i) / kTickRate;
        const double value = std::sin(2.0 * std::numbers::pi * 1760.0 * t) * std::exp(-t * 300.0);
        samples[static_cast<std::size_t>(i)] = static_cast<std::int16_t>(value * 0.8 * INT16_MAX);
    }
    return samples;
}

} // namespace

void TickSound::play(double delaySeconds, float volume) {
    auto* engine = FMODAudioEngine::get();
    FMOD::System* system = engine ? engine->m_system : nullptr;
    if (!system) return;
    if (system != m_system) {
        // The sound and the pending channels are the earlier mixer's.
        m_system = system;
        m_sound = nullptr;
        m_pending.fill(nullptr);
    }
    if (!m_sound) {
        const auto samples = tickSamples();
        FMOD_CREATESOUNDEXINFO info{};
        info.cbsize = sizeof(info);
        info.length = static_cast<unsigned int>(sizeof(samples));
        info.numchannels = 1;
        info.defaultfrequency = kTickRate;
        info.format = FMOD_SOUND_FORMAT_PCM16;
        // The mixer copies the samples, so they need not outlive this call.
        const FMOD_RESULT made = system->createSound(
            reinterpret_cast<const char*>(samples.data()),
            FMOD_OPENMEMORY | FMOD_OPENRAW | FMOD_CREATESAMPLE | FMOD_2D | FMOD_LOOP_OFF, &info, &m_sound
        );
        if (made != FMOD_OK) {
            m_sound = nullptr;
            return;
        }
    }

    // Started paused, given its start on the mixer's own sample clock, then
    // let go: the tick begins on that sample whatever the frame rate is.
    FMOD::Channel* channel = nullptr;
    if (system->playSound(m_sound, nullptr, true, &channel) != FMOD_OK || !channel) return;
    unsigned long long clock = 0;
    int rate = 0;
    if (delaySeconds > 0 && channel->getDSPClock(nullptr, &clock) == FMOD_OK
        && system->getSoftwareFormat(&rate, nullptr, nullptr) == FMOD_OK && rate > 0) {
        channel->setDelay(clock + static_cast<unsigned long long>(delaySeconds * rate), 0, false);
    }
    channel->setVolume(std::clamp(volume, 0.f, 1.f));
    channel->setPaused(false);
    m_pending[m_nextPending] = channel;
    m_nextPending = (m_nextPending + 1) % m_pending.size();
}

void TickSound::stop() {
    auto* engine = FMODAudioEngine::get();
    const bool sameMixer = engine && engine->m_system == m_system;
    for (FMOD::Channel*& channel : m_pending) {
        // A channel is a handle: stopping one whose tick has ended, or that
        // the mixer gave to another sound since, is refused and does nothing.
        if (channel && sameMixer) channel->stop();
        channel = nullptr;
    }
}

void TickSound::release() {
    this->stop();
    auto* engine = FMODAudioEngine::get();
    // Released only on the mixer that made it.
    if (m_sound && engine && engine->m_system == m_system) m_sound->release();
    m_sound = nullptr;
    m_system = nullptr;
}

void CueHelper::begin(GJBaseGameLayer* layer, std::vector<Cue> cues, const CueSettings& settings) {
    m_tick.stop();
    m_cues = std::move(cues);
    m_settings = settings;
    m_nextTick = 0;

    CCNode* parent = layer ? layer->m_objectLayer : nullptr;
    const std::size_t wanted = settings.marker && parent ? m_cues.size() : 0;
    for (std::size_t i = 0; i < wanted; ++i) {
        const Cue& cue = m_cues[i];
        const ccColor4B color = cue.kind.push ? kPressColor : kReleaseColor;
        if (i == m_markers.size()) {
            auto* marker = CCLayerColor::create(color, kMarkerWidth, kMarkerHeight);
            if (!marker) break;
            marker->setID("cue-marker"_spr);
            parent->addChild(marker, kMarkerZ);
            m_markers.emplace_back(marker);
        }
        CCLayerColor* marker = m_markers[i];
        marker->setColor({color.r, color.g, color.b});
        marker->setOpacity(color.a);
        marker->setPosition({static_cast<float>(cue.x) - kMarkerWidth / 2.f, kMarkerBottom});
        marker->setVisible(true);
    }
    for (std::size_t i = wanted; i < m_markers.size(); ++i) m_markers[i]->setVisible(false);
}

void CueHelper::update(double x, double speed) {
    if (!m_settings.tick) return;
    while (m_nextTick < m_cues.size()) {
        const double distance = m_cues[m_nextTick].x - x;
        if (distance < 0) {
            // Behind the player: the attempt spawned past it, or the speed
            // was not known in time.
            ++m_nextTick;
            continue;
        }
        const auto delay = tickDelay(distance, speed, m_settings.tickOffsetSeconds);
        if (!delay) return;
        m_tick.play(*delay, m_settings.tickVolume);
        ++m_nextTick;
    }
}

void CueHelper::silence() {
    m_tick.stop();
    m_nextTick = m_cues.size();
}

void CueHelper::clear() {
    m_tick.stop();
    m_cues.clear();
    m_nextTick = 0;
    for (auto& marker : m_markers) marker->setVisible(false);
}

} // namespace engram::gd

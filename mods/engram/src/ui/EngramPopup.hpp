#pragma once

#include "../level.hpp"

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>

#include <engram/clicks.hpp>
#include <engram/cues.hpp>
#include <engram/export.hpp>
#include <engram/log.hpp>
#include <engram/seeds.hpp>
#include <engram/types.hpp>

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace engram::gd {

class Tracker;
struct Guidance;

// The Engram panel, opened from the level page and the pause menu. With
// tracking off it holds the tracking switch and nothing else.
class EngramPopup : public geode::Popup {
public:
    // `onTrackingChanged` runs each time the tracking switch is used, so
    // that whatever opened the panel can show the new choice.
    static EngramPopup* create(GJGameLevel* level, std::function<void()> onTrackingChanged);

protected:
    bool init(GJGameLevel* level, std::function<void()> onTrackingChanged);

private:
    // What fills the body of a tracked level's panel.
    enum class Page { Sections, Clicks, Seeds };

    // A level's records as its files hold them.
    struct StoredRecords {
        LevelLog log;
        ClickLog clicks;
        LabNotes lab;
        SeedBook seeds;
    };

    // The records of the tracked level: the tracker's while the level is
    // being played, and otherwise the files', read once and kept until
    // something the panel does changes them. Nothing when the attempt log
    // cannot be read, which while playing means the tracker could not open
    // it and is logging nothing.
    std::optional<LevelRecords> currentRecords();

    // Throws away everything below the title and builds it again from the
    // level's current state.
    void rebuild();
    // The same, on the next frame: a button must not delete itself while its
    // own callback is still running.
    void rebuildLater();
    // One centered message in place of the panel's body.
    void buildNote(const std::string& text);
    // The body for a tracked level. `tracker` is the level's tracker while
    // the level is being played.
    void buildOn(const LevelRecords& records, Tracker* tracker);
    // The list in the middle of the body: the sections, or the clicks that
    // deaths are put down to.
    void buildSectionList(const Guidance& guidance);
    void buildClickList(const Guidance& guidance);
    // The seed option and the saved cases, in place of the recommendation,
    // the list and the actions. `tracker` is the level's tracker while the
    // level is being played: only then is there an attempt whose seed can be
    // kept or saved.
    void buildSeeds(const SeedBook& seeds, Tracker* tracker, double tolerancePct);
    // The seed book of the tracked level: the tracker's while the level is
    // being played, and otherwise the file's, as currentRecords read it.
    // Null when there is none. Asked for again at every use: leaving the
    // level or importing history ends the book it gave before.
    SeedBook* seedBook();
    // Saves the book after a change the player made on the seeds page and
    // builds the panel again.
    void seedsChanged(const SeedBook& seeds);
    // Where the attempt in progress started and its seed. Tells the player
    // and gives nothing when the level is not being played, or when the
    // attempt started outside practice mode, where the seed is not read.
    std::optional<CaseKey> attemptCase();

    void onSeedOption(SeedOption option);
    void onSaveCase();
    void onUseCase(const std::string& name);
    void onDeleteCase(const std::string& name);

    void onToggleTracking(bool on);
    void onCycleSchedule(int step);
    void onImport();
    void onExport(bool sessionOnly);

    void place(cocos2d::CCNode* node, cocos2d::CCPoint at);
    void placeItem(cocos2d::CCNode* item, cocos2d::CCPoint at);

    geode::Ref<GJGameLevel> m_level;
    std::function<void()> m_onTrackingChanged;
    LevelRef m_ref;
    Page m_page = Page::Sections;
    // The first case the seeds page lists, and the name being typed there.
    std::size_t m_firstCase = 0;
    std::string m_caseName;
    std::optional<StoredRecords> m_stored;
    std::vector<geode::Ref<cocos2d::CCNode>> m_built;
};

} // namespace engram::gd

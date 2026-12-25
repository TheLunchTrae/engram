#pragma once

#include "engram/clicks.hpp"
#include "engram/config.hpp"
#include "engram/patterns.hpp"
#include "engram/types.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace engram {

// How far a click of a run can be outside a click's surviving range and
// still be that click: nearer than two clicks of one kind can be at any
// speed the game has. A run that passed is not in the range until it is
// counted, and one that was paused or restarted inside the section never is.
inline constexpr double kClickReach = 10.0;

// A timing the lab found for one click by replaying the level with the click
// moved. Like every click position it is an x.
struct LabTiming {
    ClickKind kind;
    // Where the click was in the run the lab replayed, in x and among the
    // clicks of its section. They say which click of the level the timing is
    // for. There is no place where the run began inside the section.
    double baselineX = 0;
    std::optional<ClickPlace> place;
    // Where the lab recommends the click, and the window it found: the run
    // still passed with the click anywhere from lowX to highX. Nothing marks
    // an open end: the click may pass further out, where the lab did not
    // look.
    double x = 0;
    double lowX = 0;
    double highX = 0;
    bool lowOpen = false;
    bool highOpen = false;
    // How far apart in time the lab's shifts at the window's ends were, in
    // steps: the window is known to no finer than this. 1 for a click the
    // lab moves by whole steps.
    double grain = 1;
    // How many clicks the lab moved together to find it: 1 for a click on
    // its own.
    int clicks = 1;
    std::int64_t timeMs = 0;    // when the lab found it, Unix milliseconds
    // The one case of the level that the timing is of: the run the lab
    // replayed was on a fixed seed, or the level picked something at random
    // in it. Nothing for a timing that holds however the level is dealt.
    std::optional<CaseKey> ofCase;
};

// What the player times a click by, as the player says. No mod here can see
// or hear a level, so this is never worked out: it is the player's own note.
enum class CueSense {
    Unset,      // the player has not said
    Visual,     // something seen
    Audio,      // something heard
    None,       // nothing: the click is timed by feel
};

// The names cue senses carry in the lab file and in exports.
std::string_view nameOf(CueSense sense);
std::optional<CueSense> cueSenseFromString(std::string_view text);

// The player's note on one click of the level.
struct CueTag {
    ClickKind kind;
    // Where the click's section started when it was tagged: the percent of
    // the section's anchor. It says which section the tag belongs to, the
    // way a start says which anchor it is from: sectionTags has the rule. A
    // section that starts at another anchor counts the places of its clicks
    // from another click, and the tag is for none of them.
    double anchorPct = 0;
    // The click's place among its player's clicks of the pattern, from 0,
    // and its surviving range when it was tagged. Within the section they
    // say which click the tag is for: the click of the tag's kind at that
    // place of a pattern, where its surviving range meets this one. A range
    // alone does not say it: where the player's clicks are not tied to
    // places, as in a ship part, the ranges of neighboring clicks come to
    // overlap as passes come in.
    int place = 0;
    double lowX = 0;
    double highX = 0;
    // The surviving range that the player's first click of it had then. It
    // says where the places are counted from. Starts on both sides of a
    // click can be one anchor's, and the runs from the later one are then a
    // pattern of the section that begins with a later click. A pattern
    // whose first click is apart from this range has other clicks at its
    // places, and the tag is for none of them.
    double firstLowX = 0;
    double firstHighX = 0;
    CueSense sense = CueSense::Unset;
};

// What Engram keeps for the lab about a level's clicks: the timings the lab
// found and the cue tags the player set, in one small JSON file that is
// rewritten whole on every change.
class LabNotes {
public:
    // A missing file is an empty store. The lab does not find the player's
    // tags again, so a file of another form is moved aside and one that
    // cannot be read is never saved over, as PrefsStore does. An entry that
    // is not a usable timing or tag is left out.
    static LabNotes load(const std::filesystem::path& path);

    // Whether load() moved the file aside.
    bool movedAside() const { return m_movedAside; }
    // False for a store whose file could not be read or moved aside: what is
    // added to it lasts until the level is left.
    bool savable() const { return !m_path.empty(); }

    const std::vector<LabTiming>& timings() const { return m_timings; }
    const std::vector<CueTag>& cueTags() const { return m_cueTags; }
    // Takes the place of an earlier timing for the same click: one of the
    // same kind and the same case whose baseline is within `kClickReach`, at
    // the same place of the same section, or with neither place known.
    // `tolerancePct` is how far a start can be from its anchor.
    // False for a timing that a reload would not keep: a value that is not a
    // number, a window the wrong way around, a grain outside a step, a
    // button, player, place or number of clicks that cannot be, a case that
    // starts outside the level.
    bool add(const LabTiming& timing, double tolerancePct);
    // Tags click number `click` of a pattern's `clicks`, in the section
    // that starts at `anchorPct`, in place of every tag of the section that
    // is for it: afterward the click has exactly this tag, and the
    // pattern's other clicks have the tags they had. A tag is for the click
    // at its place of every pattern it fits, so the tags taken away are
    // gone for those clicks too. `tolerancePct` is how far a start can be
    // from its anchor. Unset only takes the click's tags away.
    // False for no such click, for a tolerance that is not a distance, and
    // for a click whose tag a reload would not keep: a start outside the
    // level, a range of the click or of the pattern's first click that is
    // not finite or the wrong way around, an input the game does not have,
    // or a place past 100,000.
    bool tag(
        double anchorPct, double tolerancePct, std::span<const ClickStat> clicks, std::size_t click, CueSense sense
    );
    bool save() const;

private:
    bool read(const std::string& content);

    std::filesystem::path m_path;
    std::vector<LabTiming> m_timings;
    std::vector<CueTag> m_cueTags;
    bool m_movedAside = false;
};

// The timings that click statistics of `ofCase` can be read with: those of
// that case, the same seed from a start within `tolerancePct`, or without a
// case those that are of no case. A click's room on one case says nothing
// about it on another.
std::vector<LabTiming> timingsOf(
    std::span<const LabTiming> timings, const std::optional<CaseKey>& ofCase, double tolerancePct
);

// The timings as the section that starts at `anchorPct` reads them: a place
// in another section says nothing here, so those timings have none. The
// sections differ by `tolerancePct`, as for tags.
std::vector<LabTiming> sectionTimings(std::span<const LabTiming> timings, double anchorPct, double tolerancePct);

// The lab's timing for click number `click` of a pattern's `clicks`: the
// newest one that is for it. `timings` are those of the pattern's section.
// Its baseline is within `kClickReach` of the click's surviving range, and
// it was found at the click's place, in a run whose first click was where
// the pattern's is. A timing without a place is for the click whose center
// is nearest its baseline, when its window meets the click's surviving
// range. Null when the lab found none.
const LabTiming* timingFor(
    std::span<const ClickStat> clicks, std::size_t click, std::span<const LabTiming> timings
);

// The tags of the section that starts at `anchorPct`, in the order they were
// set: those whose own anchor is within `tolerancePct` of it. A start
// belongs to an anchor by the same distance, so a tag stays with its section
// while the anchor moves among the starts it takes in, and is no section's
// while no anchor stands that near.
std::vector<CueTag> sectionTags(std::span<const CueTag> tags, double anchorPct, double tolerancePct);

// What the player tagged the cue of click number `click` of a pattern's
// `clicks` as. `tags` are the tags of the pattern's section. The tag that is
// for the click is the one of its kind at its place whose range meets the
// click's surviving range, in a pattern whose first click is where the
// tag's pattern began, and of several the one set last. Two patterns of a
// section have a click in common where it is at the same place in both and
// its ranges meet, so they have its tag in common. A range only widens as
// passes come in, so a tag stays its click's for as long as its pattern
// starts with the same click. Unset when the player has not tagged the
// click, and for no such click.
CueSense cueSenseOf(std::span<const ClickStat> clicks, std::size_t click, std::span<const CueTag> tags);

// Where the cue helper marks a click: `click` is the click's place in the
// most used pattern of `section`.
struct Cue {
    int section = 0;
    int click = 0;
    ClickKind kind;
    double x = 0;
    bool fromLab = false;
};

// One cue for every killer click of each ready section's most used pattern:
// at the lab's timing for the click of the statistics' case, and otherwise at
// the center of the player's own surviving timings.
std::vector<Cue> planCues(const ClickAnalysis& clicks, const std::vector<LabTiming>& timings);

// The cues of attempt number `attempt` of a visit, counted from 0, in level
// order. A section's cues show on a share of the attempts: all of them while
// its recent pass rate is at most `cueFadeFrom`, none from `cueFadeTo`, and
// a share that falls in a straight line between. The attempts with cues are
// spread evenly.
std::vector<Cue> cuesForAttempt(
    const std::vector<Cue>& cues, const Analysis& analysis, const Config& config, int attempt
);

// The delay to hand a cue's tick to the mixer with, in seconds, for a player
// `distance` units before the cue and advancing `speed` units a second.
// `offsetSeconds` moves the tick: negative is earlier. Nothing while the
// player is more than 0.04 seconds from the cue, or from the tick's own
// moment when the offset moves it earlier, and nothing when the speed is not
// known.
std::optional<double> tickDelay(double distance, double speed, double offsetSeconds);

} // namespace engram

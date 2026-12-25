#pragma once

#include "engram/types.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace engram {

// What Engram does with the seed when an attempt starts in practice mode.
enum class SeedOption {
    Game,   // nothing: the seed is the game's own
    Fresh,  // a new random seed at every attempt
    Kept,   // the kept seed at every attempt
    Case,   // the selected case's seed, at the case's starting point
};

// The names the seeds file carries.
std::string_view nameOf(SeedOption option);
std::optional<SeedOption> seedOptionFromString(std::string_view text);

// A seed the player saved under a name, with where the attempt it was taken
// from started. A case is bound to that place and not to an anchor: anchors
// are found again at every analysis, and a place does not move.
struct SavedCase {
    std::string name;
    double startPct = 0;
    std::uint64_t seed = 0;

    CaseKey key() const { return {startPct, seed}; }
};

// The longest name, and the most cases one level keeps.
inline constexpr std::size_t kMaxCaseName = 24;
inline constexpr std::size_t kMaxCases = 64;
// What a name is made of: what the game's fonts draw, without the brackets
// its alerts read as markup.
inline constexpr std::string_view kCaseNameCharacters =
    "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -_.,'()#+!?&:";

// Why a case was not saved.
enum class CaseError { None, NameEmpty, NameTooLong, NameCharacter, NameTaken, TooMany, BadStart };

// What Engram does to the seed of the attempt that is starting.
struct SeedPlan {
    SeedSource source = SeedSource::Game;
    // The seed to give the game. Empty leaves the game's own in place.
    std::optional<std::uint64_t> seed;
    // The saved case, when the source is Case.
    std::string caseName;
};

// A level's seed option and its saved cases, kept in one small JSON file
// that is rewritten whole on every change.
class SeedBook {
public:
    // A missing file is an empty book. A file that is read and holds a case
    // this version does not take in is moved aside as `<name>.corrupt`, as
    // PrefsStore does, and also gives an empty book: the cases stay on disk
    // for a person to mend. A file that cannot be read to its end, or cannot
    // be moved aside, is left where it is, and the book never saves, so that
    // it cannot replace cases it did not take in. An option the file does
    // not spell out, or one that names no seed or no case of the file, is
    // the game's own.
    static SeedBook load(const std::filesystem::path& path);

    SeedOption option() const { return m_option; }
    // The kept seed, while the option is Kept.
    std::optional<std::uint64_t> keptSeed() const { return m_kept; }
    // The selected case, while the option is Case.
    const SavedCase* selectedCase() const;
    // In the order they were saved.
    const std::vector<SavedCase>& cases() const { return m_cases; }
    // Whether load() moved the file aside.
    bool movedAside() const { return m_movedAside; }
    // False for a book whose file could not be read or moved aside: its
    // changes last until the level is left.
    bool savable() const { return !m_path.empty(); }

    void useGame();
    void useFresh();
    void keep(std::uint64_t seed);
    // False when the level has no case of that name.
    bool useCase(std::string_view name);

    // Saves `seed` as a case for attempts that start at `startPct`. The name
    // is taken without the spaces around it and with runs of spaces as one.
    // Refused: a name that is empty, longer than kMaxCaseName, made of other
    // characters than kCaseNameCharacters, or another case's, whatever the
    // case of its letters; one case more than kMaxCases; and a start that is
    // not a percent.
    CaseError addCase(std::string_view name, double startPct, std::uint64_t seed);
    // Removes the case. When it is the selected one the option goes back to
    // the game's own. False when the level has no case of that name.
    bool removeCase(std::string_view name);

    // What the attempt starting at `startPct` gets. Outside practice mode
    // nothing is set, whoever asks. In practice mode `labSeed`, the seed the
    // lab holds for its replays, goes before the player's option. `fresh` is
    // a new random number. A case's seed is set within
    // `tolerancePct` of the case's starting point, and anywhere else the
    // seed is the game's own. `afterFixed` says that a fixed seed is the last
    // one the game was given: an attempt whose seed is to be the game's own
    // then gets `fresh`, because it would otherwise go on from the fixed one
    // and be counted as a case the game dealt.
    SeedPlan plan(
        Mode mode, double startPct, double tolerancePct, std::optional<std::uint64_t> labSeed, std::uint64_t fresh,
        bool afterFixed
    ) const;

    // Writes to a temporary file and renames it over the old one. False when
    // the book could not be saved.
    bool save() const;

private:
    bool read(const std::string& content);
    const SavedCase* find(std::string_view name) const;

    std::filesystem::path m_path;
    SeedOption m_option = SeedOption::Game;
    std::optional<std::uint64_t> m_kept;
    std::string m_selected;
    std::vector<SavedCase> m_cases;
    bool m_movedAside = false;
};

} // namespace engram

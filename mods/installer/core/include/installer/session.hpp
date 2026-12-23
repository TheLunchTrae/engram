#pragma once

#include "installer/catalog.hpp"
#include "installer/releases.hpp"
#include "installer/version.hpp"

#include <cstddef>
#include <deque>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace installer {

// What the installer remembers about a mod from one run of the game to the
// next.
enum class Presence {
    // Never seen installed.
    Unknown,
    // Installed when the installer last looked.
    Installed,
    // Was installed, and the player took it out. The game does not bring it up
    // by itself again.
    Removed,
};

// The name a presence is saved under, and the presence a saved name stands
// for. Any other text stands for Unknown.
std::string_view presenceName(Presence presence);
Presence parsePresence(std::string_view name);

// What Geode has of a mod.
struct Installed {
    Version version;
    // False when the player disabled the mod in Geode.
    bool enabled = true;
};

// What the installer knows and is doing while the game runs: the releases it
// found, what is installed, and the downloads asked for. It decides and keeps
// state, and does no input or output: the mod layer fetches the list, downloads
// and writes the packages, and reports back.
//
// A mod is named by its place in the list of mods the session was made with.
class Session {
public:
    enum class Check {
        NotRun,
        Running,
        Done,
        // The last check failed. Offers found by an earlier check stay.
        Failed,
    };

    enum class Activity {
        None,
        // Waiting for the download before it.
        Queued,
        Downloading,
        // The last try failed. `error` says why, and the offer can be asked
        // for again.
        Failed,
    };

    // What the main menu does about the startup offers.
    enum class StartupQuestion {
        // The check made for it is still running.
        Waiting,
        // There are startup offers to ask about.
        Due,
        // Nothing to ask: no check was made for it, the check failed or found
        // nothing to bring up, or the player has seen the offers.
        None,
    };

    struct Entry {
        const ManagedMod* mod = nullptr;
        // The version the game has, or the one installed since it started.
        std::optional<Version> installed;
        // The mod is disabled in Geode. Installing a package leaves it so.
        bool disabled = false;
        // A package was installed since the game started. The game loads it
        // the next time it starts.
        bool restartPending = false;
        // The release to install: the newest one that is newer than
        // `installed` and that the player may get. Nothing when there is none.
        std::optional<Release> offer;
        Activity activity = Activity::None;
        std::string error;
    };

    explicit Session(std::span<const ManagedMod> mods);

    // What was remembered of the mod when the game last ran. Set before
    // setInstalled.
    void setPresence(std::size_t mod, Presence remembered);
    // What to remember of the mod.
    Presence presence(std::size_t mod) const;

    // What Geode has of the mod, or nothing when it has no package of it. A
    // mod that was installed and is gone counts as removed by the player, and
    // a download of it that was asked for before is withdrawn. For a package
    // installed since the game started, Geode still reports what it loaded at
    // the start, so only `enabled` is taken.
    void setInstalled(std::size_t mod, std::optional<Installed> installed);
    // Geode has a package of the mod that it cannot read. The mod counts as
    // not installed, so that installing it replaces the package, and not as
    // removed by the player.
    void setUnreadable(std::size_t mod);
    // The version of the mod that the player turned down: the game does not
    // bring it up by itself again.
    void setDeclined(std::size_t mod, std::optional<Version> version);
    // The version of the mod that does not fit this game. It is not brought
    // up either.
    void setUnfit(std::size_t mod, std::optional<Version> version);
    // Whether releases with a version suffix are offered.
    void setAllowPrereleases(bool allow);

    Check check() const { return m_check; }
    // Starts a check. False, and nothing changes, while a check is running or
    // a download is queued or running.
    bool beginCheck();
    // Ends the running check with the releases it found, or with nothing when
    // it failed.
    void finishCheck(std::optional<std::vector<Release>> releases);

    std::span<const Entry> entries() const { return m_entries; }

    // The mods whose offers the game brings up by itself: those that are
    // installed, and those that are installed by default and that the player
    // did not remove, unless the offered version was declined.
    std::vector<std::size_t> startupOffers() const;
    // Declines every startup offer and returns what to remember: each mod and
    // the version declined.
    std::vector<std::pair<std::size_t, Version>> declineStartupOffers();

    // A check was started for the main menu to ask about its startup offers.
    void expectStartupQuestion();
    StartupQuestion startupQuestion() const;
    // The question was asked, or the player opened the list and saw the
    // offers there.
    void dropStartupQuestion();

    // Queues the mod's offer for download. False, and nothing changes, when
    // the mod has no offer, is queued or downloading already, or a check is
    // running.
    bool request(std::size_t mod);
    // The mod to download now: the first one queued, when nothing is
    // downloading. It is downloading from then on, until finishDownload.
    std::optional<std::size_t> startNext();
    // The mod that is downloading.
    std::optional<std::size_t> downloading() const { return m_downloading; }
    // The player uninstalled the downloading mod since it was asked for. Its
    // package is not to be installed: finishDownload takes that as the error.
    bool downloadWithdrawn() const { return m_withdrawn; }
    // Ends the running download: installed when `error` is nothing, failed
    // with that reason otherwise.
    void finishDownload(std::optional<std::string> error);

    // A download is queued or running.
    bool busy() const { return m_downloading.has_value() || !m_queue.empty(); }
    // Some package was installed since the game started.
    bool restartPending() const;

    // Goes up each time anything a view shows has changed.
    unsigned revision() const { return m_revision; }

private:
    // `gone` says that Geode has no package of the mod, as opposed to one it
    // cannot read.
    void report(std::size_t mod, std::optional<Installed> installed, bool gone);
    void refreshOffers();

    std::vector<Entry> m_entries;
    std::vector<std::optional<Version>> m_declined;
    std::vector<std::optional<Version>> m_unfit;
    std::vector<Presence> m_presence;
    // Whether Geode had a package of the mod, readable or not, at its last
    // report.
    std::vector<bool> m_hasPackage;
    std::vector<Release> m_releases;
    std::deque<std::size_t> m_queue;
    std::optional<std::size_t> m_downloading;
    Check m_check = Check::NotRun;
    bool m_allowPrereleases = false;
    bool m_startupQuestion = false;
    bool m_withdrawn = false;
    unsigned m_revision = 0;
};

} // namespace installer

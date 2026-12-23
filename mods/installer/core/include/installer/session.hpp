#pragma once

#include "installer/catalog.hpp"
#include "installer/releases.hpp"
#include "installer/version.hpp"

#include <cstddef>
#include <deque>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace installer {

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

    struct Entry {
        const ManagedMod* mod = nullptr;
        // The version the game has, or the one installed since it started.
        std::optional<Version> installed;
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

    // What the game has installed. Set before the first check.
    void setInstalled(std::size_t mod, std::optional<Version> version);
    // The version of the mod that the player turned down, or that does not fit
    // this game: the game does not bring it up by itself again.
    void setDeclined(std::size_t mod, std::optional<Version> version);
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
    // installed or installed by default, unless the offered version was
    // declined.
    std::vector<std::size_t> startupOffers() const;
    // Declines every startup offer and returns what to remember: each mod and
    // the version declined.
    std::vector<std::pair<std::size_t, Version>> declineStartupOffers();

    // Queues the mod's offer for download. False, and nothing changes, when
    // the mod has no offer, is queued or downloading already, or a check is
    // running.
    bool request(std::size_t mod);
    // The mod to download now: the first one queued, when nothing is
    // downloading. It is downloading from then on, until finishDownload.
    std::optional<std::size_t> startNext();
    // The mod that is downloading.
    std::optional<std::size_t> downloading() const { return m_downloading; }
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
    void refreshOffers();

    std::vector<Entry> m_entries;
    std::vector<std::optional<Version>> m_declined;
    std::vector<Release> m_releases;
    std::deque<std::size_t> m_queue;
    std::optional<std::size_t> m_downloading;
    Check m_check = Check::NotRun;
    bool m_allowPrereleases = false;
    unsigned m_revision = 0;
};

} // namespace installer

#pragma once

#include "installer/catalog.hpp"
#include "installer/packages.hpp"
#include "installer/plan.hpp"
#include "installer/version.hpp"

#include <cstddef>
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

// What the installer knows and is doing while the game runs: the packages it
// found, what is installed, and the set it is installing. It decides and keeps
// state, and does no input or output: the mod layer fetches the lists,
// downloads and writes the packages, and reports back.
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
        // In the running set, waiting for the download before it.
        Queued,
        Downloading,
        // Downloaded and checked, waiting for the rest of its set.
        Ready,
        // The last set this mod was part of failed. `error` says why, and the
        // set can be asked for again.
        Failed,
    };

    // What the main menu does about the startup offers.
    enum class StartupQuestion {
        // No check has ended yet, or one is running.
        Waiting,
        // There are startup offers to ask about.
        Due,
        // Nothing to ask: no check was made for it, that check failed or
        // found nothing to bring up, a later one left no startup offers, or
        // the player has seen the offers.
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
        // The package the list offers for the mod: of those not known not to
        // fit this game, the newest one that is newer than `installed`, or,
        // with betas off and a beta installed, the newest release. Nothing
        // when there is none.
        std::optional<Package> offer;
        // The newest version that would be offered if it fitted this game,
        // when nothing is offered.
        std::optional<Version> unfit;
        // The set that installs the offer. Without changes when there is no
        // offer or it is blocked.
        Plan plan;
        // Why the offer cannot be installed: a requirement between the mods
        // that no available package meets. Empty otherwise.
        std::string blocked;
        Activity activity = Activity::None;
        // The package of the mod in the set that is running or that failed.
        std::optional<Package> target;
        std::string error;
    };

    // One package of the running set to download.
    struct Download {
        std::size_t mod = 0;
        Package package;
    };

    explicit Session(std::span<const ManagedMod> mods);

    // What was remembered of the mod when the game last ran. Set before
    // setInstalled.
    void setPresence(std::size_t mod, Presence remembered);
    // What to remember of the mod.
    Presence presence(std::size_t mod) const;

    // What Geode has of the mod, or nothing when it has no package of it. A
    // mod that was installed and is gone counts as removed by the player, and
    // a set it is part of is withdrawn. For a package installed since the
    // game started, Geode still reports what it loaded at the start, so only
    // `enabled` is taken.
    void setInstalled(std::size_t mod, std::optional<Installed> installed);
    // Geode has a package of the mod that it cannot read. The mod counts as
    // not installed, so that installing it replaces the package, and not as
    // removed by the player.
    void setUnreadable(std::size_t mod);
    // The player turned down or went back from this version of the mod, at
    // an earlier run of the game. The game does not bring it up by itself
    // again, alone or in the set of another mod's offer.
    //
    // Of the releases and of the betas of a mod, the newest declined one is
    // remembered, and only a newer one of its kind is brought up. The two
    // are remembered apart, because which of them is offered changes with
    // the betas setting and with whether the beta list could be read.
    void setDeclined(std::size_t mod, const Version& version);
    // This version of the mod does not fit this game. It is not offered, and
    // no set brings it in: it is installed only when the player asks for that
    // very version. Returns every version of the mod that is known not to
    // fit, which is what to remember.
    std::span<const Version> addUnfit(std::size_t mod, const Version& version);
    // Whether betas are on: the beta set is offered next to the releases.
    // With betas off, a mod that has a beta installed is offered its newest
    // release, which is a step back. Turning betas off ends a running set
    // that has a beta in it, with nothing installed and nothing to try again.
    void setBetas(bool on);
    bool betas() const { return m_betas; }

    Check check() const { return m_check; }
    // Starts a check. False, and nothing changes, while a check or a set is
    // running.
    bool beginCheck();
    // Ends the running check with the releases it found, or with nothing when
    // it failed. `betas` is the beta set, or nothing when betas are off or
    // their list could not be read: the releases then stand alone.
    void finishCheck(std::optional<std::vector<Package>> releases, std::optional<std::vector<Package>> betas = std::nullopt);

    std::span<const Entry> entries() const { return m_entries; }

    // Every package of the mod that may be installed, without the installed
    // version, newest first.
    std::vector<Package> versions(std::size_t mod) const;

    // The set that installs `package`.
    Planned planFor(const Package& package) const;
    // The set that failed last, worked out again.
    Planned retryPlan() const;
    // Whether to try it again at all: not when a package it was asked for
    // turned out not to fit this game, or needs one that did not.
    bool canRetry() const;

    // A disabled mod that this one needs, itself or through another one it
    // needs. Geode loads this mod only once that one is enabled.
    std::optional<std::size_t> disabledNeed(std::size_t mod) const;

    // The mods whose offers the game brings up by itself: those that are
    // installed, and those that are installed by default and that the player
    // did not remove. An offer is left out when it is blocked, and when its
    // set would install a version that was declined, or a mod that the game
    // would not bring up by itself. The offers are installed as one set, so
    // one that does not go with the ones before it in the list of mods is
    // left out too.
    std::vector<std::size_t> startupOffers() const;
    // The one set that installs every startup offer.
    Planned startupPlan() const;
    // Declines the version of every change of `plan`, which for the startup
    // plan are the versions the question listed. Returns what to remember as
    // declined for each of those mods: that version, or a newer one of its
    // kind that was declined before.
    std::vector<std::pair<std::size_t, Version>> decline(const Plan& plan);

    // The next check is the one the main menu asks about its startup offers
    // after. When that check fails or finds nothing to bring up, the
    // question is gone for the rest of the run. One that is due stays until
    // it is dropped, or a later check leaves no startup offers.
    void expectStartupQuestion();
    StartupQuestion startupQuestion() const;
    // The question was asked, or the player opened the list and saw the
    // offers there.
    void dropStartupQuestion();

    // Starts installing `plan`. False, and nothing changes, when the plan has
    // no changes, a set or a check is running, a package it was asked for is
    // not one that may be installed any more, which a beta is not while
    // betas are off, or the plan is no longer the set that installs what it
    // was asked for: what is installed or published has changed since the
    // player saw it.
    bool request(const Plan& plan);
    // The package to download now: the next one of the running set, when
    // nothing is downloading. It is downloading from then on, until
    // finishDownload. The packages come in the order to put them in place,
    // which is `placingOrder`.
    std::optional<Download> startNext();
    // The mod that is downloading.
    std::optional<std::size_t> downloading() const { return m_downloading; }
    // The player uninstalled a mod of the running set since it was asked
    // for. Nothing of the set is to be installed: finishBuildRecord,
    // finishDownload and finishSet take that as the error.
    bool withdrawn() const { return m_withdrawn; }
    // Ends the question to GitHub about the build record of the package that
    // is downloading. With `error`, the whole set fails with that reason.
    // Otherwise the package has its build record.
    void finishBuildRecord(std::optional<std::string> error);
    // Ends the running download. With `error`, the whole set fails with that
    // reason. So it does for a beta that has no build record, whatever was
    // downloaded. Otherwise `needs` is what the downloaded package's own
    // mod.json needs of the other mods, and the set fails when it does not
    // meet them.
    void finishDownload(std::optional<std::string> error, std::vector<Need> needs = {});
    // Every package of the running set is downloaded and checked, and the
    // set can be put in place.
    bool readyToInstall() const;
    // Ends the running set: installed when `error` is nothing, failed with
    // that reason otherwise. Returns what to remember as declined, in the
    // order of the list of mods: each mod that went back, and the version it
    // went back from, or a newer one of its kind that was declined before.
    std::vector<std::pair<std::size_t, Version>> finishSet(std::optional<std::string> error);

    // A set is running.
    bool busy() const { return m_set.has_value(); }
    // Some package was installed since the game started.
    bool restartPending() const;

    // Goes up each time anything a view shows has changed.
    unsigned revision() const { return m_revision; }

private:
    // `gone` says that Geode has no package of the mod, as opposed to one it
    // cannot read.
    void report(std::size_t mod, std::optional<Installed> installed, bool gone);
    void refreshOffers();
    // What is installed, as the planner takes it.
    std::vector<std::optional<Installed>> holdings() const;
    // The packages that may be installed: the releases, and the betas while
    // betas are on.
    std::vector<Package> allowed() const;
    bool isUnfit(const Package& package) const;
    // The allowed packages that are not known not to fit this game: what is
    // offered, and what a set may bring in by itself.
    std::vector<Package> fitting() const;
    Planned planOf(std::span<const Package> asked) const;
    // Declines `version` of the mod, and returns the version of its kind
    // that is remembered as declined for it.
    Version markDeclined(std::size_t mod, const Version& version);
    bool isDeclined(std::size_t mod, const Version& version) const;
    // Fails the running set. `culprit` is the mod whose package failed, with
    // `error` as the reason; the other mods of the set say `others`. Without
    // a culprit, every mod of the set says `error`.
    void failSet(std::optional<std::size_t> culprit, const std::string& error, const std::string& others);
    // Fails the running set because a mod of it was uninstalled.
    void failWithdrawn();
    // Fails the running set because the package that is downloading cannot
    // be installed, with `error` as the reason.
    void failDownload(const std::string& error);
    // Forgets the set that failed, and the failure its mods show.
    void clearFailure();

    std::span<const ManagedMod> m_mods;
    std::vector<Entry> m_entries;
    // What each installed package needs of the other mods.
    std::vector<std::vector<Need>> m_needs;
    // The newest release and the newest beta of a mod that the player
    // turned down or went back from.
    struct Declined {
        std::optional<Version> release;
        std::optional<Version> beta;
    };
    std::vector<Declined> m_declined;
    std::vector<std::vector<Version>> m_unfit;
    std::vector<Presence> m_presence;
    // Whether Geode had a package of the mod, readable or not, at its last
    // report.
    std::vector<bool> m_hasPackage;
    std::vector<Package> m_packages;
    // The set that is running, and how many of its packages are downloaded.
    std::optional<Plan> m_set;
    std::size_t m_downloaded = 0;
    // What each downloaded package of the running set needs.
    std::vector<std::vector<Need>> m_downloadedNeeds;
    std::optional<std::size_t> m_downloading;
    // GitHub has a build record of the package that is downloading.
    bool m_buildRecord = false;
    // The set that failed last, to ask for again.
    std::optional<Plan> m_failed;
    Check m_check = Check::NotRun;
    bool m_betas = false;
    bool m_startupQuestion = false;
    bool m_withdrawn = false;
    // The mod of the running set that the player uninstalled.
    std::optional<std::size_t> m_withdrawnMod;
    unsigned m_revision = 0;
};

} // namespace installer

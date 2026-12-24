#pragma once

#include <Geode/Geode.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/web.hpp>

#include <installer/session.hpp>

#include <asp/fs/Path.hpp>

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace installer::gd {

// The installer while the game runs: the session, and the work around it. It
// asks GitHub for the list of releases and, while betas are on, the beta site
// for its list. It downloads the packages of a set, checks each, and puts
// them in Geode's mods folder together, where the game finds them at its next
// start.
//
// Everything here runs on the main thread. A request's answer comes back
// there too.
class Installer {
public:
    static Installer& get();

    const Session& session() const { return m_session; }

    // Checks for new versions the first time the main menu appears, when the
    // setting for it is on.
    void checkAtStartup();
    // Reads the betas setting and asks for the lists. While a check or a set
    // is running, the check is made once that has ended.
    void check();
    // Reads from Geode which of the mods are installed, which the player
    // disabled and what each requires, and saves what to remember of them.
    // The player changes them in Geode's own pages, while the game runs or in
    // safe mode.
    void readGeode();
    // Why the last check failed.
    const std::string& checkError() const { return m_checkError; }
    // Why the last check found no betas although betas are on. Empty when it
    // read their list, or did not ask for it.
    const std::string& betaError() const { return m_betaError; }

    // Asks the player whether to install the startup offers.
    void showStartupOffer();
    // The list was opened: the player has seen the offers, so the main menu
    // does not bring them up.
    void dropStartupOffer() { m_session.dropStartupQuestion(); }

    // The mod's button in the list: installs the set of its offer, or tries
    // the set that failed again.
    void install(std::size_t mod);
    // Installs the set of `package`, one of a mod's versions.
    void installVersion(const Package& package);
    // How far the running download is, from 0 to 100.
    int downloadPercent() const;

private:
    // One downloaded and checked package of the running set, waiting for the
    // rest.
    struct Staged {
        // The checked download, under a name the game does not load.
        asp::fs::Path part;
        // The file it replaces, or becomes.
        asp::fs::Path package;
        // Where the file it replaces is kept until the whole set is in place.
        asp::fs::Path backup;
    };

    Installer();

    // Takes the betas setting. Turning betas off ends a running set that has
    // a beta in it: its download stops, and nothing of it is installed.
    void setBetas(bool on);
    void onReleasesRead(const geode::utils::web::WebResponse& response);
    void onBetasRead(std::vector<Package> releases, const geode::utils::web::WebResponse& response);
    void finishCheck(std::optional<std::vector<Package>> releases, std::optional<std::vector<Package>> betas);

    // Starts the set, after showing it to the player when it changes more
    // than the button said. Says why when there is no set.
    void propose(const Planned& planned);
    void start(const Plan& plan);
    // Takes the next package of the running set. A beta is downloaded only
    // once GitHub has answered with a build record of it.
    void startNextDownload();
    void onBuildRecordRead(const Session::Download& download, const geode::utils::web::WebResponse& response);
    void downloadPackage(const Session::Download& download);
    void onDownloaded(const Session::Download& download, const geode::utils::web::WebResponse& response);
    // Checks the downloaded package and writes it into the mods folder under
    // a name the game does not load. Returns what the package requires of the
    // other mods, or why it cannot be installed.
    geode::Result<std::vector<Need>> stage(
        const Session::Download& download, const geode::utils::web::WebResponse& response
    );
    // Puts every staged package in its place. When one cannot be, takes out
    // the ones before it again and returns why.
    std::optional<std::string> placeSet();
    void discardStaged();
    // The running set has ended, installed or not.
    void endSet();

    Session m_session;
    geode::async::TaskHolder<geode::utils::web::WebResponse> m_checkTask;
    geode::async::TaskHolder<geode::utils::web::WebResponse> m_betaTask;
    geode::async::TaskHolder<geode::utils::web::WebResponse> m_buildRecordTask;
    geode::async::TaskHolder<geode::utils::web::WebResponse> m_downloadTask;
    // The running download's request, kept to read its progress.
    std::optional<geode::utils::web::WebRequest> m_downloadRequest;
    std::vector<Staged> m_staged;
    std::string m_checkError;
    std::string m_betaError;
    bool m_startupChecked = false;
    // A check was asked for while one, or a set, was running.
    bool m_checkAgain = false;
};

} // namespace installer::gd

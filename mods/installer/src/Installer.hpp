#pragma once

#include <Geode/Geode.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/web.hpp>

#include <installer/session.hpp>

#include <cstddef>
#include <optional>
#include <string>

namespace installer::gd {

// The installer while the game runs: the session, and the work around it. It
// asks GitHub for the list of releases, downloads a package, checks it, and
// puts it in Geode's mods folder, where the game finds it at its next start.
//
// Everything here runs on the main thread. A request's answer comes back
// there too.
class Installer {
public:
    static Installer& get();

    const Session& session() const { return m_session; }

    // Checks for releases the first time the main menu appears, when the
    // setting for it is on.
    void checkAtStartup();
    // Asks GitHub for the list of releases. Does nothing while a check or a
    // download is running.
    void check();
    // Reads from Geode which of the mods are installed and which the player
    // disabled, and saves what to remember of them. The player changes both
    // in Geode's own pages, while the game runs or in safe mode.
    void readGeode();
    // Why the last check failed.
    const std::string& checkError() const { return m_checkError; }

    // Asks the player whether to install the startup offers.
    void showStartupOffer();
    // The list was opened: the player has seen the offers, so the main menu
    // does not bring them up.
    void dropStartupOffer() { m_session.dropStartupQuestion(); }

    // Downloads and installs the mod's offer.
    void install(std::size_t mod);
    // How far the running download is, from 0 to 100.
    int downloadPercent() const;

private:
    Installer();

    void onChecked(const geode::utils::web::WebResponse& response);
    void startNextDownload();
    void onDownloaded(std::size_t mod, const Release& release, const geode::utils::web::WebResponse& response);
    // Checks the downloaded package and puts it in the mods folder. Returns
    // why it could not, or nothing when the package is installed.
    std::optional<std::string> installPackage(
        std::size_t mod, const Release& release, const geode::utils::web::WebResponse& response
    );
    void rememberDeclined(std::size_t mod, const Version& version);

    Session m_session;
    geode::async::TaskHolder<geode::utils::web::WebResponse> m_checkTask;
    geode::async::TaskHolder<geode::utils::web::WebResponse> m_downloadTask;
    // The running download's request, kept to read its progress.
    std::optional<geode::utils::web::WebRequest> m_downloadRequest;
    std::string m_checkError;
    bool m_startupChecked = false;
};

} // namespace installer::gd

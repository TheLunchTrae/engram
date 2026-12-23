#include "Installer.hpp"

#include "ui/InstallerPopup.hpp"

#include <Geode/loader/Dirs.hpp>
#include <Geode/loader/ModMetadata.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/utils/crypto.hpp>
#include <Geode/utils/file.hpp>

#include <installer/catalog.hpp>
#include <installer/releases.hpp>
#include <installer/text.hpp>

#include <asp/fs/fs.hpp>
#include <asp/time/Duration.hpp>

#include <algorithm>
#include <exception>
#include <utility>

using namespace geode::prelude;

namespace installer::gd {

namespace {

// GitHub refuses a request that names no client.
std::string userAgent() {
    return fmt::format("engram-installer/{}", Mod::get()->getVersion().toNonVString());
}

std::string declinedKey(const ManagedMod& mod) {
    return fmt::format("declined-{}", mod.slug);
}

} // namespace

Installer& Installer::get() {
    // Never destroyed: a request may still be running when the game exits,
    // and its holder must not be torn down after the runtime it belongs to.
    static Installer* instance = new Installer();
    return *instance;
}

Installer::Installer() : m_session(catalog()) {
    const auto mods = catalog();
    for (std::size_t mod = 0; mod < mods.size(); ++mod) {
        if (auto* installed = Loader::get()->getInstalledMod(mods[mod].id)) {
            m_session.setInstalled(mod, Version::parse(installed->getVersion().toVString()));
        }
        m_session.setDeclined(mod, Version::parse(Mod::get()->getSavedValue<std::string>(declinedKey(mods[mod]))));
    }
}

void Installer::checkAtStartup() {
    if (m_startupChecked) return;
    m_startupChecked = true;
    if (!Mod::get()->getSettingValue<bool>("check-at-startup")) return;
    m_offerAtMenu = true;
    this->check();
}

void Installer::check() {
    m_session.setAllowPrereleases(Mod::get()->getSettingValue<bool>("prereleases"));
    if (!m_session.beginCheck()) return;
    m_checkError.clear();

    auto request = web::WebRequest();
    request.userAgent(userAgent());
    request.header("Accept", "application/vnd.github+json");
    request.header("X-GitHub-Api-Version", "2022-11-28");
    request.timeout(asp::Duration::fromSecs(30));
    m_checkTask.spawn(request.get(releaseListUrl()), [this](web::WebResponse response) {
        this->onChecked(response);
    });
}

void Installer::onChecked(const web::WebResponse& response) {
    std::optional<std::vector<Release>> releases;
    try {
        if (!response.ok()) {
            m_checkError = requestErrorText(response.code());
            log::warn("The list of releases was not read: status {}, {}", response.code(), response.errorMessage());
        } else if (const auto body = response.string(); body.isOk()) {
            releases = parseReleases(body.unwrap(), catalog());
        }
        if (response.ok() && !releases) {
            m_checkError = "GitHub's answer could not be read.";
            log::warn("The list of releases is not in the form expected");
        }
    } catch (const std::exception& error) {
        releases.reset();
        m_checkError = "GitHub's answer could not be read.";
        log::error("Reading the list of releases failed: {}", error.what());
    }
    m_session.finishCheck(std::move(releases));
}

Installer::StartupOffer Installer::startupOffer() const {
    if (!m_offerAtMenu) return StartupOffer::None;
    switch (m_session.check()) {
        case Session::Check::NotRun:
        case Session::Check::Running: return StartupOffer::Waiting;
        case Session::Check::Failed: return StartupOffer::None;
        case Session::Check::Done: break;
    }
    return m_session.startupOffers().empty() ? StartupOffer::None : StartupOffer::Due;
}

void Installer::showStartupOffer() {
    m_offerAtMenu = false;
    const std::string text = startupOfferText(m_session);
    if (text.empty()) return;

    createQuickPopup(
        "Engram Installer", text + "\n\nDownload and install now?", "Not now", "Install", 380.f,
        [](FLAlertLayer*, bool install) {
            auto& self = Installer::get();
            if (!install) {
                for (const auto& [mod, version] : self.m_session.declineStartupOffers()) {
                    self.rememberDeclined(mod, version);
                }
                return;
            }
            for (const std::size_t mod : self.m_session.startupOffers()) self.m_session.request(mod);
            self.startNextDownload();
            if (auto* popup = InstallerPopup::create()) popup->show();
        }
    );
}

void Installer::install(std::size_t mod) {
    if (m_session.request(mod)) this->startNextDownload();
}

int Installer::downloadPercent() const {
    if (!m_downloadRequest) return 0;
    const float percent = m_downloadRequest->getProgress().downloadProgress().value_or(0.f);
    return std::clamp(static_cast<int>(percent), 0, 100);
}

void Installer::startNextDownload() {
    const auto next = m_session.startNext();
    if (!next) return;
    const Session::Entry& entry = m_session.entries()[*next];
    const Release release = *entry.offer;

    m_downloadRequest.emplace();
    m_downloadRequest->userAgent(userAgent());
    m_downloadRequest->timeout(asp::Duration::fromSecs(300));
    m_downloadTask.spawn(
        m_downloadRequest->get(packageUrl(release, *entry.mod)),
        [this, mod = *next, release](web::WebResponse response) { this->onDownloaded(mod, release, response); }
    );
}

void Installer::onDownloaded(std::size_t mod, const Release& release, const web::WebResponse& response) {
    m_downloadRequest.reset();

    std::optional<std::string> error;
    try {
        error = this->installPackage(mod, release, response);
    } catch (const std::exception& thrown) {
        error = "The package could not be installed.";
        log::error("Installing {} failed: {}", release.tag, thrown.what());
    }
    if (error) {
        log::warn("{} was not installed: {}", release.tag, *error);
    } else {
        log::info("Installed {}", release.tag);
    }
    m_session.finishDownload(std::move(error));

    // The next download starts once this answer's own task has ended.
    Loader::get()->queueInMainThread([] { Installer::get().startNextDownload(); });
}

std::optional<std::string> Installer::installPackage(
    std::size_t mod, const Release& release, const web::WebResponse& response
) {
    const ManagedMod& managed = catalog()[mod];

    if (!response.ok()) {
        log::warn("The download of {} ended with status {}, {}", release.tag, response.code(), response.errorMessage());
        return requestErrorText(response.code());
    }
    const ByteVector& data = response.data();
    if (data.size() != release.size) return "The download is not complete.";
    if (geode::sha256(data).toString() != release.sha256) return "The download does not match the release.";

    // Written next to its final place, under a name the game does not load,
    // so that the package in use is replaced only by one that passed every
    // check.
    const auto package = dirs::getModsDir() / fmt::format("{}.geode", managed.id);
    const auto part = dirs::getModsDir() / fmt::format("{}.geode.part", managed.id);
    if (const auto written = file::writeBinary(part, data); written.isErr()) {
        log::warn("Writing {} failed: {}", part, written.unwrapErr());
        (void)asp::fs::remove(part);
        return "The package could not be written to the mods folder.";
    }

    const auto reject = [&part](std::string reason) {
        (void)asp::fs::remove(part);
        return std::optional(std::move(reason));
    };

    const ModMetadata metadata = ModMetadata::createFromGeodeFile(part);
    if (metadata.hasErrors()) return reject("The package could not be read.");
    if (metadata.getID() != managed.id) return reject("The package holds another mod.");
    if (Version::parse(metadata.getVersion().toVString()) != release.version) {
        return reject("The package holds another version.");
    }
    if (const auto fits = metadata.checkTargetVersions(); fits.isErr()) {
        // This version cannot load here, so the game stops bringing it up.
        m_session.setDeclined(mod, release.version);
        this->rememberDeclined(mod, release.version);
        log::warn("{} does not fit this game: {}", release.tag, fits.unwrapErr());
        return reject("This version is made for another version of Geometry Dash or Geode.");
    }

    if (const auto renamed = asp::fs::rename(part, package); renamed.isErr()) {
        log::warn("Replacing {} failed: {}", package, renamed.unwrapErr());
        return reject("The package in the mods folder could not be replaced.");
    }
    return std::nullopt;
}

void Installer::rememberDeclined(std::size_t mod, const Version& version) {
    Mod::get()->setSavedValue<std::string>(declinedKey(catalog()[mod]), version.toString());
}

} // namespace installer::gd

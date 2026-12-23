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
#include <filesystem>
#include <system_error>
#include <utility>

using namespace geode::prelude;

namespace installer::gd {

namespace {

// GitHub refuses a request that names no client.
std::string userAgent() {
    return fmt::format("engram-installer/{}", Mod::get()->getVersion().toNonVString());
}

// The saved values. docs/developer/installer.md describes them.
constexpr const char* kUnfitOnKey = "unfit-on";

std::string declinedKey(const ManagedMod& mod) {
    return fmt::format("declined-{}", mod.slug);
}

std::string unfitKey(const ManagedMod& mod) {
    return fmt::format("unfit-{}", mod.slug);
}

std::string presenceKey(const ManagedMod& mod) {
    return fmt::format("presence-{}", mod.slug);
}

std::string saved(const std::string& key) {
    return Mod::get()->getSavedValue<std::string>(key);
}

// Saves at once. The values matter most after a crash, when the game has not
// saved by itself.
void save(const std::string& key, const std::string& value) {
    if (saved(key) == value) return;
    Mod::get()->setSavedValue<std::string>(key, value);
    if (const auto written = Mod::get()->saveData(); written.isErr()) {
        log::warn("Saving {} failed: {}", key, written.unwrapErr());
    }
}

// The Geode and the game that a version is found to fit or not to fit.
std::string platform() {
    return fmt::format("{} {}", Loader::get()->getVersion().toVString(), Loader::get()->getGameVersion());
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
    // A version that did not fit is declined only for the Geode and the game
    // it did not fit.
    const bool samePlatform = saved(kUnfitOnKey) == platform();
    save(kUnfitOnKey, platform());
    for (std::size_t mod = 0; mod < mods.size(); ++mod) {
        if (!samePlatform) save(unfitKey(mods[mod]), "");
        // The offer is the newest release, so only the newer of the two
        // versions can be it.
        m_session.setDeclined(
            mod, std::max(Version::parse(saved(declinedKey(mods[mod]))), Version::parse(saved(unfitKey(mods[mod]))))
        );
        m_session.setPresence(mod, parsePresence(saved(presenceKey(mods[mod]))));
    }
    this->readGeode();
}

void Installer::readGeode() {
    const auto mods = catalog();
    for (std::size_t mod = 0; mod < mods.size(); ++mod) {
        std::optional<Installed> installed;
        // A package that Geode cannot read counts as not installed, so that
        // installing the mod replaces it.
        if (auto* found = Loader::get()->getInstalledMod(mods[mod].id); found && !found->getMetadata().hasErrors()) {
            if (const auto version = Version::parse(found->getVersion().toVString())) {
                installed = Installed{*version, found->isOrWillBeEnabled()};
            }
        }
        m_session.setInstalled(mod, installed);
        save(presenceKey(mods[mod]), std::string(presenceName(m_session.presence(mod))));
    }
}

void Installer::checkAtStartup() {
    if (m_startupChecked) return;
    m_startupChecked = true;
    if (!Mod::get()->getSettingValue<bool>("check-at-startup")) return;
    m_session.expectStartupQuestion();
    this->check();
}

void Installer::check() {
    this->readGeode();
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

void Installer::showStartupOffer() {
    // What the player did in Geode's own pages since the check counts.
    this->readGeode();
    m_session.dropStartupQuestion();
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
    save(presenceKey(catalog()[mod]), std::string(presenceName(m_session.presence(mod))));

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
    if (auto problem = downloadProblem(release, data.size(), geode::sha256(data).toString())) return problem;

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
    if (auto problem = packageProblem(release, managed, metadata.getID(), metadata.getVersion().toVString())) {
        return reject(std::move(*problem));
    }
    if (const auto fits = metadata.checkTargetVersions(); fits.isErr()) {
        // This version cannot load here, so the game stops bringing it up
        // until Geode or the game is another version.
        m_session.setDeclined(mod, release.version);
        save(unfitKey(managed), release.version.toString());
        log::warn("{} does not fit this game: {}", release.tag, fits.unwrapErr());
        return reject("It is made for another version of the game or of Geode.");
    }

    if (const auto renamed = asp::fs::rename(part, package); renamed.isErr()) {
        log::warn("Replacing {} failed: {}", package, renamed.unwrapErr());
        return reject("The package in the mods folder could not be replaced.");
    }

    // The mod may have been loaded from a package with another file name.
    // Left there, Geode would find two packages of one mod at its next start
    // and load only the first. It is removed only when it is known to be
    // another file than the one just put in place.
    if (auto* loaded = Loader::get()->getInstalledMod(managed.id)) {
        const asp::fs::Path from = loaded->getPackagePath();
        std::error_code unknown;
        const bool same = std::filesystem::equivalent(
            std::filesystem::path(from.native()), std::filesystem::path(package.native()), unknown
        );
        if (!unknown && !same) {
            if (const auto removed = asp::fs::remove(from); removed.isErr()) {
                log::warn("Removing {} failed: {}", from, removed.unwrapErr());
                return "An earlier package of the mod could not be removed from the mods folder.";
            }
        }
    }
    return std::nullopt;
}

void Installer::rememberDeclined(std::size_t mod, const Version& version) {
    save(declinedKey(catalog()[mod]), version.toString());
}

} // namespace installer::gd

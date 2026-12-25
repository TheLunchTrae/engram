#include "Installer.hpp"

#include "ui/InstallerPopup.hpp"

#include <Geode/loader/Dirs.hpp>
#include <Geode/loader/ModMetadata.hpp>
#include <Geode/loader/SettingV3.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/utils/crypto.hpp>
#include <Geode/utils/file.hpp>

#include <installer/catalog.hpp>
#include <installer/packages.hpp>
#include <installer/text.hpp>

#include <asp/fs/fs.hpp>
#include <asp/time/Duration.hpp>

#include <algorithm>
#include <exception>
#include <utility>

using namespace geode::prelude;

namespace installer::gd {

namespace {

constexpr const char* kTitle = "Engram Installer";
constexpr const char* kBetasSetting = "betas";

// GitHub refuses a request that names no client.
std::string userAgent() {
    return fmt::format("engram-installer/{}", Mod::get()->getVersion().toNonVString());
}

// A request to GitHub's API. It names the later of the API's two versions:
// the core reads what both give, and GitHub has named a day on which it can
// stop answering the earlier one.
web::WebRequest githubRequest() {
    auto request = web::WebRequest();
    request.userAgent(userAgent());
    request.header("Accept", "application/vnd.github+json");
    request.header("X-GitHub-Api-Version", "2026-03-10");
    request.timeout(asp::Duration::fromSecs(30));
    return request;
}

// The saved values. docs/developer/installer.md describes them.
constexpr const char* kUnfitOnKey = "unfit-on";

// A release and a beta that were declined are saved apart.
std::string declinedKey(const ManagedMod& mod, bool beta) {
    return beta ? fmt::format("declined-beta-{}", mod.slug) : fmt::format("declined-{}", mod.slug);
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

void rememberDeclined(const std::vector<std::pair<std::size_t, Version>>& declined) {
    for (const auto& [mod, version] : declined) {
        save(declinedKey(catalog()[mod], !version.isFinal()), version.toString());
    }
}

// The Geode and the game that a version is found to fit or not to fit.
std::string platform() {
    return fmt::format("{} {}", Loader::get()->getVersion().toVString(), Loader::get()->getGameVersion());
}

// What a package requires of the other mods the installer looks after, as
// its own mod.json says. Geode writes a requirement as ">=<version>" or "*",
// which is what a Requirement reads. Nothing when one cannot be read.
std::optional<std::vector<Need>> needsOf(const ModMetadata& metadata) {
    const auto mods = catalog();
    std::vector<Need> needs;
    for (const auto& dependency : metadata.getDependencies()) {
        // Geode loads a mod without a dependency that is not required.
        if (!dependency.isRequired()) continue;
        for (std::size_t mod = 0; mod < mods.size(); ++mod) {
            if (mods[mod].id != dependency.getID()) continue;
            const auto requirement = Requirement::parse(dependency.getVersion().toString());
            if (!requirement) return std::nullopt;
            needs.push_back({mod, *requirement});
        }
    }
    return needs;
}

// A file of the mod's in the mods folder that the game does not load: Geode
// loads only files whose name ends in .geode.
asp::fs::Path besidePackages(const ManagedMod& mod, const char* ending) {
    return dirs::getModsDir() / fmt::format("{}.geode{}", mod.id, ending);
}

// The file a package of the mod goes to. It replaces the one Geode loaded
// the mod from, whatever its file name, so that the folder never holds two
// packages of one mod. Only a package that is there, in the mods folder, is
// replaced: for a mod that Geode installed from a file since the game
// started, Geode reports a file elsewhere, or one it deleted, and not its
// copy in the folder.
asp::fs::Path packageFile(const ManagedMod& mod) {
    const asp::fs::Path mods = dirs::getModsDir();
    if (auto* loaded = Loader::get()->getInstalledMod(mod.id)) {
        const asp::fs::Path from = loaded->getPackagePath();
        if (const auto folder = from.parent(); from.exists() && folder && folder->equivalent(mods)) return from;
    }
    return mods / fmt::format("{}.geode", mod.id);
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
        for (const bool beta : {false, true}) {
            if (const auto declined = Version::parse(saved(declinedKey(mods[mod], beta)))) {
                m_session.setDeclined(mod, *declined);
            }
        }
        m_session.setUnfit(mod, Version::parse(saved(unfitKey(mods[mod]))));
        m_session.setPresence(mod, parsePresence(saved(presenceKey(mods[mod]))));
        // What a set left behind when the game ended in the middle of it.
        (void)asp::fs::remove(besidePackages(mods[mod], ".part"));
        (void)asp::fs::remove(besidePackages(mods[mod], ".old"));
    }
    m_session.setBetas(Mod::get()->getSettingValue<bool>(kBetasSetting));
    this->readGeode();

    listenForSettingChanges<bool>(kBetasSetting, [](bool on) {
        auto& self = Installer::get();
        self.setBetas(on);
        // The lists are read again for the new setting, unless nothing was
        // asked yet: then the first check reads them.
        if (self.m_session.check() != Session::Check::NotRun) self.check();
    });
}

void Installer::setBetas(bool on) {
    const bool running = m_session.busy();
    m_session.setBetas(on);
    if (!running || m_session.busy()) return;
    // The session ended a set with a beta in it. Nothing more is asked of
    // the beta site, and nothing of the set was put in place yet.
    m_buildRecordTask.cancel();
    m_downloadTask.cancel();
    m_downloadRequest.reset();
    this->discardStaged();
    log::info("Betas were turned off, so the set that was downloading was not installed");
}

void Installer::readGeode() {
    const auto mods = catalog();
    for (std::size_t mod = 0; mod < mods.size(); ++mod) {
        auto* found = Loader::get()->getInstalledMod(mods[mod].id);
        const auto version = found ? Version::parse(found->getVersion().toVString()) : std::nullopt;
        if (!found) {
            m_session.setInstalled(mod, std::nullopt);
        } else if (found->getMetadata().hasErrors() || !version) {
            // Geode has the package and cannot read it. Installing the mod
            // replaces it.
            m_session.setUnreadable(mod);
        } else {
            auto needs = needsOf(found->getMetadata()).value_or(std::vector<Need>());
            m_session.setInstalled(mod, Installed{*version, found->isOrWillBeEnabled(), std::move(needs)});
        }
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
    this->setBetas(Mod::get()->getSettingValue<bool>(kBetasSetting));
    if (!m_session.beginCheck()) {
        m_checkAgain = true;
        return;
    }
    m_checkAgain = false;
    m_checkError.clear();
    m_betaError.clear();

    m_checkTask.spawn(githubRequest().get(releaseListUrl()), [this](web::WebResponse response) {
        this->onReleasesRead(response);
    });
}

void Installer::onReleasesRead(const web::WebResponse& response) {
    std::optional<std::vector<Package>> releases;
    try {
        if (!response.ok()) {
            m_checkError = requestErrorText(Package::Source::Release, response.code());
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
    // The beta site is asked only while betas are on, which is the setting
    // as it is now and not as it was when the check started.
    if (!releases || !m_session.betas()) {
        this->finishCheck(std::move(releases), std::nullopt);
        return;
    }

    auto request = web::WebRequest();
    request.userAgent(userAgent());
    request.timeout(asp::Duration::fromSecs(30));
    m_betaTask.spawn(request.get(betaListUrl()), [this, found = std::move(*releases)](web::WebResponse answer) {
        this->onBetasRead(found, answer);
    });
}

void Installer::onBetasRead(std::vector<Package> releases, const web::WebResponse& response) {
    // Betas were turned off since the site was asked: its answer is not read.
    if (!m_session.betas()) {
        this->finishCheck(std::move(releases), std::nullopt);
        return;
    }
    std::optional<std::vector<Package>> betas;
    try {
        if (!response.ok()) {
            m_betaError = requestErrorText(Package::Source::Beta, response.code());
            log::warn("The list of betas was not read: status {}, {}", response.code(), response.errorMessage());
        } else if (const auto body = response.string(); body.isOk()) {
            betas = parseBetas(body.unwrap(), catalog());
        }
        if (response.ok() && !betas) {
            m_betaError = "The beta site's answer could not be read.";
            log::warn("The list of betas is not in the form expected");
        }
    } catch (const std::exception& error) {
        betas.reset();
        m_betaError = "The beta site's answer could not be read.";
        log::error("Reading the list of betas failed: {}", error.what());
    }
    // Without the betas, the releases stand alone.
    this->finishCheck(std::move(releases), std::move(betas));
}

void Installer::finishCheck(std::optional<std::vector<Package>> releases, std::optional<std::vector<Package>> betas) {
    m_session.finishCheck(std::move(releases), std::move(betas));
    // The next check starts once this answer's own task has ended.
    if (m_checkAgain) Loader::get()->queueInMainThread([] { Installer::get().check(); });
}

void Installer::showStartupOffer() {
    // What the player did in Geode's own pages since the check counts.
    this->readGeode();
    m_session.dropStartupQuestion();
    const Planned planned = m_session.startupPlan();
    const std::string text = startupOfferText(m_session);
    if (!planned.ok() || text.empty()) return;

    // The answer is about the set the question lists, whatever a check that
    // ends while it is on screen finds.
    createQuickPopup(
        kTitle, text + "\n\nDownload and install now?", "Not now", "Install", 400.f,
        [plan = planned.plan](FLAlertLayer*, bool install) {
            auto& self = Installer::get();
            if (!install) {
                rememberDeclined(self.m_session.decline(plan));
                return;
            }
            self.start(plan);
            if (auto* popup = InstallerPopup::create()) popup->show();
        }
    );
}

void Installer::install(std::size_t mod) {
    // An uninstall in Geode that comes before the request is not one that
    // withdraws it.
    this->readGeode();
    const Session::Entry& entry = m_session.entries()[mod];
    if (entry.activity == Session::Activity::Failed) {
        this->propose(m_session.retryPlan());
    } else if (!entry.offer) {
        return;
    } else if (!entry.blocked.empty()) {
        this->propose(Planned{{}, entry.blocked});
    } else {
        this->propose(Planned{entry.plan, {}});
    }
}

void Installer::installVersion(const Package& package) {
    this->readGeode();
    this->propose(m_session.planFor(package));
}

void Installer::propose(const Planned& planned) {
    if (!planned.ok()) {
        FLAlertLayer::create(kTitle, planned.problem, "OK")->show();
        return;
    }
    if (planned.plan.changes.empty()) return;
    if (!asksFirst(planned.plan)) {
        this->start(planned.plan);
        return;
    }
    createQuickPopup(
        kTitle, planText(m_session, planned.plan) + "\n\nDownload and install now?", "Cancel", "Install", 400.f,
        [plan = planned.plan](FLAlertLayer*, bool install) {
            if (install) Installer::get().start(plan);
        }
    );
}

void Installer::start(const Plan& plan) {
    // A second press of a button, before its list has redrawn without it,
    // asks for a set while the set of the first press runs.
    if (m_session.busy()) return;
    this->readGeode();
    if (!m_session.request(plan)) {
        // What is installed or published is not what the player saw any
        // more, or a check is running.
        Notification::create("Nothing was installed. Look at the list and try again.", NotificationIcon::Warning)->show();
        return;
    }
    this->startNextDownload();
}

int Installer::downloadPercent() const {
    if (!m_downloadRequest) return 0;
    const float percent = m_downloadRequest->getProgress().downloadProgress().value_or(0.f);
    return std::clamp(static_cast<int>(percent), 0, 100);
}

void Installer::startNextDownload() {
    const auto next = m_session.startNext();
    if (!next) return;

    const auto buildRecord = buildRecordUrl(next->package);
    if (!buildRecord) {
        this->downloadPackage(*next);
        return;
    }
    m_buildRecordTask.spawn(githubRequest().get(*buildRecord), [this, download = *next](web::WebResponse response) {
        this->onBuildRecordRead(download, response);
    });
}

void Installer::onBuildRecordRead(const Session::Download& download, const web::WebResponse& response) {
    // The package is refused unless the answer is read and holds a record.
    std::optional<std::string> error = "GitHub's answer could not be read.";
    try {
        if (!response.ok()) {
            error = buildRecordErrorText(response.code());
            log::warn("The build record was not read: status {}, {}", response.code(), response.errorMessage());
        } else if (const auto body = response.string(); body.isOk()) {
            error = buildRecordProblem(body.unwrap());
        }
    } catch (const std::exception& thrown) {
        log::error("Reading the build record failed: {}", thrown.what());
    }
    if (error) {
        log::warn(
            "{} {} was not downloaded: {}", catalog()[download.mod].name, download.package.version.toString(), *error
        );
    }
    m_session.finishBuildRecord(std::move(error));
    if (!m_session.busy()) {
        // The set failed, and nothing of it is installed.
        this->endSet();
        return;
    }
    this->downloadPackage(download);
}

void Installer::downloadPackage(const Session::Download& download) {
    m_downloadRequest.emplace();
    m_downloadRequest->userAgent(userAgent());
    m_downloadRequest->timeout(asp::Duration::fromSecs(300));
    m_downloadTask.spawn(
        m_downloadRequest->get(packageUrl(download.package, catalog()[download.mod])),
        [this, download](web::WebResponse response) { this->onDownloaded(download, response); }
    );
}

void Installer::onDownloaded(const Session::Download& download, const web::WebResponse& response) {
    m_downloadRequest.reset();
    const std::string named = fmt::format("{} {}", catalog()[download.mod].name, download.package.version.toString());

    std::optional<std::string> error;
    std::vector<Need> needs;
    try {
        // The player may have uninstalled a mod of the set in Geode since
        // asking for it. The session then takes the set as withdrawn.
        this->readGeode();
        if (!m_session.withdrawn()) {
            auto staged = this->stage(download, response);
            if (staged.isOk()) {
                needs = std::move(staged).unwrap();
            } else {
                error = std::move(staged).unwrapErr();
            }
        }
    } catch (const std::exception& thrown) {
        error = "The package could not be checked.";
        log::error("Checking {} failed: {}", named, thrown.what());
        (void)asp::fs::remove(besidePackages(catalog()[download.mod], ".part"));
    }
    if (error) log::warn("{} was not installed: {}", named, *error);
    m_session.finishDownload(std::move(error), std::move(needs));

    if (!m_session.busy()) {
        // The set failed, and nothing of it is installed.
        this->endSet();
        return;
    }
    if (!m_session.readyToInstall()) {
        // The next download starts once this answer's own task has ended.
        Loader::get()->queueInMainThread([] { Installer::get().startNextDownload(); });
        return;
    }

    std::optional<std::string> placeError;
    try {
        this->readGeode();
    } catch (const std::exception& thrown) {
        placeError = "The packages could not be put in the mods folder.";
        log::error("Reading Geode's mods failed: {}", thrown.what());
    }
    if (!placeError && !m_session.withdrawn()) placeError = this->placeSet();
    if (placeError) log::warn("The set was not installed: {}", *placeError);
    const bool failed = placeError.has_value() || m_session.withdrawn();
    rememberDeclined(m_session.finishSet(std::move(placeError)));
    if (!failed) log::info("Installed the set that ends with {}", named);
    this->endSet();
}

Result<std::vector<Need>> Installer::stage(const Session::Download& download, const web::WebResponse& response) {
    const ManagedMod& managed = catalog()[download.mod];
    const Package& package = download.package;

    if (!response.ok()) {
        log::warn("The download ended with status {}, {}", response.code(), response.errorMessage());
        return Err(requestErrorText(package.source, response.code()));
    }
    const ByteVector& data = response.data();
    if (auto problem = downloadProblem(package, data.size(), geode::sha256(data).toString())) {
        return Err(std::move(*problem));
    }

    // Written into the mods folder under a name the game does not load, so
    // that a package in use is replaced only by one that passed every check,
    // and only together with the rest of its set.
    Staged staged{besidePackages(managed, ".part"), packageFile(managed), besidePackages(managed, ".old")};
    if (const auto written = file::writeBinary(staged.part, data); written.isErr()) {
        log::warn("Writing {} failed: {}", staged.part, written.unwrapErr());
        (void)asp::fs::remove(staged.part);
        return Err(std::string("The package could not be written to the mods folder."));
    }

    const auto reject = [&staged](std::string reason) -> Result<std::vector<Need>> {
        (void)asp::fs::remove(staged.part);
        return Err(std::move(reason));
    };

    const ModMetadata metadata = ModMetadata::createFromGeodeFile(staged.part);
    if (metadata.hasErrors()) return reject("The package could not be read.");
    if (auto problem = packageProblem(package, managed, metadata.getID(), metadata.getVersion().toVString())) {
        return reject(std::move(*problem));
    }
    if (const auto fits = metadata.checkTargetVersions(); fits.isErr()) {
        // This version cannot load here, so the game stops bringing it up
        // until Geode or the game is another version.
        m_session.setUnfit(download.mod, package.version);
        save(unfitKey(managed), package.version.toString());
        log::warn("{} {} does not fit this game: {}", managed.name, package.version.toString(), fits.unwrapErr());
        return reject("It is made for another version of the game or of Geode.");
    }
    auto needs = needsOf(metadata);
    if (!needs) return reject("What the package requires could not be read.");

    m_staged.push_back(std::move(staged));
    return Ok(std::move(*needs));
}

std::optional<std::string> Installer::placeSet() {
    // Each package in use is copied aside before it is replaced, and a
    // rename replaces a file in one step. A set that cannot be put in place
    // whole is taken out again, newest first, so that the folder ends up
    // with the whole set or with what it had before. The packages are staged
    // in the session's placing order, so the folder holds a set that Geode
    // loads after each of them. Taking out stops at a package that cannot be
    // taken out, because the ones before it are such a set only with it.
    std::optional<std::string> error;
    std::size_t placed = 0;
    try {
        for (; placed < m_staged.size(); ++placed) {
            const Staged& staged = m_staged[placed];
            (void)asp::fs::remove(staged.backup);
            if (staged.package.exists()) {
                if (const auto kept = asp::fs::copy(staged.package, staged.backup); kept.isErr()) {
                    log::warn("Copying {} failed: {}", staged.package, kept.unwrapErr());
                    error = "A package in the mods folder could not be copied.";
                    break;
                }
            }
            if (const auto renamed = asp::fs::rename(staged.part, staged.package); renamed.isErr()) {
                log::warn("Replacing {} failed: {}", staged.package, renamed.unwrapErr());
                error = "A package in the mods folder could not be replaced.";
                break;
            }
        }
    } catch (const std::exception& thrown) {
        log::error("Putting the set in place failed: {}", thrown.what());
        error = "The packages could not be put in the mods folder.";
    }
    if (!error) return std::nullopt;

    for (; placed > 0; --placed) {
        const Staged& staged = m_staged[placed - 1];
        bool undone = false;
        try {
            const auto result = asp::fs::exists(staged.backup) ? asp::fs::rename(staged.backup, staged.package)
                                                               : asp::fs::remove(staged.package);
            undone = result.isOk();
            if (!undone) log::error("Putting {} back failed: {}", staged.package, result.unwrapErr());
        } catch (const std::exception& thrown) {
            log::error("Putting {} back failed: {}", staged.package, thrown.what());
        }
        if (!undone) {
            error = "Part of the set is in place. Restart the game to see what is installed.";
            break;
        }
    }
    return error;
}

void Installer::discardStaged() {
    for (const Staged& staged : m_staged) {
        (void)asp::fs::remove(staged.part);
        (void)asp::fs::remove(staged.backup);
    }
    m_staged.clear();
}

void Installer::endSet() {
    this->discardStaged();
    const auto mods = catalog();
    for (std::size_t mod = 0; mod < mods.size(); ++mod) {
        save(presenceKey(mods[mod]), std::string(presenceName(m_session.presence(mod))));
    }
    // The next check starts once this answer's own task has ended.
    if (m_checkAgain) Loader::get()->queueInMainThread([] { Installer::get().check(); });
}

} // namespace installer::gd

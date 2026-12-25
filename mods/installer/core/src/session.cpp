#include "installer/session.hpp"

#include <algorithm>

namespace installer {

namespace {

bool holdsBeta(const Plan& plan) {
    return std::ranges::any_of(plan.changes, [](const Change& change) {
        return change.package.source == Package::Source::Beta;
    });
}

} // namespace

std::string_view presenceName(Presence presence) {
    switch (presence) {
        case Presence::Installed: return "installed";
        case Presence::Removed: return "removed";
        case Presence::Unknown: break;
    }
    return "";
}

Presence parsePresence(std::string_view name) {
    if (name == presenceName(Presence::Installed)) return Presence::Installed;
    if (name == presenceName(Presence::Removed)) return Presence::Removed;
    return Presence::Unknown;
}

Session::Session(std::span<const ManagedMod> mods)
    : m_mods(mods),
      m_needs(mods.size()),
      m_declined(mods.size()),
      m_unfit(mods.size()),
      m_presence(mods.size(), Presence::Unknown),
      m_hasPackage(mods.size(), false),
      m_downloadedNeeds(mods.size()) {
    m_entries.reserve(mods.size());
    for (const ManagedMod& mod : mods) {
        Entry entry;
        entry.mod = &mod;
        m_entries.push_back(std::move(entry));
    }
}

void Session::setPresence(std::size_t mod, Presence remembered) {
    if (mod >= m_presence.size()) return;
    m_presence[mod] = remembered;
    ++m_revision;
}

Presence Session::presence(std::size_t mod) const {
    return mod < m_presence.size() ? m_presence[mod] : Presence::Unknown;
}

void Session::setInstalled(std::size_t mod, std::optional<Installed> installed) {
    const bool gone = !installed.has_value();
    this->report(mod, std::move(installed), gone);
}

void Session::setUnreadable(std::size_t mod) {
    this->report(mod, std::nullopt, false);
}

void Session::report(std::size_t mod, std::optional<Installed> installed, bool gone) {
    if (mod >= m_entries.size()) return;
    Entry& entry = m_entries[mod];
    const bool disabled = installed && !installed->enabled;

    // The player took the mod out: a set that was asked for before must not
    // put it back, and is not installed without it.
    const bool had = m_hasPackage[mod];
    m_hasPackage[mod] = !gone;
    if (had && gone && m_set && m_set->changeOf(mod) && !m_withdrawn) {
        m_withdrawn = true;
        m_withdrawnMod = mod;
    }

    if (entry.restartPending) {
        if (!installed || entry.disabled == disabled) return;
        entry.disabled = disabled;
        ++m_revision;
        return;
    }

    const std::optional<Version> version = installed ? std::optional(installed->version) : std::nullopt;
    std::vector<Need> needs = installed ? std::move(installed->needs) : std::vector<Need>();
    Presence& presence = m_presence[mod];
    const Presence before = presence;
    if (version) {
        presence = Presence::Installed;
    } else if (gone && presence == Presence::Installed) {
        presence = Presence::Removed;
    }
    if (entry.installed == version && entry.disabled == disabled && presence == before && m_needs[mod] == needs) return;

    entry.installed = version;
    entry.disabled = disabled;
    m_needs[mod] = std::move(needs);
    this->refreshOffers();
    ++m_revision;
}

std::span<const Version> Session::addUnfit(std::size_t mod, const Version& version) {
    if (mod >= m_unfit.size()) return {};
    std::vector<Version>& unfit = m_unfit[mod];
    if (std::ranges::find(unfit, version) == unfit.end()) {
        unfit.push_back(version);
        this->refreshOffers();
        ++m_revision;
    }
    return unfit;
}

void Session::setDeclined(std::size_t mod, const Version& version) {
    if (mod >= m_declined.size()) return;
    this->markDeclined(mod, version);
    ++m_revision;
}

void Session::setBetas(bool on) {
    if (m_betas == on) return;
    m_betas = on;
    // Nothing is asked of the beta site while betas are off, so a set with a
    // beta in it ends here. It is no failure to try again.
    if (!on && m_set && holdsBeta(*m_set)) this->failSet(std::nullopt, {}, {});
    this->clearFailure();
    this->refreshOffers();
    ++m_revision;
}

bool Session::beginCheck() {
    if (m_check == Check::Running || this->busy()) return false;
    m_check = Check::Running;
    ++m_revision;
    return true;
}

void Session::finishCheck(std::optional<std::vector<Package>> releases, std::optional<std::vector<Package>> betas) {
    if (m_check != Check::Running) return;
    if (releases) {
        std::vector<Package> found = std::move(*releases);
        if (betas) found.insert(found.end(), betas->begin(), betas->end());
        // A failure is about the packages that were tried: it stays while
        // the same ones are published, and goes when anything else is.
        if (found != m_packages) this->clearFailure();
        m_packages = std::move(found);
        m_check = Check::Done;
        this->refreshOffers();
    } else {
        m_check = Check::Failed;
    }
    // The startup question is the startup check's to answer. One that
    // failed or found nothing to bring up answers it for the rest of the
    // run. A question that is due and was not asked yet stays through a
    // later check that leaves startup offers, which a failed one does.
    if (this->startupQuestion() != StartupQuestion::Due) m_startupQuestion = false;
    ++m_revision;
}

std::vector<Package> Session::versions(std::size_t mod) const {
    std::vector<Package> versions;
    if (mod >= m_entries.size()) return versions;
    for (Package& package : this->allowed()) {
        if (package.mod == mod && package.version != m_entries[mod].installed) versions.push_back(std::move(package));
    }
    std::ranges::sort(versions, [](const Package& a, const Package& b) { return a.version > b.version; });
    return versions;
}

Planned Session::planFor(const Package& package) const {
    return this->planOf({&package, 1});
}

Planned Session::retryPlan() const {
    if (!m_failed) return {{}, "No set failed."};
    return this->planOf(m_failed->asked);
}

bool Session::canRetry() const {
    const auto unfit = [this](const Package& package) { return this->isUnfit(package); };
    return m_failed && std::ranges::none_of(m_failed->asked, unfit) && this->retryPlan().ok();
}

std::optional<std::size_t> Session::disabledNeed(std::size_t mod) const {
    std::vector<std::size_t> needed{mod};
    for (std::size_t next = 0; next < needed.size(); ++next) {
        for (const Need& need : m_needs[needed[next]]) {
            if (std::ranges::find(needed, need.mod) != needed.end()) continue;
            if (m_entries[need.mod].disabled) return need.mod;
            needed.push_back(need.mod);
        }
    }
    return std::nullopt;
}

std::vector<std::size_t> Session::startupOffers() const {
    // Whether the game brings a mod up by itself.
    const auto bringsUp = [this](std::size_t mod) {
        return m_entries[mod].installed || (m_mods[mod].installedByDefault && m_presence[mod] != Presence::Removed);
    };

    // The startup offers are installed as one set, so each offer is taken
    // only when the set with the ones before it is one the game brings up.
    std::vector<std::size_t> mods;
    std::vector<Package> asked;
    for (std::size_t mod = 0; mod < m_entries.size(); ++mod) {
        const Entry& entry = m_entries[mod];
        if (!entry.offer || !entry.blocked.empty()) continue;
        asked.push_back(*entry.offer);
        const Planned together = this->planOf(asked);
        const bool wanted = together.ok() && std::ranges::all_of(together.plan.changes, [&](const Change& change) {
            const std::size_t changed = change.package.mod;
            const Version& version = change.package.version;
            return bringsUp(changed) && !this->isDeclined(changed, version);
        });
        if (wanted) {
            mods.push_back(mod);
        } else {
            asked.pop_back();
        }
    }
    return mods;
}

Planned Session::startupPlan() const {
    std::vector<Package> asked;
    for (const std::size_t mod : this->startupOffers()) asked.push_back(*m_entries[mod].offer);
    return this->planOf(asked);
}

std::vector<std::pair<std::size_t, Version>> Session::decline(const Plan& plan) {
    std::vector<std::pair<std::size_t, Version>> declined;
    for (const Change& change : plan.changes) {
        const std::size_t mod = change.package.mod;
        if (mod < m_declined.size()) declined.emplace_back(mod, this->markDeclined(mod, change.package.version));
    }
    ++m_revision;
    return declined;
}

Version Session::markDeclined(std::size_t mod, const Version& version) {
    std::optional<Version>& declined = version.isFinal() ? m_declined[mod].release : m_declined[mod].beta;
    if (!declined || *declined < version) declined = version;
    return *declined;
}

bool Session::isDeclined(std::size_t mod, const Version& version) const {
    const std::optional<Version>& declined = version.isFinal() ? m_declined[mod].release : m_declined[mod].beta;
    return declined && version <= *declined;
}

void Session::expectStartupQuestion() {
    m_startupQuestion = true;
}

Session::StartupQuestion Session::startupQuestion() const {
    if (!m_startupQuestion) return StartupQuestion::None;
    if (m_check == Check::NotRun || m_check == Check::Running) return StartupQuestion::Waiting;
    // A check that failed leaves the offers of the one before it. The first
    // check has none before it.
    return this->startupOffers().empty() ? StartupQuestion::None : StartupQuestion::Due;
}

void Session::dropStartupQuestion() {
    m_startupQuestion = false;
}

bool Session::request(const Plan& plan) {
    if (plan.changes.empty() || this->busy() || m_check == Check::Running) return false;
    // What was asked for is still what may be installed: the same package at
    // the same address with the same checksum, and no beta while betas are
    // off. What it brings in is worked out again.
    const std::vector<Package> allowed = this->allowed();
    const bool published = std::ranges::all_of(plan.asked, [&](const Package& package) {
        return std::ranges::find(allowed, package) != allowed.end();
    });
    const Planned fresh = this->planOf(plan.asked);
    if (!published || !fresh.ok() || fresh.plan != plan) return false;

    this->clearFailure();
    m_set = plan;
    m_set->changes = placingOrder(plan, this->holdings());
    m_downloaded = 0;
    m_downloading.reset();
    m_withdrawn = false;
    m_withdrawnMod.reset();
    for (const Change& change : m_set->changes) {
        Entry& entry = m_entries[change.package.mod];
        entry.activity = Activity::Queued;
        entry.target = change.package;
        entry.error.clear();
    }
    ++m_revision;
    return true;
}

std::optional<Session::Download> Session::startNext() {
    if (!m_set || m_downloading || m_downloaded >= m_set->changes.size()) return std::nullopt;
    const Package& package = m_set->changes[m_downloaded].package;
    m_entries[package.mod].activity = Activity::Downloading;
    m_downloading = package.mod;
    m_buildRecord = false;
    ++m_revision;
    return Download{package.mod, package};
}

void Session::finishBuildRecord(std::optional<std::string> error) {
    if (!m_set || !m_downloading) return;
    if (m_withdrawn) {
        this->failWithdrawn();
        return;
    }
    if (error) {
        this->failDownload(*error);
        return;
    }
    m_buildRecord = true;
}

void Session::finishDownload(std::optional<std::string> error, std::vector<Need> needs) {
    if (!m_set || !m_downloading) return;
    const Package& package = m_set->changes[m_downloaded].package;
    const std::size_t mod = package.mod;

    if (m_withdrawn) {
        this->failWithdrawn();
        return;
    }
    // The record is the one thing that says where a beta was built, so no
    // download stands in for it.
    if (!error && buildRecordUrl(package) && !m_buildRecord) error = "GitHub has no record of this build.";
    // The package's own requirements are the ones Geode goes by, whatever
    // was published next to it.
    if (!error) error = unmetNeed(m_mods, this->holdings(), *m_set, mod, package.version, needs);
    if (error) {
        this->failDownload(*error);
        return;
    }
    m_downloading.reset();
    m_downloadedNeeds[mod] = std::move(needs);
    m_entries[mod].activity = Activity::Ready;
    ++m_downloaded;
    ++m_revision;
}

bool Session::readyToInstall() const {
    return m_set && !m_downloading && m_downloaded == m_set->changes.size();
}

std::vector<std::pair<std::size_t, Version>> Session::finishSet(std::optional<std::string> error) {
    std::vector<std::pair<std::size_t, Version>> declined;
    if (!m_set || m_downloading) return declined;
    if (m_withdrawn) {
        this->failWithdrawn();
        return declined;
    }
    if (error) {
        this->failSet(std::nullopt, *error, *error);
        return declined;
    }
    if (!this->readyToInstall()) return declined;

    for (const Change& change : m_set->changes) {
        const std::size_t mod = change.package.mod;
        Entry& entry = m_entries[mod];
        entry.installed = change.package.version;
        entry.restartPending = true;
        entry.activity = Activity::None;
        entry.target.reset();
        entry.error.clear();
        m_presence[mod] = Presence::Installed;
        m_needs[mod] = std::move(m_downloadedNeeds[mod]);
        // A version the player went back from is not brought up by itself
        // again.
        if (change.goesBack()) declined.emplace_back(mod, this->markDeclined(mod, *change.from));
    }
    m_set.reset();
    m_downloaded = 0;
    this->refreshOffers();
    ++m_revision;
    std::ranges::sort(declined, {}, [](const auto& pair) { return pair.first; });
    return declined;
}

bool Session::restartPending() const {
    for (const Entry& entry : m_entries) {
        if (entry.restartPending) return true;
    }
    return false;
}

std::vector<std::optional<Installed>> Session::holdings() const {
    std::vector<std::optional<Installed>> holdings(m_entries.size());
    for (std::size_t mod = 0; mod < m_entries.size(); ++mod) {
        const Entry& entry = m_entries[mod];
        if (entry.installed) holdings[mod] = Installed{*entry.installed, !entry.disabled, m_needs[mod]};
    }
    return holdings;
}

std::vector<Package> Session::allowed() const {
    std::vector<Package> allowed;
    for (const Package& package : m_packages) {
        if (m_betas || package.source == Package::Source::Release) allowed.push_back(package);
    }
    return allowed;
}

bool Session::isUnfit(const Package& package) const {
    const std::vector<Version>& unfit = m_unfit[package.mod];
    return std::ranges::find(unfit, package.version) != unfit.end();
}

std::vector<Package> Session::fitting() const {
    std::vector<Package> fitting = this->allowed();
    std::erase_if(fitting, [this](const Package& package) { return this->isUnfit(package); });
    return fitting;
}

Planned Session::planOf(std::span<const Package> asked) const {
    return planSet(m_mods, this->holdings(), this->fitting(), asked);
}

void Session::failWithdrawn() {
    const std::size_t mod = m_withdrawnMod.value_or(0);
    const std::string others = std::string(m_mods[mod].name) + " was uninstalled, so nothing was installed.";
    this->failSet(mod, "It was uninstalled while it downloaded.", others);
}

void Session::failDownload(const std::string& error) {
    const Package& package = m_set->changes[m_downloaded].package;
    const std::string others =
        std::string(m_mods[package.mod].name) + " " + package.version.toString() + " could not be installed, so nothing was.";
    this->failSet(package.mod, error, others);
}

void Session::failSet(std::optional<std::size_t> culprit, const std::string& error, const std::string& others) {
    for (const Change& change : m_set->changes) {
        Entry& entry = m_entries[change.package.mod];
        entry.activity = Activity::Failed;
        entry.error = !culprit || change.package.mod == *culprit ? error : others;
    }
    m_failed = std::move(*m_set);
    m_set.reset();
    m_downloading.reset();
    m_downloaded = 0;
    m_withdrawn = false;
    m_withdrawnMod.reset();
    ++m_revision;
}

void Session::clearFailure() {
    if (!m_failed) return;
    for (const Change& change : m_failed->changes) {
        Entry& entry = m_entries[change.package.mod];
        entry.activity = Activity::None;
        entry.target.reset();
        entry.error.clear();
    }
    m_failed.reset();
}

void Session::refreshOffers() {
    const std::vector<Package> allowed = this->allowed();

    for (std::size_t mod = 0; mod < m_entries.size(); ++mod) {
        Entry& entry = m_entries[mod];
        // With betas off and a beta installed, the way back is the newest
        // release.
        const bool leavesBeta = !m_betas && entry.installed && !entry.installed->isFinal();

        const auto offerable = [&](const Package& package) {
            return package.mod == mod && (!entry.installed || package.version > *entry.installed || leavesBeta);
        };

        const Package* newest = nullptr;
        const Package* newestUnfit = nullptr;
        for (const Package& package : allowed) {
            if (!offerable(package)) continue;
            const Package*& best = this->isUnfit(package) ? newestUnfit : newest;
            if (!best || package.version > best->version) best = &package;
        }

        entry.offer.reset();
        entry.unfit.reset();
        entry.plan = {};
        entry.blocked.clear();
        if (!newest) {
            if (newestUnfit) entry.unfit = newestUnfit->version;
            continue;
        }
        // A version that needs one that does not fit cannot be installed
        // either, so it makes way for the newest version that can.
        const auto hasSet = [&](const Package& package) { return this->planOf({&package, 1}).ok(); };
        if (!hasSet(*newest) && planSet(m_mods, this->holdings(), allowed, {newest, 1}).ok()) {
            const Package* best = nullptr;
            for (const Package& package : allowed) {
                if (!offerable(package) || this->isUnfit(package) || !hasSet(package)) continue;
                if (!best || package.version > best->version) best = &package;
            }
            if (best) newest = best;
        }
        entry.offer = *newest;

        Planned planned = this->planOf({&*entry.offer, 1});
        if (planned.ok()) {
            entry.plan = std::move(planned.plan);
        } else {
            entry.blocked = std::move(planned.problem);
        }
    }
}

} // namespace installer

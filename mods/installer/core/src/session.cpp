#include "installer/session.hpp"

namespace installer {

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
    : m_declined(mods.size()), m_unfit(mods.size()), m_presence(mods.size(), Presence::Unknown), m_hasPackage(mods.size(), false) {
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

    // The player took the mod out: a download of it that was asked for
    // before must not put it back.
    const bool had = m_hasPackage[mod];
    m_hasPackage[mod] = !gone;
    if (had && gone) {
        if (entry.activity == Activity::Queued) {
            std::erase(m_queue, mod);
            entry.activity = Activity::None;
            ++m_revision;
        } else if (entry.activity == Activity::Downloading) {
            m_withdrawn = true;
        }
    }

    if (entry.restartPending) {
        if (!installed || entry.disabled == disabled) return;
        entry.disabled = disabled;
        ++m_revision;
        return;
    }

    const std::optional<Version> version = installed ? std::optional(installed->version) : std::nullopt;
    Presence& presence = m_presence[mod];
    const Presence before = presence;
    if (version) {
        presence = Presence::Installed;
    } else if (gone && presence == Presence::Installed) {
        presence = Presence::Removed;
    }
    if (entry.installed == version && entry.disabled == disabled && presence == before) return;

    entry.installed = version;
    entry.disabled = disabled;
    this->refreshOffers();
    ++m_revision;
}

void Session::setUnfit(std::size_t mod, std::optional<Version> version) {
    if (mod >= m_unfit.size()) return;
    m_unfit[mod] = version;
    ++m_revision;
}

void Session::setDeclined(std::size_t mod, std::optional<Version> version) {
    if (mod >= m_declined.size()) return;
    m_declined[mod] = version;
    ++m_revision;
}

void Session::setAllowPrereleases(bool allow) {
    m_allowPrereleases = allow;
    this->refreshOffers();
    ++m_revision;
}

bool Session::beginCheck() {
    if (m_check == Check::Running || this->busy()) return false;
    m_check = Check::Running;
    ++m_revision;
    return true;
}

void Session::finishCheck(std::optional<std::vector<Release>> releases) {
    if (m_check != Check::Running) return;
    if (releases) {
        m_releases = std::move(*releases);
        m_check = Check::Done;
        this->refreshOffers();
    } else {
        m_check = Check::Failed;
    }
    ++m_revision;
}

std::vector<std::size_t> Session::startupOffers() const {
    std::vector<std::size_t> mods;
    for (std::size_t mod = 0; mod < m_entries.size(); ++mod) {
        const Entry& entry = m_entries[mod];
        if (!entry.offer) continue;
        if (!entry.installed && (!entry.mod->installedByDefault || m_presence[mod] == Presence::Removed)) continue;
        if (m_declined[mod] == entry.offer->version || m_unfit[mod] == entry.offer->version) continue;
        mods.push_back(mod);
    }
    return mods;
}

std::vector<std::pair<std::size_t, Version>> Session::declineStartupOffers() {
    std::vector<std::pair<std::size_t, Version>> declined;
    for (const std::size_t mod : this->startupOffers()) {
        m_declined[mod] = m_entries[mod].offer->version;
        declined.emplace_back(mod, m_entries[mod].offer->version);
    }
    ++m_revision;
    return declined;
}

void Session::expectStartupQuestion() {
    m_startupQuestion = true;
}

Session::StartupQuestion Session::startupQuestion() const {
    if (!m_startupQuestion) return StartupQuestion::None;
    switch (m_check) {
        case Check::NotRun:
        case Check::Running: return StartupQuestion::Waiting;
        case Check::Failed: return StartupQuestion::None;
        case Check::Done: break;
    }
    return this->startupOffers().empty() ? StartupQuestion::None : StartupQuestion::Due;
}

void Session::dropStartupQuestion() {
    m_startupQuestion = false;
}

bool Session::request(std::size_t mod) {
    if (mod >= m_entries.size() || m_check == Check::Running) return false;
    Entry& entry = m_entries[mod];
    if (!entry.offer) return false;
    if (entry.activity == Activity::Queued || entry.activity == Activity::Downloading) return false;
    entry.activity = Activity::Queued;
    entry.error.clear();
    m_queue.push_back(mod);
    ++m_revision;
    return true;
}

std::optional<std::size_t> Session::startNext() {
    if (m_downloading || m_queue.empty()) return std::nullopt;
    const std::size_t mod = m_queue.front();
    m_queue.pop_front();
    m_entries[mod].activity = Activity::Downloading;
    m_downloading = mod;
    m_withdrawn = false;
    ++m_revision;
    return mod;
}

void Session::finishDownload(std::optional<std::string> error) {
    if (!m_downloading) return;
    const std::size_t mod = *m_downloading;
    Entry& entry = m_entries[mod];
    m_downloading.reset();
    if (m_withdrawn) {
        m_withdrawn = false;
        if (!error) error = "It was uninstalled while it downloaded.";
    }
    if (error) {
        entry.activity = Activity::Failed;
        entry.error = std::move(*error);
    } else {
        entry.installed = entry.offer->version;
        entry.restartPending = true;
        m_presence[mod] = Presence::Installed;
        entry.activity = Activity::None;
        this->refreshOffers();
    }
    ++m_revision;
}

bool Session::restartPending() const {
    for (const Entry& entry : m_entries) {
        if (entry.restartPending) return true;
    }
    return false;
}

void Session::refreshOffers() {
    for (std::size_t mod = 0; mod < m_entries.size(); ++mod) {
        Entry& entry = m_entries[mod];
        // A download that is queued or running keeps the release it was asked
        // for.
        if (entry.activity == Activity::Queued || entry.activity == Activity::Downloading) continue;

        std::optional<Release> newest;
        for (const Release& release : m_releases) {
            if (release.mod != mod) continue;
            if (!release.version.isFinal() && !m_allowPrereleases) continue;
            if (entry.installed && release.version <= *entry.installed) continue;
            if (!newest || release.version > newest->version) newest = release;
        }

        // A failure is about the release that was tried.
        const bool sameOffer = newest && entry.offer && newest->tag == entry.offer->tag;
        if (entry.activity == Activity::Failed && !sameOffer) {
            entry.activity = Activity::None;
            entry.error.clear();
        }
        entry.offer = std::move(newest);
    }
}

} // namespace installer

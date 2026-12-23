#include "installer/session.hpp"

namespace installer {

Session::Session(std::span<const ManagedMod> mods) : m_declined(mods.size()) {
    m_entries.reserve(mods.size());
    for (const ManagedMod& mod : mods) {
        Entry entry;
        entry.mod = &mod;
        m_entries.push_back(std::move(entry));
    }
}

void Session::setInstalled(std::size_t mod, std::optional<Version> version) {
    if (mod >= m_entries.size()) return;
    m_entries[mod].installed = version;
    this->refreshOffers();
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
        if (!entry.installed && !entry.mod->installedByDefault) continue;
        if (m_declined[mod] == entry.offer->version) continue;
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
    ++m_revision;
    return mod;
}

void Session::finishDownload(std::optional<std::string> error) {
    if (!m_downloading) return;
    Entry& entry = m_entries[*m_downloading];
    m_downloading.reset();
    if (error) {
        entry.activity = Activity::Failed;
        entry.error = std::move(*error);
    } else {
        entry.installed = entry.offer->version;
        entry.restartPending = true;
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

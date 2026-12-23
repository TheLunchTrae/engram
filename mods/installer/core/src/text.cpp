#include "installer/text.hpp"

namespace installer {

std::string statusText(const Session::Entry& entry, int percent) {
    const std::string offer = entry.offer ? entry.offer->version.toString() : std::string();
    switch (entry.activity) {
        case Session::Activity::Queued: return "Waiting to download " + offer;
        case Session::Activity::Downloading: return "Downloading " + offer + " (" + std::to_string(percent) + "%)";
        case Session::Activity::Failed: return "Could not install " + offer + ". " + entry.error;
        case Session::Activity::None: break;
    }
    if (!entry.installed) return entry.offer ? "Not installed, " + offer + " available" : "Not installed";

    std::string installed = entry.installed->toString() + " installed";
    if (entry.restartPending) {
        return installed + (entry.disabled ? ". It stays disabled until you enable it." : ". Restart the game to load it.");
    }
    if (entry.disabled) installed += " (disabled)";
    return entry.offer ? installed + ", " + offer + " available" : installed;
}

std::string actionText(const Session::Entry& entry) {
    if (!entry.offer) return {};
    switch (entry.activity) {
        case Session::Activity::Queued:
        case Session::Activity::Downloading: return {};
        case Session::Activity::Failed: return "Try again";
        case Session::Activity::None: break;
    }
    return entry.installed ? "Update" : "Install";
}

std::string startupOfferText(const Session& session) {
    std::string text;
    for (const std::size_t mod : session.startupOffers()) {
        const Session::Entry& entry = session.entries()[mod];
        if (!text.empty()) text += "\n";
        text += std::string(entry.mod->name) + " " + entry.offer->version.toString();
        if (!entry.installed) {
            text += " is ready to install.";
        } else {
            text += " is available. You have " + entry.installed->toString();
            text += entry.disabled ? ", which is disabled." : ".";
        }
    }
    return text;
}

std::string requestErrorText(int status) {
    if (status < 0) return "No answer came. Check the connection.";
    if (status == 403 || status == 429) return "GitHub is limiting requests from this network. Try again later.";
    if (status == 404) return "The file was not found.";
    return "The server answered with error " + std::to_string(status) + ".";
}

} // namespace installer

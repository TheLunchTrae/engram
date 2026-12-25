#include "installer/text.hpp"

namespace installer {

namespace {

constexpr const char* kMadeForAnother = "made for another version of the game or of Geode.";
constexpr const char* kGoingBack = "An earlier version may not read everything a newer one saved.";

} // namespace

std::string unfitText() {
    return std::string("It is ") + kMadeForAnother;
}

std::string statusText(const Session& session, std::size_t mod, int percent) {
    const Session::Entry& entry = session.entries()[mod];
    const std::string target = entry.target ? entry.target->version.toString() : std::string();
    switch (entry.activity) {
        case Session::Activity::Queued: return "Waiting to download " + target;
        case Session::Activity::Downloading: return "Downloading " + target + " (" + std::to_string(percent) + "%)";
        case Session::Activity::Ready: return "Downloaded " + target + ". Waiting for the rest.";
        case Session::Activity::Failed: {
            std::string failed = "Could not install " + target + ". " + entry.error;
            // The button installs the offer then, which is another version.
            if (!session.canRetry() && entry.offer && entry.offer->version != entry.target->version) {
                failed += " " + entry.offer->version.toString() + " is available.";
            }
            return failed;
        }
        case Session::Activity::None: break;
    }
    const std::string offer = entry.offer ? entry.offer->version.toString() : std::string();
    const std::string unfit = entry.unfit ? ". " + entry.unfit->toString() + " is " + kMadeForAnother : std::string();
    if (!entry.installed) return entry.offer ? "Not installed, " + offer + " available" : "Not installed" + unfit;

    std::string installed = entry.installed->toString() + " installed";
    if (entry.restartPending) {
        if (entry.disabled) return installed + ". It stays disabled until you enable it.";
        if (const auto needed = session.disabledNeed(mod)) {
            return installed + ". Enable " + std::string(session.entries()[*needed].mod->name) + " to load it.";
        }
        return installed + ". Restart the game to load it.";
    }
    if (entry.disabled) installed += " (disabled)";
    if (!entry.offer) {
        // A beta that stays while betas are off: the mod has no release.
        const bool stays = !session.betas() && !entry.installed->isFinal();
        return stays && !entry.unfit ? installed + ". No release to go back to." : installed + unfit;
    }
    if (entry.offer->version < *entry.installed) return installed + ". Latest release: " + offer;
    return installed + ", " + offer + " available";
}

std::string actionText(const Session& session, std::size_t mod) {
    if (session.busy()) return {};
    const Session::Entry& entry = session.entries()[mod];
    if (entry.activity == Session::Activity::Failed && session.canRetry()) return "Try again";
    if (!entry.offer) return {};
    return versionActionText(session, *entry.offer);
}

std::string versionActionText(const Session& session, const Package& package) {
    const auto& installed = session.entries()[package.mod].installed;
    if (!installed) return "Install";
    return package.version < *installed ? "Go back" : "Update";
}

std::string planText(const Session& session, const Plan& plan) {
    std::string text;
    for (const Change& change : plan.changes) {
        const std::string name(session.entries()[change.package.mod].mod->name);
        const std::string to = change.package.version.toString();
        if (!text.empty()) text += "\n";
        if (!change.from) {
            text += name + " " + to + " will be installed.";
        } else if (change.goesBack()) {
            text += name + " will go back from " + change.from->toString() + " to " + to + ".";
        } else {
            text += name + " will be updated from " + change.from->toString() + " to " + to + ".";
        }
    }
    if (plan.goesBack()) text += std::string("\n") + kGoingBack;
    return text;
}

bool asksFirst(const Plan& plan) {
    return plan.changes.size() > 1 || plan.goesBack();
}

std::string startupOfferText(const Session& session) {
    const Planned planned = session.startupPlan();
    if (!planned.ok()) return {};

    std::string text;
    for (const Change& change : planned.plan.changes) {
        const Session::Entry& entry = session.entries()[change.package.mod];
        const std::string named = std::string(entry.mod->name) + " " + change.package.version.toString();
        if (!text.empty()) text += "\n";
        if (!change.from) {
            text += named + " is ready to install.";
            continue;
        }
        text += named + (change.goesBack() ? " is the version to go back to." : " is available.");
        text += " You have " + change.from->toString();
        text += entry.disabled ? ", which is disabled." : ".";
    }
    if (planned.plan.goesBack()) text += std::string("\n") + kGoingBack;
    return text;
}

std::string requestErrorText(Package::Source asked, int status) {
    if (status < 0) return "No answer came. Check the connection.";
    if (status == 403 || status == 429) {
        const char* who = asked == Package::Source::Release ? "GitHub" : "The beta site";
        return std::string(who) + " is limiting requests from this network. Try again later.";
    }
    if (status == 404) return "The file was not found.";
    return "The server answered with error " + std::to_string(status) + ".";
}

std::string buildRecordErrorText(int status) {
    if (status == 404) return "GitHub has no record of this build.";
    return requestErrorText(Package::Source::Release, status);
}

} // namespace installer

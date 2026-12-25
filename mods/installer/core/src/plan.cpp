#include "installer/plan.hpp"

#include <algorithm>

namespace installer {

namespace {

std::string named(const ManagedMod& mod, const Version& version) {
    return std::string(mod.name) + " " + version.toString();
}

// "Engram Lab v0.2.0 needs Engram v0.3.0 or later", without a period.
std::string needText(std::span<const ManagedMod> mods, std::size_t mod, const Version& version, const Need& need) {
    std::string text = named(mods[mod], version) + " needs " + std::string(mods[need.mod].name);
    if (need.requirement.atLeast) text += " " + need.requirement.atLeast->toString() + " or later";
    return text;
}

// The set while it is worked out: the package chosen for each mod, if any.
class Draft {
public:
    Draft(std::span<const std::optional<Installed>> installed, std::size_t mods) : m_installed(installed), m_chosen(mods) {}

    const std::optional<Package>& chosen(std::size_t mod) const { return m_chosen[mod]; }
    void choose(Package package) {
        const std::size_t mod = package.mod;
        m_chosen[mod] = std::move(package);
    }

    // The version the mod has once the set is installed.
    std::optional<Version> result(std::size_t mod) const {
        if (m_chosen[mod]) return m_chosen[mod]->version;
        if (m_installed[mod]) return m_installed[mod]->version;
        return std::nullopt;
    }

    bool met(const Need& need) const {
        const auto version = this->result(need.mod);
        return version && need.requirement.metBy(*version);
    }

    bool allMet(std::span<const Need> needs) const {
        return std::ranges::all_of(needs, [this](const Need& need) { return this->met(need); });
    }

private:
    std::span<const std::optional<Installed>> m_installed;
    std::vector<std::optional<Package>> m_chosen;
};

// The newest of `packages` for `mod` that `fits`.
template <class Fits>
const Package* newest(std::span<const Package> packages, std::size_t mod, Fits fits) {
    const Package* best = nullptr;
    for (const Package& package : packages) {
        if (package.mod != mod || !fits(package)) continue;
        if (!best || package.version > best->version) best = &package;
    }
    return best;
}

} // namespace

const Change* Plan::changeOf(std::size_t mod) const {
    for (const Change& change : changes) {
        if (change.package.mod == mod) return &change;
    }
    return nullptr;
}

bool Plan::goesBack() const {
    return std::ranges::any_of(changes, [](const Change& change) { return change.goesBack(); });
}

std::vector<Change> placingOrder(const Plan& plan, std::span<const std::optional<Installed>> installed) {
    // Whether `needs` hold next to `mod` at `version`, or without it.
    const auto hold = [](std::span<const Need> needs, std::size_t mod, const std::optional<Version>& version) {
        return std::ranges::all_of(needs, [&](const Need& need) {
            return need.mod != mod || (version && need.requirement.metBy(*version));
        });
    };
    // Whether `first` has to be in place before `second`: the other way
    // round, the folder holds the new `second` next to the old `first`, and
    // one of the two needs more of the other than it finds.
    const auto before = [&](const Change& first, const Change& second) {
        const std::size_t mod = first.package.mod;
        if (!hold(second.package.needs, mod, first.from)) return true;
        return mod < installed.size() && installed[mod]
            && !hold(installed[mod]->needs, second.package.mod, second.package.version);
    };

    std::vector<Change> left = plan.changes;
    std::vector<Change> ordered;
    while (!left.empty()) {
        // The first change that none of the others has to come before. Needs
        // that run in a circle have no such change, and the first is taken.
        auto next = std::ranges::find_if(left, [&](const Change& candidate) {
            return std::ranges::none_of(left, [&](const Change& other) {
                return &other != &candidate && before(other, candidate);
            });
        });
        if (next == left.end()) next = left.begin();
        ordered.push_back(std::move(*next));
        left.erase(next);
    }
    return ordered;
}

Planned planSet(
    std::span<const ManagedMod> mods,
    std::span<const std::optional<Installed>> installed,
    std::span<const Package> packages,
    std::span<const Package> asked
) {
    Planned planned;
    planned.plan.asked.assign(asked.begin(), asked.end());
    Draft draft(installed, mods.size());

    for (const Package& package : asked) {
        if (package.mod >= mods.size() || draft.chosen(package.mod)) {
            planned.problem = "Two versions of one mod were asked for.";
            return planned;
        }
        draft.choose(package);
    }

    // Each round chooses a package for one more mod, and no choice is taken
    // back, so there are at most as many rounds as mods.
    for (bool grew = true; grew;) {
        grew = false;
        for (std::size_t mod = 0; mod < mods.size() && !grew; ++mod) {
            if (const auto& package = draft.chosen(mod)) {
                // A package of the set brings in what it needs.
                for (const Need& need : package->needs) {
                    if (draft.met(need)) continue;
                    const std::string needs = needText(mods, mod, package->version, need);
                    if (const auto& other = draft.chosen(need.mod)) {
                        planned.problem = needs + ", and " + named(mods[need.mod], other->version) + " is in the same set.";
                        return planned;
                    }
                    const Package* brought = newest(packages, need.mod, [&](const Package& candidate) {
                        return need.requirement.metBy(candidate.version);
                    });
                    if (!brought) {
                        planned.problem = needs + ", and no such version is available for your game.";
                        return planned;
                    }
                    draft.choose(*brought);
                    grew = true;
                    break;
                }
            } else if (installed[mod]) {
                // An installed mod follows a mod it needs, when the set would
                // otherwise break a requirement that holds.
                const Installed& has = *installed[mod];
                for (const Need& need : has.needs) {
                    const auto& moved = draft.chosen(need.mod);
                    if (!moved || need.requirement.metBy(moved->version)) continue;
                    const bool held = installed[need.mod] && need.requirement.metBy(installed[need.mod]->version);
                    if (!held) continue;

                    const bool back = moved->version < installed[need.mod]->version;
                    const Package* follows = newest(packages, mod, [&](const Package& candidate) {
                        const bool nearer = back ? candidate.version < has.version : candidate.version > has.version;
                        return nearer && draft.allMet(candidate.needs);
                    });
                    if (!follows) {
                        const std::string name(mods[mod].name);
                        planned.problem = needText(mods, mod, has.version, need) + ", and no "
                            + (back ? "earlier" : "later") + " version of " + name + " works with "
                            + named(mods[need.mod], moved->version) + ".";
                        // Going back is the player's choice, and there is a
                        // way to make it. An update waits for the other mod.
                        if (back) planned.problem += " Uninstall " + name + " in Geode first.";
                        return planned;
                    }
                    draft.choose(*follows);
                    grew = true;
                    break;
                }
            }
        }
    }

    for (std::size_t mod = 0; mod < mods.size(); ++mod) {
        const auto& package = draft.chosen(mod);
        if (!package) continue;
        const auto from = installed[mod] ? std::optional(installed[mod]->version) : std::nullopt;
        // Asking for the version that is installed changes nothing.
        if (from == package->version) continue;
        planned.plan.changes.push_back({*package, from});
    }
    return planned;
}

std::optional<std::string> unmetNeed(
    std::span<const ManagedMod> mods,
    std::span<const std::optional<Installed>> installed,
    const Plan& plan,
    std::size_t mod,
    const Version& version,
    std::span<const Need> needs
) {
    for (const Need& need : needs) {
        std::optional<Version> result;
        if (const Change* change = plan.changeOf(need.mod)) {
            result = change->package.version;
        } else if (installed[need.mod]) {
            result = installed[need.mod]->version;
        }
        if (result && need.requirement.metBy(*result)) continue;
        return needText(mods, mod, version, need) + ".";
    }
    return std::nullopt;
}

} // namespace installer

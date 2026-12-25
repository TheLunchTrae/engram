#pragma once

#include "installer/plan.hpp"
#include "installer/session.hpp"

#include <cstddef>
#include <string>

namespace installer {

// The short English texts the installer shows.

// The line under a mod's name in the list. `percent` is how far the running
// download is, and is used only for a mod that is downloading.
std::string statusText(const Session& session, std::size_t mod, int percent);

// The caption of the mod's button in the list: the one that installs its
// offer, or that tries the set that failed again where that can help. Empty
// when the mod has nothing to install, or while a set is running.
std::string actionText(const Session& session, std::size_t mod);

// The caption of the button that installs `package` from the list of a mod's
// versions.
std::string versionActionText(const Session& session, const Package& package);

// Everything a set changes, one line for each mod, and a warning when a mod
// goes back to an earlier version. The player sees it before the set is
// installed.
std::string planText(const Session& session, const Plan& plan);

// Whether the player is asked before `plan` is installed. A set of one
// package that moves a mod forward is what the button said already. A set
// that changes more, or goes back, is shown first.
bool asksFirst(const Plan& plan);

// What the game brings up by itself: one line for each change of the set
// that installs the startup offers.
std::string startupOfferText(const Session& session);

// Why a package that is made for another Geometry Dash or Geode is not
// installed.
std::string unfitText();

// Why a request did not succeed, from the HTTP status of its answer, or from
// a negative number when no answer came. `asked` says where the request went:
// to GitHub for a release, or to the beta site.
std::string requestErrorText(Package::Source asked, int status);

// The same for the request that asks GitHub for a build record. GitHub
// answers "not found" for a repository that holds no attestation at all,
// which says what an empty list says: there is no record.
std::string buildRecordErrorText(int status);

} // namespace installer

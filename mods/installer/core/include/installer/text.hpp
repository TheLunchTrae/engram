#pragma once

#include "installer/session.hpp"

#include <string>

namespace installer {

// The short English texts the installer shows.

// The line under a mod's name in the list. `percent` is how far the running
// download is, and is used only for a mod that is downloading.
std::string statusText(const Session::Entry& entry, int percent);

// The caption of the button that installs the mod's offer. Empty when the
// mod has nothing to install, or is on its way already.
std::string actionText(const Session::Entry& entry);

// What the game brings up by itself: one line for each startup offer.
std::string startupOfferText(const Session& session);

// Why a request did not succeed, from the HTTP status of its answer, or from
// a negative number when no answer came.
std::string requestErrorText(int status);

} // namespace installer

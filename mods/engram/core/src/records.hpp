#pragma once

// Log records as JSON objects, shared by the log writer and the export.

#include "engram/cues.hpp"
#include "engram/seeds.hpp"
#include "engram/types.hpp"

#include <nlohmann/json.hpp>

namespace engram {

using Json = nlohmann::ordered_json;

Json toJson(const Attempt& attempt);
Json toJson(const Aggregate& aggregate);
Json toJson(const ImportMarker& marker);
Json toJson(const LabTiming& timing);
Json toJson(const CueTag& tag);
Json toJson(const SavedCase& saved);

} // namespace engram

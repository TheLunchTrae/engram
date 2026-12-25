#include "engram/seeds.hpp"

#include "engram/file.hpp"

#include "records.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace engram {

namespace {

constexpr int kSeedsVersion = 1;

char lower(char letter) {
    return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter - 'A' + 'a') : letter;
}

// Two names are one name whatever the case of their letters: "Left" beside
// "left" in a list would be a trap.
bool sameName(std::string_view a, std::string_view b) {
    return a.size() == b.size()
        && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) { return lower(x) == lower(y); });
}

// A name as the book keeps it: without the spaces around it, and with runs
// of spaces as one.
CaseError tidyName(std::string_view typed, std::string& name) {
    name.clear();
    for (const char letter : typed) {
        if (kCaseNameCharacters.find(letter) == std::string_view::npos) return CaseError::NameCharacter;
        if (letter == ' ' && (name.empty() || name.back() == ' ')) continue;
        name += letter;
    }
    if (!name.empty() && name.back() == ' ') name.pop_back();
    if (name.empty()) return CaseError::NameEmpty;
    if (name.size() > kMaxCaseName) return CaseError::NameTooLong;
    return CaseError::None;
}

bool isPercent(double value) {
    // Written this way around so that NaN fails too.
    return value >= 0 && value <= 100;
}

std::optional<std::uint64_t> seedField(const Json& object, const char* key) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_string()) return std::nullopt;
    return seedFromText(it->get<std::string>());
}

} // namespace

std::string_view nameOf(SeedOption option) {
    switch (option) {
        case SeedOption::Game: return "game";
        case SeedOption::Fresh: return "fresh";
        case SeedOption::Kept: return "kept";
        case SeedOption::Case: return "case";
    }
    return "game";
}

std::optional<SeedOption> seedOptionFromString(std::string_view text) {
    if (text == "game") return SeedOption::Game;
    if (text == "fresh") return SeedOption::Fresh;
    if (text == "kept") return SeedOption::Kept;
    if (text == "case") return SeedOption::Case;
    return std::nullopt;
}

// The file as this version writes it: every case is taken in, or none is. A
// case left out here would be gone from the file at the next save.
bool SeedBook::read(const std::string& content) {
    const Json root = Json::parse(content, nullptr, false);
    if (!root.is_object()) return false;
    const auto version = root.find("v");
    const auto cases = root.find("cases");
    if (version == root.end() || !version->is_number_integer() || version->get<std::int64_t>() != kSeedsVersion
        || cases == root.end() || !cases->is_array()) {
        return false;
    }
    for (const Json& entry : *cases) {
        if (!entry.is_object()) return false;
        const auto name = entry.find("name");
        const auto start = entry.find("start_pct");
        const auto seed = seedField(entry, "seed");
        if (name == entry.end() || !name->is_string() || start == entry.end() || !start->is_number() || !seed
            || addCase(name->get<std::string>(), start->get<double>(), *seed) != CaseError::None
            // A name the book would have to change was not written by it.
            || m_cases.back().name != name->get<std::string>()) {
            return false;
        }
    }

    // The option is a switch, and a switch that cannot be read is off.
    const auto option = root.find("option");
    const auto chosen = option != root.end() && option->is_string()
        ? seedOptionFromString(option->get<std::string>())
        : std::nullopt;
    switch (chosen.value_or(SeedOption::Game)) {
        case SeedOption::Game: break;
        case SeedOption::Fresh: useFresh(); break;
        case SeedOption::Kept:
            if (const auto kept = seedField(root, "kept")) keep(*kept);
            break;
        case SeedOption::Case:
            if (const auto selected = root.find("case"); selected != root.end() && selected->is_string()) {
                useCase(selected->get<std::string>());
            }
            break;
    }
    return true;
}

SeedBook SeedBook::load(const std::filesystem::path& path) {
    SeedBook book;
    const Intake intake = takeIn(path, [&](const std::string& content) { return book.read(content); });
    if (intake != Intake::Whole) book = {};
    book.m_movedAside = intake == Intake::MovedAside;
    if (intake != Intake::LeftInPlace) book.m_path = path;
    return book;
}

const SavedCase* SeedBook::find(std::string_view name) const {
    for (const SavedCase& saved : m_cases) {
        if (sameName(saved.name, name)) return &saved;
    }
    return nullptr;
}

const SavedCase* SeedBook::selectedCase() const {
    return m_option == SeedOption::Case ? find(m_selected) : nullptr;
}

void SeedBook::useGame() {
    m_option = SeedOption::Game;
    m_kept.reset();
    m_selected.clear();
}

void SeedBook::useFresh() {
    useGame();
    m_option = SeedOption::Fresh;
}

void SeedBook::keep(std::uint64_t seed) {
    useGame();
    m_option = SeedOption::Kept;
    m_kept = seed;
}

bool SeedBook::useCase(std::string_view name) {
    const SavedCase* found = find(name);
    if (!found) return false;
    // Copied first: `name` may be the selected name itself.
    std::string selected = found->name;
    useGame();
    m_option = SeedOption::Case;
    m_selected = std::move(selected);
    return true;
}

CaseError SeedBook::addCase(std::string_view name, double startPct, std::uint64_t seed) {
    std::string tidy;
    if (const CaseError error = tidyName(name, tidy); error != CaseError::None) return error;
    if (find(tidy)) return CaseError::NameTaken;
    if (m_cases.size() >= kMaxCases) return CaseError::TooMany;
    if (!isPercent(startPct)) return CaseError::BadStart;
    m_cases.push_back({std::move(tidy), startPct, seed});
    return CaseError::None;
}

bool SeedBook::removeCase(std::string_view name) {
    const SavedCase* found = find(name);
    if (!found) return false;
    if (found == selectedCase()) useGame();
    m_cases.erase(m_cases.begin() + (found - m_cases.data()));
    return true;
}

SeedPlan SeedBook::plan(
    Mode mode, double startPct, double tolerancePct, std::optional<std::uint64_t> labSeed, std::uint64_t fresh,
    bool afterFixed
) const {
    SeedPlan plan;
    if (mode != Mode::Practice) return plan;
    if (labSeed) {
        plan.source = SeedSource::Lab;
        plan.seed = labSeed;
        return plan;
    }
    switch (m_option) {
        case SeedOption::Game: break;
        case SeedOption::Fresh:
            plan.source = SeedSource::Fresh;
            plan.seed = fresh;
            break;
        case SeedOption::Kept:
            if (m_kept) {
                plan.source = SeedSource::Kept;
                plan.seed = m_kept;
            }
            break;
        case SeedOption::Case:
            if (const SavedCase* selected = selectedCase();
                selected && std::abs(selected->startPct - startPct) <= tolerancePct) {
                plan.source = SeedSource::Case;
                plan.seed = selected->seed;
                plan.caseName = selected->name;
            }
            break;
    }
    if (!plan.seed && afterFixed) plan.seed = fresh;
    return plan;
}

bool SeedBook::save() const {
    if (m_path.empty()) return false;

    Json root = Json::object();
    root["v"] = kSeedsVersion;
    root["option"] = nameOf(m_option);
    if (m_option == SeedOption::Kept && m_kept) root["kept"] = seedText(*m_kept);
    if (const SavedCase* selected = selectedCase()) root["case"] = selected->name;
    Json cases = Json::array();
    for (const SavedCase& saved : m_cases) cases.push_back(toJson(saved));
    root["cases"] = std::move(cases);
    return replaceFile(m_path, root.dump(2) + '\n');
}

Json toJson(const SavedCase& saved) {
    Json json;
    json["name"] = saved.name;
    json["start_pct"] = saved.startPct;
    json["seed"] = seedText(saved.seed);
    return json;
}

} // namespace engram

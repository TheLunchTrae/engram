#include "EngramPopup.hpp"

#include "../clock.hpp"
#include "../history.hpp"
#include "../hooks/PlayLayer.hpp"
#include "../settings.hpp"
#include "../store.hpp"
#include "../tracker.hpp"

#include <Geode/ui/Notification.hpp>
#include <Geode/ui/ScrollLayer.hpp>

#include <engram/export.hpp>
#include <engram/text.hpp>

#include <algorithm>
#include <exception>
#include <fstream>
#include <iterator>
#include <system_error>

using namespace geode::prelude;

namespace engram::gd {

namespace {

constexpr float kWidth = 440.f;
constexpr float kHeight = 290.f;
constexpr float kMargin = 12.f;
constexpr float kRowHeight = 16.f;

constexpr SchedulerMode kSchedules[] = {
    SchedulerMode::Blocked,
    SchedulerMode::Interleaved,
    SchedulerMode::BackwardChain,
    SchedulerMode::GrowingWindows,
};

// Column positions inside a row of the section list.
constexpr float kColumnIndex = 14.f;
constexpr float kColumnSpan = 30.f;
constexpr float kColumnState = 128.f;
constexpr float kColumnRolling = 236.f;
constexpr float kColumnCold = 288.f;
constexpr float kColumnAttempts = 338.f;
constexpr float kColumnLearned = 388.f;

// And of the click list, whose rows have a second line of detail.
constexpr float kClickRowHeight = 25.f;
constexpr float kColumnClick = 112.f;
constexpr float kColumnAt = 196.f;
constexpr float kColumnDeaths = 244.f;
constexpr float kColumnTypical = 304.f;
constexpr float kColumnSpread = 366.f;

// The list in the middle of the panel.
constexpr float kListWidth = kWidth - 2.f * kMargin - 4.f;
constexpr float kListLeft = kMargin + 2.f;
constexpr float kListTop = kHeight - 142.f;
constexpr float kListBottom = 42.f;
constexpr float kListHeight = kListTop - kListBottom;

Tracker* trackerFor(const LevelRef& ref) {
    auto* tracker = Tracker::active();
    return tracker && tracker->level().key == ref.key ? tracker : nullptr;
}

// A level's records read from its files.
struct StoredRecords {
    LevelLog log;
    ClickLog clicks;
    LabTimings lab;
};

// The records of a tracked level: the tracker's while the level is being
// played, the files otherwise, read into `storage`. Nothing when the attempt
// log cannot be read, which while playing means the tracker could not open
// it and is logging nothing.
std::optional<LevelRecords> currentRecords(const LevelRef& ref, std::optional<StoredRecords>& storage) {
    if (auto* tracker = trackerFor(ref)) {
        if (!tracker->tracking()) return std::nullopt;
        return tracker->records();
    }
    auto log = readLogFile(logPath(ref));
    if (!log) {
        log::error("Could not read the attempt log of level {}", ref.key);
        return std::nullopt;
    }
    storage.emplace();
    storage->log = std::move(*log);
    // Without its click log a level has no click statistics; the rest of the
    // panel does not depend on them.
    if (auto clicks = readClickLogFile(clickLogPath(ref))) {
        storage->clicks = std::move(*clicks);
    } else {
        log::error("Could not read the click log of level {}", ref.key);
    }
    storage->lab = LabTimings::load(labTimingsPath(ref));
    return LevelRecords{storage->log, storage->clicks, storage->lab.all()};
}

// Click statistics are part of practice: while a level is being played in
// normal mode the panel does not offer them.
bool clicksOffered() {
    auto* layer = PlayLayer::get();
    return !layer || layer->m_isPracticeMode || layer->m_isTestMode;
}

void warnNotSaved() {
    Notification::create(
        "This choice could not be saved and lasts until the game closes", NotificationIcon::Warning
    )->show();
}

CCLabelBMFont* label(const std::string& text, const char* font, float scale, float maxWidth = 0.f) {
    auto* node = CCLabelBMFont::create(text.c_str(), font);
    if (maxWidth > 0.f) {
        node->limitLabelWidth(maxWidth, scale, 0.1f);
    } else {
        node->setScale(scale);
    }
    return node;
}

CCScale9Sprite* darkPanel(CCSize size, GLubyte opacity) {
    // Drawn at double size and scaled down, which keeps the corners small.
    auto* sprite = CCScale9Sprite::create("square02b_001.png");
    sprite->setColor({0, 0, 0});
    sprite->setOpacity(opacity);
    sprite->setContentSize({size.width * 2.f, size.height * 2.f});
    sprite->setScale(0.5f);
    return sprite;
}

ccColor3B colorOf(Mastery mastery) {
    switch (mastery) {
        case Mastery::Acquiring: return {255, 170, 70};
        case Mastery::Review: return {255, 235, 100};
        case Mastery::Maintenance: return {120, 255, 140};
        case Mastery::New: break;
    }
    return {200, 200, 200};
}

std::string tallyText(const Tally& tally) {
    return tally.total > 0 ? fmt::format("{}/{}", tally.passes, tally.total) : std::string("-");
}

ButtonSprite* buttonSprite(const char* caption, bool enabled) {
    return ButtonSprite::create(
        caption, 92, true, "bigFont.fnt", enabled ? "GJ_button_01.png" : "GJ_button_04.png", 26.f, 0.45f
    );
}

} // namespace

EngramPopup* EngramPopup::create(GJGameLevel* level, std::function<void()> onTrackingChanged) {
    auto* popup = new EngramPopup();
    if (popup->init(level, std::move(onTrackingChanged))) {
        popup->autorelease();
        return popup;
    }
    delete popup;
    return nullptr;
}

bool EngramPopup::init(GJGameLevel* level, std::function<void()> onTrackingChanged) {
    if (!level || !Popup::init(kWidth, kHeight)) return false;
    m_level = level;
    m_onTrackingChanged = std::move(onTrackingChanged);
    m_ref = describeLevel(level);
    this->setID("engram-popup"_spr);
    this->setTitle("Engram");
    this->rebuild();
    return true;
}

void EngramPopup::place(CCNode* node, CCPoint at) {
    node->setPosition(at);
    m_mainLayer->addChild(node);
    m_built.emplace_back(node);
}

void EngramPopup::placeItem(CCNode* item, CCPoint at) {
    item->setPosition(at);
    m_buttonMenu->addChild(item);
    m_built.emplace_back(item);
}

void EngramPopup::rebuildLater() {
    Loader::get()->queueInMainThread([self = Ref(this)] { self->rebuild(); });
}

void EngramPopup::rebuild() {
    for (auto& node : m_built) node->removeFromParent();
    m_built.clear();

    const bool tracked = isTracked(m_ref);
    const float rowY = kHeight - 46.f;

    auto* toggle = CCMenuItemExt::createTogglerWithStandardSprites(0.65f, [this, tracked](CCMenuItemToggler*) {
        this->onToggleTracking(!tracked);
    });
    toggle->toggle(tracked);
    toggle->setID("tracking-toggle"_spr);
    this->placeItem(toggle, {kMargin + 16.f, rowY});

    auto* toggleLabel = label("Track this level", "bigFont.fnt", 0.35f, 130.f);
    toggleLabel->setAnchorPoint({0.f, 0.5f});
    this->place(toggleLabel, {kMargin + 34.f, rowY});

    std::optional<StoredRecords> storage;
    if (!tracked) {
        this->buildNote(
            "Tracking is off for this level.\nEngram logs nothing and shows nothing while you play it."
        );
    } else if (const auto records = currentRecords(m_ref, storage)) {
        this->buildOn(*records, trackerFor(m_ref));
    } else {
        this->buildNote(
            "Engram could not open its log for this level, so nothing is being logged.\n"
            "Turn tracking off and on to try again. The Geode log has the details."
        );
    }
    // The panel is up to date now; the label, which no spawn refreshes while
    // the game is paused, follows it.
    refreshPracticeLabel();
}

void EngramPopup::buildNote(const char* text) {
    auto* note = CCLabelBMFont::create(text, "chatFont.fnt", kWidth - 60.f, kCCTextAlignmentCenter);
    note->setScale(0.7f);
    note->setColor({200, 200, 200});
    this->place(note, {kWidth / 2.f, kHeight / 2.f - 10.f});
}

void EngramPopup::buildOn(const LevelRecords& records, Tracker* tracker) {
    const LevelLog& log = records.log;
    const Guidance guidance = tracker
        ? tracker->guidance()
        : computeGuidance(records, m_ref, loggedLevelLength(log));
    const Analysis& analysis = guidance.analysis;
    const Recommendation& next = guidance.recommendation;
    const float rowY = kHeight - 46.f;

    // Switches the list between sections and clicks, beside the title.
    const bool showClicks = m_showClicks && clicksOffered();
    if (clicksOffered()) {
        auto* sprite = ButtonSprite::create(
            showClicks ? "Sections" : "Clicks", 56, true, "bigFont.fnt", "GJ_button_04.png", 22.f, 0.4f
        );
        auto* item = CCMenuItemExt::createSpriteExtra(sprite, [this, showClicks](CCMenuItemSpriteExtra*) {
            m_showClicks = !showClicks;
            this->rebuildLater();
        });
        item->setID("list-switch"_spr);
        this->placeItem(item, {kWidth - kMargin - 34.f, kHeight - 20.f});
    }

    // Schedule selector, to the right of the tracking switch.
    auto* caption = label("Schedule", "chatFont.fnt", 0.6f);
    caption->setAnchorPoint({1.f, 0.5f});
    caption->setColor({200, 200, 200});
    this->place(caption, {kWidth - 208.f, rowY});

    for (const int step : {-1, 1}) {
        auto* arrow = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
        arrow->setScale(0.45f);
        arrow->setFlipX(step > 0);
        auto* item = CCMenuItemExt::createSpriteExtra(arrow, [this, step](CCMenuItemSpriteExtra*) {
            this->onCycleSchedule(step);
        });
        item->setID(step < 0 ? "previous-schedule"_spr : "next-schedule"_spr);
        this->placeItem(item, {step < 0 ? kWidth - 194.f : kWidth - kMargin - 10.f, rowY});
    }
    this->place(
        label(schedulerLabel(guidance.mode), "bigFont.fnt", 0.35f, 150.f), {kWidth - 108.f, rowY}
    );

    // What to practise next.
    this->place(darkPanel({kWidth - 2.f * kMargin, 42.f}, 80), {kWidth / 2.f, kHeight - 86.f});
    const bool analysed = !analysis.sections.empty();
    auto* headlineLabel = label(
        analysed ? headline(analysis, next) : std::string("The log could not be analysed."),
        "goldFont.fnt", 0.5f, kWidth - 44.f
    );
    this->place(headlineLabel, {kWidth / 2.f, kHeight - 78.f});
    auto* reason = label(
        analysed ? next.reason : std::string("See the Geode log for details."),
        "chatFont.fnt", 0.6f, kWidth - 44.f
    );
    this->place(reason, {kWidth / 2.f, kHeight - 95.f});

    // One line of totals. Flagged attempts are named so that a detector
    // gone wrong does not hide attempts without anyone noticing.
    int live = 0;
    int flagged = 0;
    std::int64_t imported = 0;
    for (const auto& attempt : log.attempts) {
        if (attempt.imported()) {
            ++imported;
        } else {
            ++live;
            if (attempt.flagged()) ++flagged;
        }
    }
    for (const auto& aggregate : log.aggregates) imported += aggregate.count;

    std::string totals = fmt::format(
        "{} {}    {} {}", analysis.anchors.size(), analysis.anchors.size() == 1 ? "anchor" : "anchors",
        live, live == 1 ? "attempt" : "attempts"
    );
    if (flagged > 0) {
        totals += fmt::format(
            "    {} flagged{}", flagged, guidance.config.countFlagged ? "" : " (not counted)"
        );
    }
    if (imported > 0) totals += fmt::format("    {} imported {}", imported, imported == 1 ? "run" : "runs");
    // Attempts the log refused since it was opened. They are in no statistic.
    const int lost = tracker ? tracker->lostAttempts() : 0;
    if (lost > 0) totals += fmt::format("    {} not saved", lost);
    auto* totalsLabel = label(totals, "chatFont.fnt", 0.55f, kWidth - 30.f);
    totalsLabel->setColor(lost > 0 ? ccColor3B{255, 130, 130} : ccColor3B{200, 200, 200});
    this->place(totalsLabel, {kWidth / 2.f, kHeight - 118.f});

    if (showClicks) {
        this->buildClickList(guidance);
    } else {
        this->buildSectionList(guidance);
    }

    // Actions.
    const float buttonY = 22.f;
    const float first = kMargin + 50.f;
    const float step = (kWidth - 2.f * first) / 3.f;

    const bool canImport = !log.hasImport();
    auto* importItem = CCMenuItemExt::createSpriteExtra(
        buttonSprite(canImport ? "Import history" : "History imported", canImport),
        [this](CCMenuItemSpriteExtra*) { this->onImport(); }
    );
    importItem->setEnabled(canImport);
    importItem->setID("import-button"_spr);
    this->placeItem(importItem, {first, buttonY});

    auto* exportLevelItem = CCMenuItemExt::createSpriteExtra(
        buttonSprite("Export level", true), [this](CCMenuItemSpriteExtra*) { this->onExport(false); }
    );
    exportLevelItem->setID("export-level-button"_spr);
    this->placeItem(exportLevelItem, {first + step, buttonY});

    const bool hasSession = live > 0 || tracker;
    auto* exportSessionItem = CCMenuItemExt::createSpriteExtra(
        buttonSprite("Export session", hasSession), [this](CCMenuItemSpriteExtra*) { this->onExport(true); }
    );
    exportSessionItem->setEnabled(hasSession);
    exportSessionItem->setID("export-session-button"_spr);
    this->placeItem(exportSessionItem, {first + 2.f * step, buttonY});

    auto* folderItem = CCMenuItemExt::createSpriteExtra(
        buttonSprite("Open folder", true),
        [](CCMenuItemSpriteExtra*) { file::openFolder(Mod::get()->getSaveDir()); }
    );
    folderItem->setID("open-folder-button"_spr);
    this->placeItem(folderItem, {first + 3.f * step, buttonY});
}

void EngramPopup::buildSectionList(const Guidance& guidance) {
    const Analysis& analysis = guidance.analysis;
    const Recommendation& next = guidance.recommendation;
    const CCPoint listCentre = {kWidth / 2.f, kListBottom + kListHeight / 2.f};

    const auto header = [&](const std::string& text, float x, bool centred) {
        auto* node = label(text, "chatFont.fnt", 0.5f);
        node->setAnchorPoint({centred ? 0.5f : 0.f, 0.5f});
        node->setColor({160, 200, 255});
        this->place(node, {kListLeft + x, kListTop + 8.f});
    };
    header("#", kColumnIndex, true);
    header("Section", kColumnSpan, false);
    header("State", kColumnState, false);
    header(fmt::format("Last {}", guidance.config.warmWindow), kColumnRolling, true);
    header("Cold", kColumnCold, true);
    header("Attempts", kColumnAttempts, true);
    header("Learned in", kColumnLearned, true);

    this->place(darkPanel({kListWidth + 4.f, kListHeight + 4.f}, 60), listCentre);
    auto* scroll = ScrollLayer::create({kListWidth, kListHeight});
    scroll->setID("section-list"_spr);
    const int count = analysis.sectionCount();
    const float contentHeight = std::max(kListHeight, static_cast<float>(count) * kRowHeight);
    scroll->m_contentLayer->setContentSize({kListWidth, contentHeight});

    for (int i = 0; i < count; ++i) {
        const SpanStats& section = analysis.sections[static_cast<std::size_t>(i)];
        const float y = contentHeight - static_cast<float>(i + 1) * kRowHeight;
        const bool recommended = i >= next.startAnchor && i < next.endBoundary;
        if (recommended || i % 2 == 1) {
            auto* stripe = CCLayerColor::create(
                recommended ? ccColor4B{255, 255, 255, 45} : ccColor4B{0, 0, 0, 40}, kListWidth, kRowHeight
            );
            stripe->setPosition({0.f, y});
            scroll->m_contentLayer->addChild(stripe);
        }

        const auto cell = [&](const std::string& text, float x, bool centred, ccColor3B color) {
            auto* node = label(text, "chatFont.fnt", 0.55f);
            node->setAnchorPoint({centred ? 0.5f : 0.f, 0.5f});
            node->setColor(color);
            node->setPosition({x, y + kRowHeight / 2.f});
            scroll->m_contentLayer->addChild(node);
        };
        const ccColor3B white = {255, 255, 255};
        cell(fmt::format("{}", i + 1), kColumnIndex, true, white);
        cell(formatPct(section.fromPct) + " - " + formatPct(section.toPct), kColumnSpan, false, white);
        cell(std::string(masteryLabel(section.mastery)), kColumnState, false, colorOf(section.mastery));
        cell(tallyText(section.rolling), kColumnRolling, true, white);
        cell(tallyText(section.cold), kColumnCold, true, white);
        cell(
            section.imported.total > 0
                ? fmt::format("{} +{}", section.all.total, section.imported.total)
                : fmt::format("{}", section.all.total),
            kColumnAttempts, true, white
        );
        cell(
            section.attemptsToCriterion ? fmt::format("{}", *section.attemptsToCriterion) : std::string("-"),
            kColumnLearned, true, white
        );
    }
    scroll->scrollToTop();
    this->place(scroll, listCentre);
}

void EngramPopup::buildClickList(const Guidance& guidance) {
    const ClickAnalysis& clicks = guidance.clicks;
    const CCPoint listCentre = {kWidth / 2.f, kListBottom + kListHeight / 2.f};

    const auto header = [&](const std::string& text, float x, bool centred) {
        auto* node = label(text, "chatFont.fnt", 0.5f);
        node->setAnchorPoint({centred ? 0.5f : 0.f, 0.5f});
        node->setColor({160, 200, 255});
        this->place(node, {kListLeft + x, kListTop + 8.f});
    };
    header("#", kColumnIndex, true);
    header("Section", kColumnSpan, false);
    header("Click", kColumnClick, false);
    header("At", kColumnAt, true);
    header("Deaths", kColumnDeaths, true);
    header("Typical", kColumnTypical, true);
    header("Spread", kColumnSpread, true);

    this->place(darkPanel({kListWidth + 4.f, kListHeight + 4.f}, 60), listCentre);

    // What the sections without statistics are waiting for.
    int ready = 0;
    int waiting = 0;
    int unreadable = 0;
    for (const SectionClicks& section : clicks.sections) {
        switch (section.state) {
            case ClickState::Ready: ++ready; break;
            case ClickState::TooFewPasses: ++waiting; break;
            case ClickState::Backwards:
            case ClickState::NoPattern: ++unreadable; break;
        }
    }
    std::string footnote;
    if (waiting > 0) {
        footnote = fmt::format(
            "{} of {} sections have fewer than {} passes with logged clicks.", waiting, clicks.sections.size(),
            guidance.config.clickMinPasses
        );
    }
    if (unreadable > 0) {
        if (!footnote.empty()) footnote += " ";
        footnote += fmt::format(
            "{} {} no click pattern to measure.", unreadable, unreadable == 1 ? "section has" : "sections have"
        );
    }

    if (clicks.ranked.empty()) {
        std::string text = ready > 0
            ? "No death is put down to a click yet."
            : "Click statistics show once a section has enough passes with logged clicks.";
        if (!footnote.empty()) text += "\n" + footnote;
        auto* note = CCLabelBMFont::create(text.c_str(), "chatFont.fnt", kListWidth - 40.f, kCCTextAlignmentCenter);
        note->setScale(0.6f);
        note->setColor({200, 200, 200});
        this->place(note, listCentre);
        return;
    }

    auto* scroll = ScrollLayer::create({kListWidth, kListHeight});
    scroll->setID("click-list"_spr);
    const auto rows = clicks.ranked.size();
    const float footnoteHeight = footnote.empty() ? 0.f : kRowHeight;
    const float contentHeight =
        std::max(kListHeight, static_cast<float>(rows) * kClickRowHeight + footnoteHeight);
    scroll->m_contentLayer->setContentSize({kListWidth, contentHeight});

    const ccColor3B white = {255, 255, 255};
    const ccColor3B grey = {190, 190, 190};
    const ccColor3B killerColor = {255, 150, 110};
    for (std::size_t row = 0; row < rows; ++row) {
        const ClickRef& ref = clicks.ranked[row];
        const SectionClicks& section = clicks.sections[static_cast<std::size_t>(ref.section)];
        const ClickPattern& pattern = section.patterns[static_cast<std::size_t>(ref.pattern)];
        const ClickStat& click = pattern.clicks[static_cast<std::size_t>(ref.click)];
        const float y = contentHeight - static_cast<float>(row + 1) * kClickRowHeight;

        if (click.killer || row % 2 == 1) {
            auto* stripe = CCLayerColor::create(
                click.killer ? ccColor4B{255, 120, 80, 40} : ccColor4B{0, 0, 0, 40}, kListWidth, kClickRowHeight
            );
            stripe->setPosition({0.f, y});
            scroll->m_contentLayer->addChild(stripe);
        }

        const float top = y + kClickRowHeight - 8.f;
        const auto cell = [&](const std::string& text, float x, bool centred, ccColor3B color, float width = 0.f) {
            auto* node = label(text, "chatFont.fnt", 0.55f, width);
            node->setAnchorPoint({centred ? 0.5f : 0.f, 0.5f});
            node->setColor(color);
            node->setPosition({x, top});
            scroll->m_contentLayer->addChild(node);
        };
        cell(fmt::format("{}", row + 1), kColumnIndex, true, white);
        cell(formatPct(section.fromPct) + " - " + formatPct(section.toPct), kColumnSpan, false, white, 78.f);
        cell(
            fmt::format("{}. {}", ref.click + 1, clickName(click.kind)), kColumnClick, false,
            click.killer ? killerColor : white, 62.f
        );
        cell(formatPct(click.pct), kColumnAt, true, white);
        cell(
            fmt::format("{} ({:.0f}%)", click.deaths.total(), click.deathShare * 100.0), kColumnDeaths, true, white
        );
        cell(formatOffset(click.biasX(), click.speed), kColumnTypical, true, white, 62.f);
        cell(formatSpan(click.spreadX, click.speed), kColumnSpread, true, white, 50.f);

        // The second line: what the deaths were, and what else is known.
        std::string detail = deathBreakdown(click.deaths);
        detail += "    survived within " + formatSpan(click.highX - click.lowX, click.speed);
        if (click.killer) detail += "    killer click";
        for (const ClickChain& chain : pattern.chains) {
            if (ref.click < chain.first || ref.click > chain.last) continue;
            detail += fmt::format("    chain of clicks {} to {}", chain.first + 1, chain.last + 1);
        }
        for (const Cue& cue : guidance.cues) {
            if (ref.pattern == 0 && cue.section == ref.section && cue.fromLab && cue.kind == click.kind
                && cue.x >= click.lowX - 30.0 && cue.x <= click.highX + 30.0) {
                detail += "    cue from the lab";
                break;
            }
        }
        if (ref.pattern > 0) detail += fmt::format("    pattern {}", ref.pattern + 1);
        auto* detailLabel = label(detail, "chatFont.fnt", 0.45f, kListWidth - kColumnSpan - 8.f);
        detailLabel->setAnchorPoint({0.f, 0.5f});
        detailLabel->setColor(grey);
        detailLabel->setPosition({kColumnSpan, y + 6.f});
        scroll->m_contentLayer->addChild(detailLabel);
    }
    if (!footnote.empty()) {
        auto* note = label(footnote, "chatFont.fnt", 0.5f, kListWidth - 16.f);
        note->setColor(grey);
        note->setPosition({kListWidth / 2.f, contentHeight - static_cast<float>(rows) * kClickRowHeight - 8.f});
        scroll->m_contentLayer->addChild(note);
    }
    scroll->scrollToTop();
    this->place(scroll, listCentre);
}

void EngramPopup::onToggleTracking(bool on) {
    if (!setTracked(m_ref, on)) warnNotSaved();
    // If the tracker cannot open the log, the rebuilt panel says so.
    if (auto* tracker = trackerFor(m_ref)) tracker->setTracking(on);
    if (m_onTrackingChanged) m_onTrackingChanged();
    this->rebuildLater();
}

void EngramPopup::onCycleSchedule(int step) {
    const SchedulerMode current = schedulerFor(m_ref);
    const int count = static_cast<int>(std::size(kSchedules));
    int index = 0;
    for (int i = 0; i < count; ++i) {
        if (kSchedules[i] == current) index = i;
    }
    if (!setSchedule(m_ref, kSchedules[(index + step + count) % count])) warnNotSaved();
    this->rebuildLater();
}

void EngramPopup::onImport() {
    std::optional<StoredRecords> storage;
    const auto records = currentRecords(m_ref, storage);
    const HistorySource history = findHistory(m_level, records ? records->log : LevelLog{});
    const std::string body = history.source == Source::DeathTracker
        ? "Import this level's history from <cy>Death Tracker</c>?\n"
          "Runs it stored with a time become attempts. The rest are kept as totals.\n"
          "This can be done <cr>once</c> per level."
        : "Import this level's death counts from <cy>Geometry Dash</c>?\n"
          "They have no times, so they are kept as totals.\n"
          "This can be done <cr>once</c> per level.";
    createQuickPopup(
        "Import history", body, "Cancel", "Import",
        [self = Ref(this)](FLAlertLayer*, bool confirmed) {
            if (!confirmed) return;
            const std::string message = importHistory(self->m_level, self->m_ref);
            FLAlertLayer::create("Import history", message, "OK")->show();
            self->rebuildLater();
        }
    );
}

void EngramPopup::onExport(bool sessionOnly) {
    std::optional<StoredRecords> storage;
    const auto records = currentRecords(m_ref, storage);
    if (!records) {
        Notification::create("The log could not be read", NotificationIcon::Error)->show();
        return;
    }
    const LevelLog* log = &records->log;
    auto* tracker = trackerFor(m_ref);

    // The session being played, or the latest one in the log.
    std::string session;
    if (sessionOnly) {
        if (tracker) {
            session = tracker->session();
        } else {
            for (auto it = log->attempts.rbegin(); it != log->attempts.rend(); ++it) {
                if (!it->imported()) {
                    session = it->session;
                    break;
                }
            }
        }
        if (session.empty()) {
            Notification::create("There is no session to export yet", NotificationIcon::Info)->show();
            return;
        }
    }

    const auto now = nowMs();
    ExportInfo info;
    info.levelKey = m_ref.key;
    info.levelName = m_ref.name;
    info.levelId = m_ref.id;
    info.generatedAtMs = now;
    info.modVersion = Mod::get()->getVersion().toNonVString();
    info.schedulerMode = schedulerFor(m_ref);

    const std::optional<double> length = tracker && tracker->levelLength()
        ? tracker->levelLength()
        : loggedLevelLength(*log);
    // The session ID comes from the log, which may have been edited: the
    // core keeps it out of the file name unless it is plain.
    const std::string name = sessionOnly
        ? sessionExportName(session, fileStamp(now))
        : fmt::format("level-{}.json", fileStamp(now));
    bool written = false;
    try {
        const Config config = readConfig(length);
        const std::string json = sessionOnly
            ? exportSession(*records, config, info, session)
            : exportLevel(*records, config, info);

        const auto directory = exportDirectory(m_ref);
        std::error_code error;
        std::filesystem::create_directories(directory, error);
        std::ofstream out(directory / name, std::ios::binary | std::ios::trunc);
        out << json;
        out.flush();
        written = static_cast<bool>(out);
    } catch (const std::exception& error) {
        log::error("Export failed: {}", error.what());
    }
    if (!written) {
        Notification::create("The export could not be written", NotificationIcon::Error)->show();
        return;
    }
    Notification::create(fmt::format("Saved exports/{}/{}", m_ref.key, name), NotificationIcon::Success)->show();
}

} // namespace engram::gd

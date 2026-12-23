#include "EngramPopup.hpp"

#include "../clock.hpp"
#include "../history.hpp"
#include "../paths.hpp"
#include "../settings.hpp"
#include "../store.hpp"
#include "../tracker.hpp"

#include <Geode/ui/BasedButtonSprite.hpp>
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

Tracker* trackerFor(const LevelRef& ref) {
    auto* tracker = Tracker::active();
    return tracker && tracker->level().key == ref.key ? tracker : nullptr;
}

// The log to show: the one in memory while the level is being played and
// tracked, the file otherwise.
const LevelLog& currentLog(const LevelRef& ref, LevelLog& storage) {
    if (auto* tracker = trackerFor(ref); tracker && tracker->tracking()) return tracker->log();
    storage = readLogFile(logPath(ref));
    return storage;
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

EngramPopup* EngramPopup::create(GJGameLevel* level) {
    auto* popup = new EngramPopup();
    if (popup->init(level)) {
        popup->autorelease();
        return popup;
    }
    delete popup;
    return nullptr;
}

bool EngramPopup::init(GJGameLevel* level) {
    if (!level || !Popup::init(kWidth, kHeight)) return false;
    m_level = level;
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

    if (tracked) {
        this->buildOn();
    } else {
        this->buildOff();
    }
}

void EngramPopup::buildOff() {
    auto* note = CCLabelBMFont::create(
        "Tracking is off for this level.\nEngram logs nothing and shows nothing while you play it.",
        "chatFont.fnt", kWidth - 60.f, kCCTextAlignmentCenter
    );
    note->setScale(0.7f);
    note->setColor({200, 200, 200});
    this->place(note, {kWidth / 2.f, kHeight / 2.f - 10.f});
}

void EngramPopup::buildOn() {
    LevelLog storage;
    const LevelLog& log = currentLog(m_ref, storage);
    auto* tracker = trackerFor(m_ref);
    const Guidance guidance = tracker && tracker->tracking()
        ? tracker->guidance()
        : computeGuidance(log, m_ref, loggedLevelLength(log));
    const Analysis& analysis = guidance.analysis;
    const Recommendation& next = guidance.recommendation;
    const float rowY = kHeight - 46.f;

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
    auto* totalsLabel = label(totals, "chatFont.fnt", 0.55f, kWidth - 30.f);
    totalsLabel->setColor({200, 200, 200});
    this->place(totalsLabel, {kWidth / 2.f, kHeight - 118.f});

    // Section list.
    const float listWidth = kWidth - 2.f * kMargin - 4.f;
    const float listLeft = kMargin + 2.f;
    const float listTop = kHeight - 142.f;
    const float listBottom = 42.f;
    const float listHeight = listTop - listBottom;
    const CCPoint listCentre = {kWidth / 2.f, listBottom + listHeight / 2.f};

    const auto header = [&](const std::string& text, float x, bool centred) {
        auto* node = label(text, "chatFont.fnt", 0.5f);
        node->setAnchorPoint({centred ? 0.5f : 0.f, 0.5f});
        node->setColor({160, 200, 255});
        this->place(node, {listLeft + x, listTop + 8.f});
    };
    header("#", kColumnIndex, true);
    header("Section", kColumnSpan, false);
    header("State", kColumnState, false);
    header(fmt::format("Last {}", guidance.config.warmWindow), kColumnRolling, true);
    header("Cold", kColumnCold, true);
    header("Attempts", kColumnAttempts, true);
    header("Learned in", kColumnLearned, true);

    this->place(darkPanel({listWidth + 4.f, listHeight + 4.f}, 60), listCentre);
    auto* scroll = ScrollLayer::create({listWidth, listHeight});
    scroll->setID("section-list"_spr);
    const int count = analysis.sectionCount();
    const float contentHeight = std::max(listHeight, static_cast<float>(count) * kRowHeight);
    scroll->m_contentLayer->setContentSize({listWidth, contentHeight});

    for (int i = 0; i < count; ++i) {
        const SpanStats& section = analysis.sections[static_cast<std::size_t>(i)];
        const float y = contentHeight - static_cast<float>(i + 1) * kRowHeight;
        const bool recommended = i >= next.startAnchor && i < next.endBoundary;
        if (recommended || i % 2 == 1) {
            auto* stripe = CCLayerColor::create(
                recommended ? ccColor4B{255, 255, 255, 45} : ccColor4B{0, 0, 0, 40}, listWidth, kRowHeight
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
        cell(std::string(nameOf(section.mastery)), kColumnState, false, colorOf(section.mastery));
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

    const bool hasSession = live > 0 || (tracker && tracker->tracking());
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

void EngramPopup::onToggleTracking(bool on) {
    setTracked(m_ref, on);
    if (auto* tracker = trackerFor(m_ref)) {
        if (tracker->setTracking(on) != on) {
            Notification::create("Engram could not open its log for this level", NotificationIcon::Error)->show();
        }
    }
    this->rebuildLater();
}

void EngramPopup::onCycleSchedule(int step) {
    const SchedulerMode current = schedulerFor(m_ref);
    const int count = static_cast<int>(std::size(kSchedules));
    int index = 0;
    for (int i = 0; i < count; ++i) {
        if (kSchedules[i] == current) index = i;
    }
    setSchedule(m_ref, kSchedules[(index + step + count) % count]);
    if (auto* tracker = trackerFor(m_ref)) tracker->invalidate();
    this->rebuildLater();
}

void EngramPopup::onImport() {
    const HistorySource history = findHistory(m_level);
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
            const ImportReport report = importHistory(self->m_level, self->m_ref);
            FLAlertLayer::create("Import history", report.message, "OK")->show();
            self->rebuildLater();
        }
    );
}

void EngramPopup::onExport(bool sessionOnly) {
    LevelLog storage;
    const LevelLog& log = currentLog(m_ref, storage);
    auto* tracker = trackerFor(m_ref);

    // The session being played, or the latest one in the log.
    std::string session;
    if (sessionOnly) {
        if (tracker && tracker->tracking()) {
            session = tracker->session();
        } else {
            for (auto it = log.attempts.rbegin(); it != log.attempts.rend(); ++it) {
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
        : loggedLevelLength(log);
    std::string json;
    try {
        const Config config = readConfig(length);
        json = sessionOnly ? exportSession(log, config, info, session) : exportLevel(log, config, info);
    } catch (const std::exception& error) {
        log::error("Export failed: {}", error.what());
        Notification::create("The export could not be built", NotificationIcon::Error)->show();
        return;
    }

    const auto directory = exportDirectory(m_ref);
    const std::string name = sessionOnly
        ? fmt::format("session-{}.json", session)
        : fmt::format("level-{}.json", fileStamp(now));
    std::error_code error;
    std::filesystem::create_directories(directory, error);
    std::ofstream out(directory / name, std::ios::binary | std::ios::trunc);
    out << json;
    out.flush();
    if (!out) {
        Notification::create("The export could not be written", NotificationIcon::Error)->show();
        return;
    }
    Notification::create(fmt::format("Saved exports/{}/{}", m_ref.key, name), NotificationIcon::Success)->show();
}

CCMenuItemSpriteExtra* createEngramButton(GJGameLevel* level) {
    const bool tracked = isTracked(describeLevel(level));
    auto* sprite = CircleButtonSprite::create(
        CCLabelBMFont::create("E", "bigFont.fnt"),
        tracked ? CircleBaseColor::Green : CircleBaseColor::Gray, CircleBaseSize::Medium
    );
    sprite->setScale(0.8f);
    auto* button = CCMenuItemExt::createSpriteExtra(
        sprite, [level = Ref(level)](CCMenuItemSpriteExtra*) {
            if (auto* popup = EngramPopup::create(level)) popup->show();
        }
    );
    button->setID("engram-button"_spr);
    return button;
}

} // namespace engram::gd

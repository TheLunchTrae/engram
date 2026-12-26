#include "LabPopup.hpp"

#include "../lab.hpp"

#include <engram/text.hpp>
#include <lab/text.hpp>

#include <algorithm>
#include <cctype>
#include <utility>

using namespace geode::prelude;

namespace engram::lab::gd {

namespace {

constexpr float kWidth = 420.f;
constexpr float kHeight = 270.f;
constexpr float kMargin = 14.f;

constexpr float kListWidth = kWidth - 2.f * kMargin - 4.f;
constexpr float kListTop = kHeight - 96.f;
constexpr float kListBottom = 44.f;
constexpr float kListHeight = kListTop - kListBottom;
constexpr float kRowHeight = 27.f;
constexpr float kNoteScale = 0.45f;
constexpr float kButtonY = 22.f;

constexpr const char* kHowToTag =
    "Say what you time each click by. A tag changes what the lab assumes about a click until your own timing "
    "is measured.";

constexpr const char* kHowTo =
    "Arm the lab and respawn. Play the part you want to test without dying, pause after it, and choose what "
    "to sweep. The lab replays your run with clicks moved a step at a time, and by less with Click Between "
    "Frames, and notes which replays survive.";

CCLabelBMFont* label(const std::string& text, const char* font, float scale, float maxWidth = 0.f) {
    auto* node = CCLabelBMFont::create(text.c_str(), font);
    if (maxWidth > 0.f) {
        node->limitLabelWidth(maxWidth, scale, 0.1f);
    } else {
        node->setScale(scale);
    }
    return node;
}

// Cocos measures a line at the label's scale, so `width` is the one on screen.
CCLabelBMFont* paragraph(
    const std::string& text, float width, float scale, CCTextAlignment alignment = kCCTextAlignmentCenter
) {
    auto* node = CCLabelBMFont::create(text.c_str(), "chatFont.fnt", width, alignment);
    node->setScale(scale);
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

ButtonSprite* buttonSprite(const char* caption) {
    return ButtonSprite::create(caption, 88, true, "bigFont.fnt", "GJ_button_01.png", 24.f, 0.45f);
}

const ClickPattern* patternAt(const SectionClicks& section, const Which& which) {
    const auto& patterns = which.established ? section.patterns : section.otherPatterns;
    const auto index = static_cast<std::size_t>(std::max(0, which.pattern));
    return index < patterns.size() ? &patterns[index] : nullptr;
}

CueSense nextSense(CueSense sense) {
    switch (sense) {
        case CueSense::Unset: return CueSense::Visual;
        case CueSense::Visual: return CueSense::Audio;
        case CueSense::Audio: return CueSense::None;
        case CueSense::None: return CueSense::Unset;
    }
    return CueSense::Unset;
}

} // namespace

LabPopup* LabPopup::create() {
    auto* popup = new LabPopup();
    if (popup->setUp()) {
        popup->autorelease();
        return popup;
    }
    delete popup;
    return nullptr;
}

bool LabPopup::setUp() {
    if (!Popup::init(kWidth, kHeight)) return false;
    this->setID("lab-popup"_spr);
    this->setTitle("Engram Lab");
    this->rebuild();
    return true;
}

void LabPopup::place(CCNode* node, CCPoint at) {
    node->setPosition(at);
    m_mainLayer->addChild(node);
    m_built.emplace_back(node);
}

void LabPopup::placeItem(CCMenuItem* item, CCPoint at) {
    item->setPosition(at);
    m_buttonMenu->addChild(item);
    m_built.emplace_back(item);
}

void LabPopup::rebuildLater() {
    Loader::get()->queueInMainThread([self = Ref(this)] { self->rebuild(); });
}

void LabPopup::resumeLater() {
    Loader::get()->queueInMainThread([self = Ref(this)] {
        // The pause menu is looked up now and never kept.
        auto* scene = CCDirector::get()->getRunningScene();
        auto* pause = scene ? scene->getChildByType<PauseLayer>(0) : nullptr;
        self->onClose(nullptr);
        if (pause) pause->onResume(nullptr);
    });
}

void LabPopup::onStart(Scope scope) {
    Lab* lab = Lab::active();
    if (!lab) return;
    m_message = lab->start(scope);
    if (m_message.empty()) {
        this->resumeLater();
    } else {
        this->rebuildLater();
    }
}

void LabPopup::button(const char* caption, const char* id, float x, std::function<void()> action) {
    auto* item = CCMenuItemExt::createSpriteExtra(
        buttonSprite(caption), [action = std::move(action)](CCMenuItemSpriteExtra*) { action(); }
    );
    item->setID(id);
    this->placeItem(item, {x, kButtonY});
}

void LabPopup::arrow(bool forward, const char* id, float x, std::function<void()> action) {
    auto* sprite = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
    sprite->setScale(0.5f);
    sprite->setFlipX(forward);
    auto* item = CCMenuItemExt::createSpriteExtra(sprite, [action = std::move(action)](CCMenuItemSpriteExtra*) {
        action();
    });
    item->setID(id);
    this->placeItem(item, {x, kButtonY});
}

void LabPopup::head(const std::string& line, const std::string& note) {
    this->place(darkPanel({kWidth - 2.f * kMargin, 50.f}, 80), {kWidth / 2.f, kHeight - 64.f});
    this->place(label(line, "goldFont.fnt", 0.5f, kWidth - 44.f), {kWidth / 2.f, kHeight - 48.f});
    if (!note.empty()) this->place(paragraph(note, kWidth - 48.f, 0.55f), {kWidth / 2.f, kHeight - 71.f});
}

void LabPopup::list(const std::vector<Row>& rows, const std::string& empty) {
    const CCPoint listCenter = {kWidth / 2.f, kListBottom + kListHeight / 2.f};
    this->place(darkPanel({kListWidth + 4.f, kListHeight + 4.f}, 60), listCenter);
    if (rows.empty()) {
        auto* text = paragraph(empty, kListWidth - 30.f, 0.6f);
        text->setColor({200, 200, 200});
        this->place(text, listCenter);
        return;
    }

    // A row is as tall as its two lines and its note, which wraps over as
    // many lines as it needs.
    std::vector<CCLabelBMFont*> notes(rows.size(), nullptr);
    std::vector<float> heights(rows.size(), kRowHeight);
    float rowsHeight = 0.f;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (!rows[i].note.empty()) {
            notes[i] = paragraph(rows[i].note, kListWidth - 16.f, kNoteScale, kCCTextAlignmentLeft);
            heights[i] += notes[i]->getContentSize().height * kNoteScale + 3.f;
        }
        rowsHeight += heights[i];
    }

    auto* scroll = ScrollLayer::create({kListWidth, kListHeight});
    scroll->setID("lab-list"_spr);
    const float contentHeight = std::max(kListHeight, rowsHeight);
    scroll->m_contentLayer->setContentSize({kListWidth, contentHeight});
    float selectedY = -1.f;
    float y = contentHeight;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const Row& row = rows[i];
        const float rowHeight = heights[i];
        y -= rowHeight;
        if (row.selected) selectedY = y;
        if (row.selected || i % 2 == 1) {
            auto* stripe = CCLayerColor::create(
                row.selected ? ccColor4B{255, 255, 255, 45} : ccColor4B{0, 0, 0, 40}, kListWidth, rowHeight
            );
            stripe->setPosition({0.f, y});
            scroll->m_contentLayer->addChild(stripe);
        }
        auto* title = label(row.title, "chatFont.fnt", 0.6f, kListWidth - 16.f);
        title->setAnchorPoint({0.f, 0.5f});
        title->setPosition({8.f, y + rowHeight - 8.f});
        scroll->m_contentLayer->addChild(title);
        auto* detail = label(row.detail, "chatFont.fnt", 0.5f, kListWidth - 16.f);
        detail->setAnchorPoint({0.f, 0.5f});
        detail->setColor({190, 190, 190});
        detail->setPosition({8.f, y + rowHeight - 20.f});
        scroll->m_contentLayer->addChild(detail);
        if (auto* note = notes[i]) {
            note->setAnchorPoint({0.f, 1.f});
            note->setColor({150, 200, 255});
            note->setPosition({8.f, y + rowHeight - 26.f});
            scroll->m_contentLayer->addChild(note);
        }
    }
    scroll->scrollToTop();
    if (selectedY >= 0.f) {
        // The content layer's y is how far its bottom is below the list's.
        // The selected row's bottom goes no lower than the list's own.
        const float top = kListHeight - contentHeight;
        scroll->m_contentLayer->setPositionY(std::clamp(-selectedY, top, 0.f));
    }
    this->place(scroll, listCenter);
}

const Comparison* LabPopup::shown() const {
    return m_comparison < m_board.comparisons.size() ? &m_board.comparisons[m_comparison] : nullptr;
}

const SectionClicks* LabPopup::shownSection() const {
    const Comparison* comparison = this->shown();
    if (!comparison) return nullptr;
    for (const SectionClicks& section : m_board.analysis.sections) {
        if (section.section == comparison->section) return &section;
    }
    return nullptr;
}

std::vector<LabPopup::ShownClick> LabPopup::shownClicks() const {
    std::vector<ShownClick> clicks;
    const Comparison* comparison = this->shown();
    const SectionClicks* section = this->shownSection();
    if (!comparison || !section || comparison->duels.empty()) return clicks;
    const auto add = [&](const Side& side) {
        const ClickPattern* pattern = patternAt(*section, side.which);
        if (!pattern) return;
        for (const ClickRating& rating : side.clicks) clicks.push_back({pattern, side.which, rating});
    };
    // The leading pattern against the pattern that decides, then every
    // other pattern against the leading one.
    add(comparison->duels.front().of(comparison->leading));
    for (const Duel& duel : comparison->duels) add(duel.against(comparison->leading));
    return clicks;
}

void LabPopup::refreshBoard() {
    Lab* lab = Lab::active();
    m_board = lab ? lab->comparePatterns(m_caseName) : PatternBoard{};
    if (m_comparison >= m_board.comparisons.size()) m_comparison = 0;
    m_click = 0;
}

void LabPopup::nextCase() {
    std::size_t next = 0;
    for (std::size_t i = 0; i < m_board.cases.size(); ++i) {
        if (m_board.cases[i].name == m_caseName) next = i + 1;
    }
    m_caseName = next < m_board.cases.size() ? m_board.cases[next].name : "";
    m_comparison = 0;
    this->refreshBoard();
}

void LabPopup::cycleCue() {
    Lab* lab = Lab::active();
    const SectionClicks* section = this->shownSection();
    const std::vector<ShownClick> clicks = this->shownClicks();
    if (!lab || !section || m_click >= clicks.size()) return;
    const ShownClick& chosen = clicks[m_click];
    const auto place = static_cast<std::size_t>(std::max(0, chosen.rating.click));
    if (place >= chosen.pattern->clicks.size()) return;
    // The board is compared again with the tag. Its click statistics stay
    // as they are, and its comparisons are replaced.
    const Which which = chosen.which;
    const int tagged = chosen.rating.click;
    m_message =
        lab->tagCue(m_board, section->fromPct, chosen.pattern->clicks, tagged, nextSense(chosen.rating.cue));
    // The tag can change the order of the patterns, and the tagged click
    // stays the selected one. With three patterns or more it can also
    // change which clicks the leading pattern shares with the pattern it is
    // shown against. The selection goes to the first row when the tagged
    // click is among those.
    const std::vector<ShownClick> after = this->shownClicks();
    m_click = 0;
    for (std::size_t i = 0; i < after.size(); ++i) {
        if (after[i].which == which && after[i].rating.click == tagged) m_click = i;
    }
}

void LabPopup::rebuild() {
    for (auto& node : m_built) node->removeFromParent();
    m_built.clear();

    // The panel is opened from the pause menu in practice mode. Should the
    // level have left practice mode or gone away under it, it says nothing.
    Lab* lab = Lab::active();
    if (!lab || !lab->inPractice()) {
        this->place(paragraph("The lab works in practice mode.", kWidth - 60.f, 0.7f), {kWidth / 2.f, kHeight / 2.f});
        return;
    }

    // Switches between the sweeps and the patterns, beside the title.
    const bool sweeps = m_view == View::Sweeps;
    auto* sprite = ButtonSprite::create(
        sweeps ? "Patterns" : "Sweeps", 56, true, "bigFont.fnt", "GJ_button_04.png", 22.f, 0.4f
    );
    auto* viewSwitch = CCMenuItemExt::createSpriteExtra(sprite, [this, sweeps](CCMenuItemSpriteExtra*) {
        m_message.clear();
        m_view = sweeps ? View::Patterns : View::Sweeps;
        if (sweeps) this->refreshBoard();
        this->rebuildLater();
    });
    viewSwitch->setID("view-switch"_spr);
    this->placeItem(viewSwitch, {kWidth - kMargin - 34.f, kHeight - 20.f});

    switch (m_view) {
        case View::Sweeps: this->buildSweeps(*lab); break;
        case View::Patterns: this->buildPatterns(); break;
        case View::Clicks: this->buildClicks(); break;
    }
}

void LabPopup::buildSweeps(Lab& lab) {
    const Session& session = lab.session();
    const Progress progress = session.progress();

    std::string note = m_message;
    if (note.empty()) note = std::string(noticeText(progress.notice, progress.timing));
    this->head(stateText(progress), note);

    // What the sweeps found, or how to get there.
    std::vector<Row> rows;
    for (const Finding& finding : session.findings()) {
        for (FindingText& text : describe(session.recording(), finding)) {
            rows.push_back({std::move(text.title), std::move(text.detail), "", false});
        }
    }
    this->list(rows, kHowTo);

    const auto toggle = [this] {
        m_message.clear();
        if (Lab* current = Lab::active()) m_message = current->toggle();
        this->rebuildLater();
    };
    switch (progress.state) {
        case State::Disarmed:
            this->button("Arm", "arm-button"_spr, kWidth / 2.f, toggle);
            break;
        case State::Armed:
            this->button("Disarm", "arm-button"_spr, kWidth / 2.f - 130.f, toggle);
            this->button("Sweep flagged clicks", "sweep-flagged-button"_spr, kWidth / 2.f, [this] {
                this->onStart(Scope::Flagged);
            });
            this->button("Sweep every click", "sweep-every-button"_spr, kWidth / 2.f + 130.f, [this] {
                this->onStart(Scope::Every);
            });
            break;
        case State::Verifying:
        case State::Sweeping:
            this->button("Disarm", "arm-button"_spr, kWidth / 2.f - 70.f, toggle);
            this->button("Stop", "stop-button"_spr, kWidth / 2.f + 70.f, [this] {
                m_message.clear();
                if (Lab* current = Lab::active()) current->stopPlayback();
                this->rebuildLater();
            });
            break;
    }
}

void LabPopup::buildPatterns() {
    const Comparison* comparison = this->shown();
    const SectionClicks* section = this->shownSection();

    // Which attempts the patterns are from. A level with no saved case has
    // nothing to choose from.
    const std::string of = m_board.ofCase ? "Case " + m_board.ofCase->name + ", " : "";
    if (!m_board.cases.empty()) {
        const std::string caption = m_board.ofCase ? "Case: " + m_board.ofCase->name : "All cases";
        this->button(caption.c_str(), "case-button"_spr, kWidth / 2.f - 100.f, [this] {
            m_message.clear();
            this->nextCase();
            this->rebuildLater();
        });
    }
    if (m_board.ofCase && m_board.ofCase->name != m_board.caseInUse) {
        this->button("Use case", "use-case-button"_spr, kWidth / 2.f + 100.f, [this] {
            Lab* current = Lab::active();
            if (!current || !m_board.ofCase) return;
            m_message = current->useCase(*m_board.ofCase);
            this->refreshBoard();
            this->rebuildLater();
        });
    }

    if (!comparison || !section || comparison->duels.empty()) {
        this->head(m_board.ofCase ? "Case " + m_board.ofCase->name : "Click patterns", m_message);
        this->list({}, m_board.message);
        return;
    }

    const Duel& deciding = comparison->duels.front();
    const std::string where = of + formatPct(section->fromPct) + " to " + formatPct(section->toPct) + ": ";
    // Without a recommendation the verdict names no pattern, so the reason
    // names the one it speaks of.
    std::string note = m_message;
    if (note.empty()) note = comparison->recommends() ? reasonText(deciding) : standingText(deciding);
    this->head(where + verdictText(*comparison), note);

    // The leading pattern, then each other pattern with where it stands
    // against the leading one and what would settle it.
    std::vector<Row> rows;
    const auto add = [&](const Side& side, std::string note) {
        const ClickPattern* pattern = patternAt(*section, side.which);
        if (!pattern) return;
        SideText text = describe(*pattern, side);
        rows.push_back({std::move(text.title), std::move(text.parts), std::move(note), false});
    };
    add(deciding.of(comparison->leading), "");
    for (const Duel& duel : comparison->duels) {
        std::string note = &duel == &deciding ? "" : standingText(duel);
        if (const std::string settle = settleText(duel); !settle.empty()) note += (note.empty() ? "" : " ") + settle;
        add(duel.against(comparison->leading), std::move(note));
    }
    this->list(rows, m_board.message);

    const std::size_t count = m_board.comparisons.size();
    if (count > 1) {
        const auto step = [this, count](std::size_t by) {
            m_message.clear();
            m_comparison = (m_comparison + by) % count;
            m_click = 0;
            this->rebuildLater();
        };
        this->arrow(false, "previous-section"_spr, 36.f, [step, count] { step(count - 1); });
        this->arrow(true, "next-section"_spr, kWidth - 36.f, [step] { step(1); });
    }
    this->button("Cue tags", "cue-tags-button"_spr, kWidth / 2.f, [this] {
        m_message.clear();
        m_view = View::Clicks;
        m_click = 0;
        this->rebuildLater();
    });
}

void LabPopup::buildClicks() {
    const SectionClicks* section = this->shownSection();
    const std::vector<ShownClick> clicks = this->shownClicks();
    const std::string where =
        section ? formatPct(section->fromPct) + " to " + formatPct(section->toPct) + ": cue tags" : "Cue tags";
    this->head(where, m_message.empty() ? kHowToTag : m_message);

    std::vector<Row> rows;
    for (std::size_t i = 0; i < clicks.size(); ++i) {
        const ShownClick& click = clicks[i];
        const auto place = static_cast<std::size_t>(std::max(0, click.rating.click));
        const bool beat = m_board.beat && place < click.pattern->clicks.size()
            && onBeat(*m_board.beat, click.pattern->clicks[place].songMs);
        ClickText text = describe(*click.pattern, click.rating, beat);
        std::string name = patternName(click.which);
        if (!name.empty()) name[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(name[0])));
        rows.push_back({name + ", " + text.title, std::move(text.detail), "", i == m_click});
    }
    this->list(rows, "These patterns have no click that the others do not have.");

    const std::size_t count = clicks.size();
    this->button("Back", "back-button"_spr, count > 0 ? kWidth / 2.f - 70.f : kWidth / 2.f, [this] {
        m_message.clear();
        m_view = View::Patterns;
        this->rebuildLater();
    });
    if (count == 0) return;
    const auto step = [this, count](std::size_t by) {
        m_message.clear();
        m_click = (m_click + by) % count;
        this->rebuildLater();
    };
    this->arrow(false, "previous-click"_spr, 36.f, [step, count] { step(count - 1); });
    this->arrow(true, "next-click"_spr, kWidth - 36.f, [step] { step(1); });
    const std::string caption = "Cue: " + std::string(cueName(clicks[std::min(m_click, count - 1)].rating.cue));
    this->button(caption.c_str(), "cue-button"_spr, kWidth / 2.f + 70.f, [this] {
        this->cycleCue();
        this->rebuildLater();
    });
}

} // namespace engram::lab::gd

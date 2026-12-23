#include "LabPopup.hpp"

#include "../lab.hpp"

#include <lab/text.hpp>

#include <algorithm>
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

constexpr const char* kHowTo =
    "Arm the lab and respawn. Play the part you want to test without dying, pause after it, and choose what "
    "to sweep. The lab replays your run with clicks moved a step at a time and notes which replays survive.";

CCLabelBMFont* label(const std::string& text, const char* font, float scale, float maxWidth = 0.f) {
    auto* node = CCLabelBMFont::create(text.c_str(), font);
    if (maxWidth > 0.f) {
        node->limitLabelWidth(maxWidth, scale, 0.1f);
    } else {
        node->setScale(scale);
    }
    return node;
}

CCLabelBMFont* paragraph(const std::string& text, float width, float scale) {
    auto* node = CCLabelBMFont::create(text.c_str(), "chatFont.fnt", width / scale, kCCTextAlignmentCenter);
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
    const Session& session = lab->session();
    const Progress progress = session.progress();

    this->place(darkPanel({kWidth - 2.f * kMargin, 50.f}, 80), {kWidth / 2.f, kHeight - 64.f});
    this->place(label(stateText(progress), "goldFont.fnt", 0.5f, kWidth - 44.f), {kWidth / 2.f, kHeight - 48.f});
    std::string note = m_message;
    if (note.empty()) note = std::string(noticeText(progress.notice));
    if (!note.empty()) {
        this->place(paragraph(note, kWidth - 48.f, 0.55f), {kWidth / 2.f, kHeight - 71.f});
    }

    // What the sweeps found, or how to get there.
    const CCPoint listCentre = {kWidth / 2.f, kListBottom + kListHeight / 2.f};
    this->place(darkPanel({kListWidth + 4.f, kListHeight + 4.f}, 60), listCentre);
    std::vector<FindingText> lines;
    for (const Finding& finding : session.findings()) {
        auto found = describe(session.recording(), finding);
        lines.insert(lines.end(), std::make_move_iterator(found.begin()), std::make_move_iterator(found.end()));
    }
    if (lines.empty()) {
        auto* howTo = paragraph(kHowTo, kListWidth - 30.f, 0.6f);
        howTo->setColor({200, 200, 200});
        this->place(howTo, listCentre);
    } else {
        auto* scroll = ScrollLayer::create({kListWidth, kListHeight});
        scroll->setID("finding-list"_spr);
        const float contentHeight = std::max(kListHeight, static_cast<float>(lines.size()) * kRowHeight);
        scroll->m_contentLayer->setContentSize({kListWidth, contentHeight});
        for (std::size_t row = 0; row < lines.size(); ++row) {
            const float y = contentHeight - static_cast<float>(row + 1) * kRowHeight;
            if (row % 2 == 1) {
                auto* stripe = CCLayerColor::create({0, 0, 0, 40}, kListWidth, kRowHeight);
                stripe->setPosition({0.f, y});
                scroll->m_contentLayer->addChild(stripe);
            }
            auto* title = label(lines[row].title, "chatFont.fnt", 0.6f, kListWidth - 16.f);
            title->setAnchorPoint({0.f, 0.5f});
            title->setPosition({8.f, y + kRowHeight - 8.f});
            scroll->m_contentLayer->addChild(title);
            auto* detail = label(lines[row].detail, "chatFont.fnt", 0.5f, kListWidth - 16.f);
            detail->setAnchorPoint({0.f, 0.5f});
            detail->setColor({190, 190, 190});
            detail->setPosition({8.f, y + 7.f});
            scroll->m_contentLayer->addChild(detail);
        }
        scroll->scrollToTop();
        this->place(scroll, listCentre);
    }

    // Actions.
    const float buttonY = 22.f;
    const auto button = [&](const char* caption, const char* id, float x, std::function<void()> action) {
        auto* item = CCMenuItemExt::createSpriteExtra(
            buttonSprite(caption), [action = std::move(action)](CCMenuItemSpriteExtra*) { action(); }
        );
        item->setID(id);
        this->placeItem(item, {x, buttonY});
    };
    const auto toggle = [this] {
        m_message.clear();
        if (Lab* current = Lab::active()) current->toggle();
        this->rebuildLater();
    };
    switch (progress.state) {
        case State::Disarmed:
            button("Arm", "arm-button"_spr, kWidth / 2.f, toggle);
            break;
        case State::Armed:
            button("Disarm", "arm-button"_spr, kWidth / 2.f - 130.f, toggle);
            button("Sweep flagged clicks", "sweep-flagged-button"_spr, kWidth / 2.f, [this] {
                this->onStart(Scope::Flagged);
            });
            button("Sweep every click", "sweep-every-button"_spr, kWidth / 2.f + 130.f, [this] {
                this->onStart(Scope::Every);
            });
            break;
        case State::Verifying:
        case State::Sweeping:
            button("Disarm", "arm-button"_spr, kWidth / 2.f - 70.f, toggle);
            button("Stop", "stop-button"_spr, kWidth / 2.f + 70.f, [this] {
                m_message.clear();
                if (Lab* current = Lab::active()) current->stopPlayback();
                this->rebuildLater();
            });
            break;
    }
}

} // namespace engram::lab::gd

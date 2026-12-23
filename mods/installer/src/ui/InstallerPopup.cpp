#include "InstallerPopup.hpp"

#include "../Installer.hpp"

#include <Geode/utils/general.hpp>

#include <installer/text.hpp>

using namespace geode::prelude;

namespace installer::gd {

namespace {

constexpr float kWidth = 400.f;
constexpr float kMargin = 14.f;
constexpr float kRowHeight = 46.f;
constexpr float kHeaderHeight = 44.f;
constexpr float kFooterHeight = 62.f;
constexpr float kButtonColumn = 84.f;

float heightFor(std::size_t rows) {
    return kHeaderHeight + static_cast<float>(rows) * kRowHeight + kFooterHeight;
}

CCLabelBMFont* label(const std::string& text, const char* font, float scale, float maxWidth) {
    auto* node = CCLabelBMFont::create(text.c_str(), font);
    node->limitLabelWidth(maxWidth, scale, 0.1f);
    return node;
}

CCScale9Sprite* darkPanel(CCSize size) {
    // Drawn at double size and scaled down, which keeps the corners small.
    auto* sprite = CCScale9Sprite::create("square02b_001.png");
    sprite->setColor({0, 0, 0});
    sprite->setOpacity(70);
    sprite->setContentSize({size.width * 2.f, size.height * 2.f});
    sprite->setScale(0.5f);
    return sprite;
}

ButtonSprite* buttonSprite(const char* caption, const char* texture = "GJ_button_01.png") {
    return ButtonSprite::create(caption, 70, true, "bigFont.fnt", texture, 24.f, 0.4f);
}

} // namespace

InstallerPopup* InstallerPopup::create() {
    auto* popup = new InstallerPopup();
    if (popup->setUp()) {
        popup->autorelease();
        return popup;
    }
    delete popup;
    return nullptr;
}

bool InstallerPopup::setUp() {
    auto& installer = Installer::get();
    if (!Popup::init(kWidth, heightFor(installer.session().entries().size()))) return false;
    this->setID("installer-popup"_spr);
    this->setTitle("Engram Installer");

    installer.dropStartupOffer();
    if (installer.session().check() == Session::Check::NotRun) installer.check();

    this->rebuild();
    this->schedule(schedule_selector(InstallerPopup::onTick), 0.1f);
    return true;
}

void InstallerPopup::place(CCNode* node, CCPoint at) {
    node->setPosition(at);
    m_mainLayer->addChild(node);
    m_built.emplace_back(node);
}

void InstallerPopup::placeItem(CCNode* item, CCPoint at) {
    item->setPosition(at);
    m_buttonMenu->addChild(item);
    m_built.emplace_back(item);
}

void InstallerPopup::onTick(float) {
    auto& installer = Installer::get();
    if (installer.session().revision() == m_shownRevision && installer.downloadPercent() == m_shownPercent) return;
    this->rebuild();
}

void InstallerPopup::rebuild() {
    for (auto& node : m_built) node->removeFromParent();
    m_built.clear();

    auto& installer = Installer::get();
    const Session& session = installer.session();
    m_shownRevision = session.revision();
    m_shownPercent = installer.downloadPercent();

    const auto entries = session.entries();
    const float height = heightFor(entries.size());
    const float rowWidth = kWidth - 2.f * kMargin;
    const float textWidth = rowWidth - kButtonColumn - 16.f;

    for (std::size_t mod = 0; mod < entries.size(); ++mod) {
        const Session::Entry& entry = entries[mod];
        const float y = height - kHeaderHeight - (static_cast<float>(mod) + 0.5f) * kRowHeight;

        this->place(darkPanel({rowWidth, kRowHeight - 4.f}), {kWidth / 2.f, y});

        auto* name = label(std::string(entry.mod->name), "bigFont.fnt", 0.45f, textWidth);
        name->setAnchorPoint({0.f, 0.5f});
        this->place(name, {kMargin + 8.f, y + 9.f});

        auto* status = label(statusText(entry, m_shownPercent), "chatFont.fnt", 0.6f, textWidth);
        status->setAnchorPoint({0.f, 0.5f});
        status->setColor(entry.activity == Session::Activity::Failed ? ccColor3B{255, 150, 130} : ccColor3B{210, 210, 210});
        this->place(status, {kMargin + 8.f, y - 10.f});

        const std::string action = actionText(entry);
        if (action.empty()) continue;
        auto* item = CCMenuItemExt::createSpriteExtra(buttonSprite(action.c_str()), [mod](CCMenuItemSpriteExtra*) {
            Installer::get().install(mod);
        });
        item->setID(fmt::format("install-{}"_spr, entry.mod->slug));
        this->placeItem(item, {kWidth - kMargin - kButtonColumn / 2.f - 4.f, y});
    }

    std::string note;
    switch (session.check()) {
        case Session::Check::NotRun: break;
        case Session::Check::Running: note = "Checking for new versions..."; break;
        case Session::Check::Failed: note = "Could not check for new versions. " + installer.checkError(); break;
        case Session::Check::Done:
            if (session.restartPending() && !session.busy()) note = "Restart the game to load what was installed.";
            break;
    }
    if (!note.empty()) {
        auto* noteLabel = label(note, "chatFont.fnt", 0.6f, rowWidth);
        noteLabel->setColor({210, 210, 210});
        this->place(noteLabel, {kWidth / 2.f, 48.f});
    }

    const bool canCheck = session.check() != Session::Check::Running && !session.busy();
    const bool canRestart = session.restartPending() && !session.busy();

    auto* checkItem = CCMenuItemExt::createSpriteExtra(
        buttonSprite("Check again", canCheck ? "GJ_button_01.png" : "GJ_button_04.png"),
        [](CCMenuItemSpriteExtra*) { Installer::get().check(); }
    );
    checkItem->setEnabled(canCheck);
    checkItem->setID("check-again"_spr);
    this->placeItem(checkItem, {canRestart ? kWidth / 2.f - 54.f : kWidth / 2.f, 24.f});

    if (canRestart) {
        auto* restartItem = CCMenuItemExt::createSpriteExtra(
            buttonSprite("Restart", "GJ_button_02.png"), [](CCMenuItemSpriteExtra*) { game::restart(true); }
        );
        restartItem->setID("restart"_spr);
        this->placeItem(restartItem, {kWidth / 2.f + 54.f, 24.f});
    }
}

} // namespace installer::gd

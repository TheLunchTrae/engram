#include "InstallerPopup.hpp"

#include "../Installer.hpp"
#include "VersionsPopup.hpp"
#include "Widgets.hpp"

#include <Geode/ui/GeodeUI.hpp>
#include <Geode/utils/general.hpp>

#include <installer/text.hpp>

using namespace geode::prelude;

namespace installer::gd {

namespace {

constexpr float kWidth = 420.f;
constexpr float kMargin = 14.f;
constexpr float kRowHeight = 54.f;
constexpr float kHeaderHeight = 44.f;
constexpr float kFooterHeight = 62.f;
constexpr float kButtonColumn = 84.f;
constexpr float kInfoColumn = 26.f;
constexpr float kRowWidth = kWidth - 2.f * kMargin;
// The name shares its line with the buttons. The status line below has the
// whole row.
constexpr float kNameWidth = kRowWidth - 2.f * kButtonColumn - kInfoColumn - 16.f;
constexpr float kStatusWidth = kRowWidth - 16.f;

float heightFor(std::size_t rows) {
    return kHeaderHeight + static_cast<float>(rows) * kRowHeight + kFooterHeight;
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
    installer.readGeode();
    if (installer.session().check() == Session::Check::NotRun) installer.check();

    this->rebuild();
    this->schedule(schedule_selector(InstallerPopup::onTick), 0.1f);
    this->schedule(schedule_selector(InstallerPopup::onGeodeTick), 0.5f);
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
    const Session& session = installer.session();
    if (session.revision() != m_shownRevision) {
        this->rebuild();
        return;
    }
    // Only the progress moved: the buttons stay, so that a click on one is
    // not lost to a rebuild.
    const int percent = installer.downloadPercent();
    const auto downloading = session.downloading();
    if (percent == m_shownPercent || !downloading || !m_progressLabel) return;
    m_shownPercent = percent;
    m_progressLabel->setString(statusText(session, *downloading, percent).c_str());
    m_progressLabel->limitLabelWidth(kStatusWidth, kStatusScale, 0.1f);
}

void InstallerPopup::onGeodeTick(float) {
    Installer::get().readGeode();
}

void InstallerPopup::rebuild() {
    for (auto& node : m_built) node->removeFromParent();
    m_built.clear();
    m_progressLabel = nullptr;

    auto& installer = Installer::get();
    const Session& session = installer.session();
    m_shownRevision = session.revision();
    m_shownPercent = installer.downloadPercent();

    const auto entries = session.entries();
    const float height = heightFor(entries.size());
    bool anyInGeode = false;

    for (std::size_t mod = 0; mod < entries.size(); ++mod) {
        const Session::Entry& entry = entries[mod];
        const float y = height - kHeaderHeight - (static_cast<float>(mod) + 0.5f) * kRowHeight;
        const float buttonY = y + 9.f;

        this->place(darkPanel({kRowWidth, kRowHeight - 4.f}), {kWidth / 2.f, y});

        auto* name = label(std::string(entry.mod->name), "bigFont.fnt", 0.45f, kNameWidth);
        name->setAnchorPoint({0.f, 0.5f});
        this->place(name, {kMargin + 8.f, buttonY});

        auto* status = label(statusText(session, mod, m_shownPercent), "chatFont.fnt", kStatusScale, kStatusWidth);
        status->setAnchorPoint({0.f, 0.5f});
        status->setColor(entry.activity == Session::Activity::Failed ? kFailedColor : kStatusColor);
        this->place(status, {kMargin + 8.f, y - 15.f});
        if (entry.activity == Session::Activity::Downloading) m_progressLabel = status;

        // Geode's own page for the mod, where the player disables, enables
        // or uninstalls it.
        const std::string id(entry.mod->id);
        float right = kWidth - kMargin - 4.f;
        if (Loader::get()->getInstalledMod(id)) {
            anyInGeode = true;
            auto* icon = CCSprite::createWithSpriteFrameName("GJ_infoIcon_001.png");
            icon->setScale(0.7f);
            auto* info = CCMenuItemExt::createSpriteExtra(icon, [id](CCMenuItemSpriteExtra*) {
                if (auto* found = Loader::get()->getInstalledMod(id)) geode::openInfoPopup(found);
            });
            info->setID(fmt::format("manage-{}"_spr, entry.mod->slug));
            this->placeItem(info, {right - kInfoColumn / 2.f, buttonY});
        }
        right -= kInfoColumn;

        if (const std::string action = actionText(session, mod); !action.empty()) {
            auto* item = CCMenuItemExt::createSpriteExtra(buttonSprite(action.c_str()), [mod](CCMenuItemSpriteExtra*) {
                Installer::get().install(mod);
            });
            item->setID(fmt::format("install-{}"_spr, entry.mod->slug));
            this->placeItem(item, {right - kButtonColumn / 2.f, buttonY});
        }
        right -= kButtonColumn;

        // The other versions of the mod, when there is one besides the offer.
        const bool others = session.versions(mod).size() > (entry.offer ? 1u : 0u);
        if (others && !session.busy()) {
            auto* item = CCMenuItemExt::createSpriteExtra(
                buttonSprite("Versions", "GJ_button_05.png"),
                [mod](CCMenuItemSpriteExtra*) {
                    if (auto* popup = VersionsPopup::create(mod)) popup->show();
                }
            );
            item->setID(fmt::format("versions-{}"_spr, entry.mod->slug));
            this->placeItem(item, {right - kButtonColumn / 2.f, buttonY});
        }
    }

    std::string note;
    switch (session.check()) {
        case Session::Check::NotRun: break;
        case Session::Check::Running: note = "Checking for new versions..."; break;
        case Session::Check::Failed: note = "Could not check for new versions. " + installer.checkError(); break;
        case Session::Check::Done:
            if (session.restartPending() && !session.busy()) {
                note = "Restart the game to load what was installed.";
            } else if (!installer.betaError().empty()) {
                note = "Could not read the betas. " + installer.betaError();
            }
            break;
    }
    if (note.empty() && anyInGeode) note = "To disable or uninstall a mod, select its info button.";
    if (!note.empty()) {
        auto* noteLabel = label(note, "chatFont.fnt", kStatusScale, kRowWidth);
        noteLabel->setColor(kStatusColor);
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

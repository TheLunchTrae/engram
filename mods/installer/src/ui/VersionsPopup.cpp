#include "VersionsPopup.hpp"

#include "../Installer.hpp"
#include "Widgets.hpp"

#include <installer/text.hpp>

#include <algorithm>

using namespace geode::prelude;

namespace installer::gd {

namespace {

constexpr float kWidth = 320.f;
constexpr float kMargin = 14.f;
constexpr float kRowHeight = 36.f;
constexpr float kHeaderHeight = 44.f;
constexpr float kFooterHeight = 44.f;
constexpr float kButtonColumn = 84.f;
constexpr float kRowWidth = kWidth - 2.f * kMargin;
constexpr float kTextWidth = kRowWidth - kButtonColumn - 16.f;
constexpr std::size_t kRowsOnPage = 5;
constexpr float kHeight = kHeaderHeight + static_cast<float>(kRowsOnPage) * kRowHeight + kFooterHeight;

} // namespace

VersionsPopup* VersionsPopup::create(std::size_t mod) {
    auto* popup = new VersionsPopup();
    if (popup->setUp(mod)) {
        popup->autorelease();
        return popup;
    }
    delete popup;
    return nullptr;
}

bool VersionsPopup::setUp(std::size_t mod) {
    const Session& session = Installer::get().session();
    if (mod >= session.entries().size()) return false;
    if (!Popup::init(kWidth, kHeight)) return false;
    m_mod = mod;
    this->setID("versions-popup"_spr);
    this->setTitle(fmt::format("{} versions", session.entries()[mod].mod->name).c_str());

    this->rebuild();
    this->schedule(schedule_selector(VersionsPopup::onTick), 0.1f);
    return true;
}

void VersionsPopup::place(CCNode* node, CCPoint at) {
    node->setPosition(at);
    m_mainLayer->addChild(node);
    m_built.emplace_back(node);
}

void VersionsPopup::placeItem(CCNode* item, CCPoint at) {
    item->setPosition(at);
    m_buttonMenu->addChild(item);
    m_built.emplace_back(item);
}

void VersionsPopup::onTick(float) {
    const Session& session = Installer::get().session();
    if (session.busy()) {
        this->onClose(nullptr);
        return;
    }
    if (session.revision() != m_shownRevision || m_page != m_shownPage) this->rebuild();
}

void VersionsPopup::rebuild() {
    for (auto& node : m_built) node->removeFromParent();
    m_built.clear();

    const Session& session = Installer::get().session();
    const std::vector<Package> versions = session.versions(m_mod);
    const std::size_t pages = std::max<std::size_t>(1, (versions.size() + kRowsOnPage - 1) / kRowsOnPage);
    m_page = std::min(m_page, pages - 1);
    m_shownPage = m_page;
    m_shownRevision = session.revision();

    if (versions.empty()) {
        auto* none = label("No other version is available.", "chatFont.fnt", kStatusScale, kRowWidth);
        none->setColor(kStatusColor);
        this->place(none, {kWidth / 2.f, kHeight / 2.f});
    }

    const std::size_t first = m_page * kRowsOnPage;
    for (std::size_t row = 0; row < kRowsOnPage && first + row < versions.size(); ++row) {
        const Package& package = versions[first + row];
        const float y = kHeight - kHeaderHeight - (static_cast<float>(row) + 0.5f) * kRowHeight;

        this->place(darkPanel({kRowWidth, kRowHeight - 4.f}), {kWidth / 2.f, y});

        auto* version = label(package.version.toString(), "bigFont.fnt", 0.4f, kTextWidth);
        version->setAnchorPoint({0.f, 0.5f});
        this->place(version, {kMargin + 8.f, y + 6.f});

        const char* kind = package.source == Package::Source::Beta ? "Beta" : "Release";
        auto* source = label(kind, "chatFont.fnt", kStatusScale, kTextWidth);
        source->setAnchorPoint({0.f, 0.5f});
        source->setColor(kStatusColor);
        this->place(source, {kMargin + 8.f, y - 9.f});

        auto* item = CCMenuItemExt::createSpriteExtra(
            buttonSprite(versionActionText(session, package).c_str()),
            [package](CCMenuItemSpriteExtra*) { Installer::get().installVersion(package); }
        );
        item->setID(fmt::format("install-{}"_spr, package.version.toString()));
        this->placeItem(item, {kWidth - kMargin - 4.f - kButtonColumn / 2.f, y});
    }

    if (pages < 2) return;
    auto* pageLabel = label(fmt::format("Page {} of {}", m_page + 1, pages), "chatFont.fnt", kStatusScale, 90.f);
    pageLabel->setColor(kStatusColor);
    this->place(pageLabel, {kWidth / 2.f, 22.f});

    if (m_page > 0) {
        auto* newer = CCMenuItemExt::createSpriteExtra(
            buttonSprite("Newer", "GJ_button_05.png"), [this](CCMenuItemSpriteExtra*) { --m_page; }
        );
        newer->setID("newer"_spr);
        this->placeItem(newer, {kWidth / 2.f - 96.f, 22.f});
    }
    if (m_page + 1 < pages) {
        auto* older = CCMenuItemExt::createSpriteExtra(
            buttonSprite("Older", "GJ_button_05.png"), [this](CCMenuItemSpriteExtra*) { ++m_page; }
        );
        older->setID("older"_spr);
        this->placeItem(older, {kWidth / 2.f + 96.f, 22.f});
    }
}

} // namespace installer::gd

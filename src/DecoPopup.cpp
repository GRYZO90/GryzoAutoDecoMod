#include "DecoPopup.hpp"

#include "Bridge.hpp"
#include "Presets.hpp"

#include <algorithm>
#include <cmath>
#include <random>
#include <string>

using namespace geode::prelude;

namespace {

bool g_open = false;

struct ToggleDef {
    char const* label;
    char const* key;
    bool autodeco::Options::* member;
    bool defaultValue;
};

ToggleDef const kToggles[] = {
    {"Outlines",      "opt-outlines",     &autodeco::Options::outlines,     true},
    {"Glow",          "opt-glow",         &autodeco::Options::glow,         true},
    {"Top Decor",     "opt-top",          &autodeco::Options::topDecor,     true},
    {"Ground Decor",  "opt-ground",       &autodeco::Options::groundDecor,  true},
    {"Hanging Decor", "opt-hang",         &autodeco::Options::hangDecor,    true},
    {"Side Decor",    "opt-side",         &autodeco::Options::sideDecor,    false},
    {"Props",         "opt-props",        &autodeco::Options::props,        true},
    {"Background",    "opt-background",   &autodeco::Options::background,   true},
    {"Theme Colors",  "opt-colors",       &autodeco::Options::colors,       true},
    {"Selected Only", "opt-selected",     &autodeco::Options::selectedOnly, false},
    {"Replace Last",  "opt-replace",      &autodeco::Options::replaceLast,  true},
};
constexpr size_t kToggleCount = sizeof(kToggles) / sizeof(kToggles[0]);

uint32_t randomSeed() {
    std::random_device rd;
    return rd() % 1000000000u;
}

CCLabelBMFont* makeLabel(char const* text, char const* font, float scale, bool leftAlign = false) {
    auto label = CCLabelBMFont::create(text, font);
    label->setScale(scale);
    if (leftAlign) label->setAnchorPoint({0.f, 0.5f});
    return label;
}

}  // namespace

DecoPopup* DecoPopup::create() {
    auto ret = new DecoPopup();
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool DecoPopup::isOpen() { return g_open; }

DecoPopup::~DecoPopup() { g_open = false; }

bool DecoPopup::init() {
    if (!Popup::init(440.f, 280.f)) return false;
    g_open = true;

    this->loadState();
    this->buildUI();
    this->refreshPreset();
    this->refreshValues();
    return true;
}

void DecoPopup::loadState() {
    auto mod = Mod::get();
    int count = static_cast<int>(autodeco::presets().size());
    m_opt.presetIndex = std::clamp(static_cast<int>(mod->getSavedValue<int64_t>("preset", 0)), 0, count - 1);
    m_opt.density = std::clamp(static_cast<float>(mod->getSavedValue<double>("density", 0.6)), 0.05f, 1.f);
    for (auto const& t : kToggles) m_opt.*(t.member) = mod->getSavedValue<bool>(t.key, t.defaultValue);
    m_opt.seed = randomSeed();
}

void DecoPopup::saveState() {
    auto mod = Mod::get();
    mod->setSavedValue<int64_t>("preset", m_opt.presetIndex);
    mod->setSavedValue<double>("density", m_opt.density);
    for (auto const& t : kToggles) mod->setSavedValue<bool>(t.key, m_opt.*(t.member));
}

void DecoPopup::buildUI() {
    auto title = makeLabel("Auto Deco", "goldFont.fnt", 0.8f);
    m_mainLayer->addChildAtPosition(title, Anchor::Top, {0.f, -20.f});

    auto makeArrow = [this](bool right, SEL_MenuHandler cb) {
        auto spr = CCSprite::createWithSpriteFrameName("GJ_arrow_03_001.png");
        spr->setFlipX(right);
        spr->setScale(0.8f);
        return CCMenuItemSpriteExtra::create(spr, static_cast<CCObject*>(this), cb);
    };
    m_buttonMenu->addChildAtPosition(makeArrow(false, menu_selector(DecoPopup::onPrevPreset)),
                                     Anchor::Center, {-150.f, 98.f});
    m_buttonMenu->addChildAtPosition(makeArrow(true, menu_selector(DecoPopup::onNextPreset)),
                                     Anchor::Center, {150.f, 98.f});

    m_presetLabel = makeLabel("", "goldFont.fnt", 0.85f);
    m_mainLayer->addChildAtPosition(m_presetLabel, Anchor::Center, {0.f, 98.f});

    m_desc1 = makeLabel("", "chatFont.fnt", 0.6f);
    m_desc2 = makeLabel("", "chatFont.fnt", 0.6f);
    m_mainLayer->addChildAtPosition(m_desc1, Anchor::Center, {0.f, 74.f});
    m_mainLayer->addChildAtPosition(m_desc2, Anchor::Center, {0.f, 62.f});

    for (size_t i = 0; i < m_swatches.size(); ++i) {
        float x = -50.f + static_cast<float>(i) * 20.f;
        auto frame = CCLayerColor::create(ccc4(255, 255, 255, 90), 22.f, 22.f);
        frame->ignoreAnchorPointForPosition(false);
        frame->setAnchorPoint({0.5f, 0.5f});
        m_mainLayer->addChildAtPosition(frame, Anchor::Center, {x, 40.f});

        auto sw = CCLayerColor::create(ccc4(0, 0, 0, 255), 18.f, 18.f);
        sw->ignoreAnchorPointForPosition(false);
        sw->setAnchorPoint({0.5f, 0.5f});
        m_mainLayer->addChildAtPosition(sw, Anchor::Center, {x, 40.f});
        m_swatches[i] = sw;
    }

    for (size_t i = 0; i < kToggleCount; ++i) {
        float col = static_cast<float>(i / 4);
        float row = static_cast<float>(i % 4);
        float x = -200.f + col * 140.f;
        float y = 14.f - row * 22.f;

        auto toggler = CCMenuItemToggler::createWithStandardSprites(
            static_cast<CCObject*>(this), menu_selector(DecoPopup::onToggle), 0.55f);
        toggler->setTag(static_cast<int>(i));
        toggler->toggle(m_opt.*(kToggles[i].member));
        m_buttonMenu->addChildAtPosition(toggler, Anchor::Center, {x, y});

        auto label = makeLabel(kToggles[i].label, "bigFont.fnt", 0.34f, true);
        m_mainLayer->addChildAtPosition(label, Anchor::Center, {x + 14.f, y});
    }

    auto densityTitle = makeLabel("Density", "bigFont.fnt", 0.4f, true);
    m_mainLayer->addChildAtPosition(densityTitle, Anchor::Center, {-200.f, -76.f});

    auto makeStep = [this](bool right, int dir) {
        auto spr = CCSprite::createWithSpriteFrameName("GJ_arrow_03_001.png");
        spr->setFlipX(right);
        spr->setScale(0.55f);
        auto btn = CCMenuItemSpriteExtra::create(spr, static_cast<CCObject*>(this), menu_selector(DecoPopup::onDensity));
        btn->setTag(dir);
        return btn;
    };
    m_buttonMenu->addChildAtPosition(makeStep(false, -1), Anchor::Center, {-90.f, -76.f});
    m_buttonMenu->addChildAtPosition(makeStep(true, 1), Anchor::Center, {40.f, -76.f});

    m_densityLabel = makeLabel("", "bigFont.fnt", 0.4f);
    m_mainLayer->addChildAtPosition(m_densityLabel, Anchor::Center, {-25.f, -76.f});

    // Seed + Roll
    auto seedTitle = makeLabel("Seed", "bigFont.fnt", 0.4f, true);
    m_mainLayer->addChildAtPosition(seedTitle, Anchor::Center, {60.f, -76.f});

    m_seedLabel = makeLabel("", "bigFont.fnt", 0.35f);
    m_mainLayer->addChildAtPosition(m_seedLabel, Anchor::Center, {140.f, -76.f});

    auto rollSpr = ButtonSprite::create("Roll", "goldFont.fnt", "GJ_button_01.png", 0.5f);
    auto rollBtn = CCMenuItemSpriteExtra::create(rollSpr, static_cast<CCObject*>(this), menu_selector(DecoPopup::onRoll));
    m_buttonMenu->addChildAtPosition(rollBtn, Anchor::Center, {190.f, -76.f});

    // Action buttons
    auto decorateBtn = CCMenuItemSpriteExtra::create(
        ButtonSprite::create("Decorate", "goldFont.fnt", "GJ_button_01.png", 0.85f),
        static_cast<CCObject*>(this), menu_selector(DecoPopup::onDecorate));
    m_buttonMenu->addChildAtPosition(decorateBtn, Anchor::Bottom, {0.f, 36.f});

    auto undoBtn = CCMenuItemSpriteExtra::create(
        ButtonSprite::create("Undo", "goldFont.fnt", "GJ_button_01.png", 0.6f),
        static_cast<CCObject*>(this), menu_selector(DecoPopup::onUndo));
    m_buttonMenu->addChildAtPosition(undoBtn, Anchor::Bottom, {-80.f, 36.f});

    auto removeBtn = CCMenuItemSpriteExtra::create(
        ButtonSprite::create("Remove All", "goldFont.fnt", "GJ_button_01.png", 0.55f),
        static_cast<CCObject*>(this), menu_selector(DecoPopup::onRemoveAll));
    m_buttonMenu->addChildAtPosition(removeBtn, Anchor::Bottom, {80.f, 36.f});
}

void DecoPopup::refreshPreset() {
    auto const& all = autodeco::presets();
    if (all.empty()) return;

    auto const& preset = all[static_cast<size_t>(m_opt.presetIndex)];
    m_presetLabel->setString(preset.name.c_str());

    // Opisy (jeśli są)
    auto desc = preset.description;
    auto pos = desc.find('\n');
    if (pos != std::string::npos) {
        m_desc1->setString(desc.substr(0, pos).c_str());
        m_desc2->setString(desc.substr(pos + 1).c_str());
    } else {
        m_desc1->setString(desc.c_str());
        m_desc2->setString("");
    }

    // Swatches (przykładowe kolory z palette)
    // Możesz tu dodać aktualizację kolorów swatchy jeśli chcesz
}

void DecoPopup::refreshValues() {
    m_densityLabel->setString(fmt::format("{:.0f}%", m_opt.density * 100.f).c_str());
    m_seedLabel->setString(std::to_string(m_opt.seed).c_str());
}

// Handlery (pozostaw bez zmian jeśli już działają)
void DecoPopup::onPrevPreset(CCObject*) {
    int count = static_cast<int>(autodeco::presets().size());
    m_opt.presetIndex = (m_opt.presetIndex - 1 + count) % count;
    this->refreshPreset();
    this->saveState();
}

void DecoPopup::onNextPreset(CCObject*) {
    int count = static_cast<int>(autodeco::presets().size());
    m_opt.presetIndex = (m_opt.presetIndex + 1) % count;
    this->refreshPreset();
    this->saveState();
}

void DecoPopup::onToggle(CCObject* sender) {
    auto toggler = static_cast<CCMenuItemToggler*>(sender);
    int idx = toggler->getTag();
    if (idx >= 0 && idx < static_cast<int>(kToggleCount)) {
        m_opt.*(kToggles[idx].member) = toggler->isToggled();
        this->saveState();
    }
}

void DecoPopup::onDensity(CCObject* sender) {
    int dir = static_cast<CCNode*>(sender)->getTag();
    m_opt.density = std::clamp(m_opt.density + dir * 0.05f, 0.05f, 1.f);
    this->refreshValues();
    this->saveState();
}

void DecoPopup::onRoll(CCObject*) {
    m_opt.seed = randomSeed();
    this->refreshValues();
}

void DecoPopup::onDecorate(CCObject*) {
    this->saveState();
    auto res = autodeco::decorateEditor(m_opt);
    // Możesz tu dodać powiadomienie z res.message
}

void DecoPopup::onUndo(CCObject*) {
    autodeco::removeDeco(true);
}

void DecoPopup::onRemoveAll(CCObject*) {
    autodeco::removeDeco(false);
}

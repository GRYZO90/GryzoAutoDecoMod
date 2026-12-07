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
    m_opt.density = std::clamp(static_cast<float>(mod->getSavedValue<double>("densit

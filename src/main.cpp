// CPS counting follows Inputs Viewer by Khronophobia (GPL-3.0):
// https://github.com/Khronophobia/Inputs-Viewer
#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>

using namespace geode::prelude;

// Menu switches, saved between sessions
static bool enabled(char const* key, bool fallback) {
    return Mod::get()->getSavedValue<bool>(key, fallback);
}

// One on-screen line: current CPS / max CPS / total clicks
class CpsCounter : public CCNode {
    CCLabelBMFont* m_label = nullptr;
    unsigned m_count = 0;      // clicks in the current window
    unsigned m_shown = 0;      // CPS on screen
    unsigned m_max = 0;
    unsigned m_total = 0;
    float m_timeWarp = 1.f;
    bool m_perSecond = false;

    bool init(float timeWarp) {
        if (!CCNode::init()) return false;
        m_timeWarp = timeWarp;
        m_perSecond = Mod::get()->getSettingValue<std::string>("cps-calculation") == "Per Second";

        m_label = CCLabelBMFont::create("", "bigFont.fnt");
        m_label->setAnchorPoint({ 0.f, 1.f });
        m_label->setScale(0.4f);
        m_label->setOpacity(160);
        this->addChild(m_label);
        this->refresh();
        this->scheduleUpdate();

        if (m_perSecond) {
            this->schedule(schedule_selector(CpsCounter::tick), m_timeWarp);
        }
        return true;
    }

    void refresh() {
        m_label->setString(fmt::format("{}/{}/{} CPS", m_shown, m_max, m_total).c_str());
    }

    void show(unsigned cps) {
        m_shown = cps;
        m_max = std::max(m_max, cps);
        this->refresh();
    }

    void update(float) override {
        m_label->setVisible(enabled("show-cps", true));
    }

    // Per Second mode: publish the window, then start a new one
    void tick(float) {
        this->show(m_count);
        m_count = 0;
    }

    // Real-Time mode: a click leaves the count one second after it happened
    void expire() {
        --m_count;
        this->show(m_count);
    }

public:
    static CpsCounter* create(float timeWarp) {
        auto ret = new CpsCounter();
        if (ret->init(timeWarp)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }

    void press() {
        m_label->setColor({ 0, 255, 0 });
        ++m_total;
        ++m_count;
        if (m_perSecond) {
            this->refresh();
            return;
        }
        // Delay is scaled by time warp so it stays one real second
        this->runAction(CCSequence::createWithTwoActions(
            CCDelayTime::create(m_timeWarp),
            CCCallFunc::create(this, callfunc_selector(CpsCounter::expire))
        ));
        this->show(m_count);
    }

    void release() {
        m_label->setColor({ 255, 255, 255 });
    }

    void setTimeWarp(float timeWarp) {
        if (m_timeWarp == timeWarp) return;
        m_timeWarp = timeWarp;
        if (m_perSecond) {
            this->unschedule(schedule_selector(CpsCounter::tick));
            this->schedule(schedule_selector(CpsCounter::tick), m_timeWarp);
        }
    }

    void resetStats() {
        m_max = 0;
        m_total = 0;
        this->refresh();
    }
};

class FpsCounter : public CCNode {
    CCLabelBMFont* m_label = nullptr;
    unsigned m_frames = 0;
    std::chrono::steady_clock::time_point m_since = std::chrono::steady_clock::now();

    bool init() override {
        if (!CCNode::init()) return false;
        m_label = CCLabelBMFont::create("0 FPS", "bigFont.fnt");
        m_label->setAnchorPoint({ 0.f, 1.f });
        m_label->setScale(0.4f);
        m_label->setOpacity(160);
        this->addChild(m_label);
        this->scheduleUpdate();
        return true;
    }

    // Timed with a real clock so time warp doesn't change the reading
    void update(float) override {
        m_label->setVisible(enabled("show-fps", false));
        ++m_frames;
        auto now = std::chrono::steady_clock::now();
        std::chrono::duration<float> elapsed = now - m_since;
        if (elapsed.count() < 0.5f) return;
        m_label->setString(fmt::format("{:.0f} FPS", m_frames / elapsed.count()).c_str());
        m_frames = 0;
        m_since = now;
    }

public:
    CREATE_FUNC(FpsCounter);
};

class HackMenu : public Popup {
    bool init() {
        if (!Popup::init(260.f, 180.f)) return false;
        this->setTitle("ClaudeHack");
        this->addRow("CPS Counter", "show-cps", true, 115.f);
        this->addRow("FPS Counter", "show-fps", false, 80.f);
        this->addRow("Noclip (practice only)", "noclip", false, 45.f);
        return true;
    }

    void addRow(char const* text, char const* key, bool fallback, float y) {
        auto toggle = CCMenuItemExt::createTogglerWithStandardSprites(0.7f, [key](CCMenuItemToggler* t) {
            // isToggled() still holds the old state here
            Mod::get()->setSavedValue<bool>(key, !t->isToggled());
        });
        toggle->toggle(enabled(key, fallback));
        toggle->setPosition({ 35.f, y });
        m_buttonMenu->addChild(toggle);

        auto label = CCLabelBMFont::create(text, "bigFont.fnt");
        label->setAnchorPoint({ 0.f, 0.5f });
        label->setScale(0.4f);
        label->setPosition({ 60.f, y });
        m_mainLayer->addChild(label);
    }

public:
    static HackMenu* create() {
        auto ret = new HackMenu();
        if (ret->init()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

class $modify(HackPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();
        auto menu = CCMenu::create();
        menu->setPosition({ 0.f, 0.f });
        auto button = CCMenuItemExt::createSpriteExtra(
            ButtonSprite::create("CH"),
            [](CCMenuItemSpriteExtra*) { HackMenu::create()->show(); }
        );
        button->setPosition({ CCDirector::get()->getWinSize().width - 35.f, 30.f });
        menu->addChild(button);
        this->addChild(menu, 10);
    }
};

class $modify(CpsGameLayer, GJBaseGameLayer) {
    struct Fields {
        Ref<CpsCounter> m_p1;
        Ref<CpsCounter> m_p2;
        float m_timeWarp = 1.f;
    };

    void setupLevelStart(LevelSettingsObject* settings) {
        GJBaseGameLayer::setupLevelStart(settings);
        if (m_fields->m_p1 || !m_uiLayer) return;

        auto top = CCDirector::get()->getWinSize().height;

        auto fps = FpsCounter::create();
        fps->setPosition({ 5.f, top - 39.f });
        m_uiLayer->addChild(fps);

        m_fields->m_p1 = CpsCounter::create(m_fields->m_timeWarp);
        m_fields->m_p1->setPosition({ 5.f, top - 5.f });
        m_uiLayer->addChild(m_fields->m_p1);

        if (m_level && m_level->m_twoPlayerMode) {
            m_fields->m_p2 = CpsCounter::create(m_fields->m_timeWarp);
            m_fields->m_p2->setPosition({ 5.f, top - 22.f });
            m_uiLayer->addChild(m_fields->m_p2);
        }
    }

    void resetLevelVariables() {
        GJBaseGameLayer::resetLevelVariables();
        bool reset = Mod::get()->getSettingValue<bool>("reset-per-attempt");
        for (CpsCounter* counter : { m_fields->m_p1.data(), m_fields->m_p2.data() }) {
            if (!counter) continue;
            counter->release();
            if (reset) counter->resetStats();
        }
    }

    void applyTimeWarp(float timeWarp) {
        GJBaseGameLayer::applyTimeWarp(timeWarp);
        m_fields->m_timeWarp = timeWarp;
        if (m_fields->m_p1) m_fields->m_p1->setTimeWarp(timeWarp);
        if (m_fields->m_p2) m_fields->m_p2->setTimeWarp(timeWarp);
    }

    CpsCounter* counterFor(PlayerObject* player) {
        if (player == m_player1) return m_fields->m_p1;
        if (player == m_player2 && m_level && m_level->m_twoPlayerMode) return m_fields->m_p2;
        return nullptr;
    }
};

class $modify(PlayerObject) {
    CpsCounter* counter() {
        auto layer = static_cast<CpsGameLayer*>(GJBaseGameLayer::get());
        return layer ? layer->counterFor(this) : nullptr;
    }

    bool pushButton(PlayerButton button) {
        auto result = PlayerObject::pushButton(button);
        if (button == PlayerButton::Jump) {
            if (auto c = this->counter()) c->press();
        }
        return result;
    }

    bool releaseButton(PlayerButton button) {
        auto result = PlayerObject::releaseButton(button);
        if (button == PlayerButton::Jump) {
            if (auto c = this->counter()) c->release();
        }
        return result;
    }
};

class $modify(PlayLayer) {
    void destroyPlayer(PlayerObject* player, GameObject* object) {
        // The anticheat spike must still go through
        if (m_isPracticeMode && object != m_anticheatSpike && enabled("noclip", false)) return;
        PlayLayer::destroyPlayer(player, object);
    }

    void pauseGame(bool unfocused) {
        PlayLayer::pauseGame(unfocused);
        auto layer = static_cast<CpsGameLayer*>(static_cast<GJBaseGameLayer*>(this));
        if (layer->m_fields->m_p1) layer->m_fields->m_p1->release();
        if (layer->m_fields->m_p2) layer->m_fields->m_p2->release();
    }
};

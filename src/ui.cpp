#include "state.hpp"
#include "ui.hpp"
#include <algorithm>
#include <cmath>

using namespace geode::prelude;

namespace sc {

// ---------------------------------------------------------------------------
// Menú
// ---------------------------------------------------------------------------
class ShowcaseMenu : public CCLayerColor {
protected:
    CCLabelBMFont* m_speedLabel = nullptr;
    CCLabelBMFont* m_accLabel = nullptr;
    CCMenuItemToggler* m_recToggle = nullptr;
    CCMenuItemToggler* m_playToggle = nullptr;
    CCMenu* m_menu = nullptr;

public:
    static ShowcaseMenu*& opened() {
        static ShowcaseMenu* p = nullptr;
        return p;
    }

    static ShowcaseMenu* create() {
        auto r = new ShowcaseMenu();
        if (r && r->init()) {
            r->autorelease();
            return r;
        }
        delete r;
        return nullptr;
    }

    bool init() override {
        if (!CCLayerColor::initWithColor({0, 0, 0, 160})) return false;
        CCDirector::get()->getScheduler()->setTimeScale(1.f); // menú siempre a velocidad normal

        this->setTouchEnabled(true);
        this->setKeypadEnabled(true);

        auto win = CCDirector::get()->getWinSize();
        auto cx = win.width / 2.f;

        auto panel = extension::CCScale9Sprite::create("GJ_square01.png", {0.f, 0.f, 80.f, 80.f});
        panel->setContentSize({460.f, 300.f});
        panel->setPosition({cx, win.height / 2.f});
        this->addChild(panel);

        auto title = CCLabelBMFont::create("Showcase Tools", "goldFont.fnt");
        title->setScale(0.7f);
        title->setPosition({cx, win.height / 2.f + 130.f});
        this->addChild(title);

        m_menu = CCMenu::create();
        m_menu->setPosition({0.f, 0.f});
        m_menu->setTouchPriority(-1001);
        this->addChild(m_menu);

        auto& s = S();
        float top = win.height / 2.f + 95.f;
        float lx = cx - 190.f;
        float rx = cx + 20.f;

        addToggle("Noclip", 1, lx, top, s.noclip);
        addToggle("Frame Stepper", 2, lx, top - 32.f, s.stepper);
        addToggle("Contador de frames", 3, lx, top - 64.f, s.frameCounter);
        addToggle("Indicador de cheats", 4, lx, top - 96.f, s.indicator);
        m_recToggle = addToggle("Grabar macro", 5, rx, top, s.recording);
        m_playToggle = addToggle("Reproducir macro", 6, rx, top - 32.f, s.playing);

        auto hint = CCLabelBMFont::create("Graba en practica,\nreproduce en normal", "chatFont.fnt");
        hint->setScale(0.55f);
        hint->setAnchorPoint({0.f, 1.f});
        hint->setPosition({rx - 12.f, top - 56.f});
        this->addChild(hint);

        // Speedhack
        addStepper("Speed", cx, top - 140.f, &m_speedLabel,
                   menu_selector(ShowcaseMenu::onSpeedDown), menu_selector(ShowcaseMenu::onSpeedUp));
        // Mínimo de accuracy del noclip
        addStepper("Noclip min", cx, top - 172.f, &m_accLabel,
                   menu_selector(ShowcaseMenu::onAccDown), menu_selector(ShowcaseMenu::onAccUp));
        refreshLabels();

        auto safe = CCLabelBMFont::create("Safe Mode ACTIVO: con cheats no se guarda progreso", "bigFont.fnt");
        safe->setScale(0.3f);
        safe->setColor({120, 255, 120});
        safe->setPosition({cx, top - 200.f});
        this->addChild(safe);

        auto close = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Cerrar"), this, menu_selector(ShowcaseMenu::onClose)
        );
        close->setScale(0.7f);
        close->setPosition({cx, win.height / 2.f - 135.f});
        m_menu->addChild(close);

        return true;
    }

    void registerWithTouchDispatcher() override {
        CCTouchDispatcher::get()->addTargetedDelegate(this, -1000, true);
    }
    bool ccTouchBegan(CCTouch*, CCEvent*) override { return true; }
    void keyBackClicked() override { onClose(nullptr); }

    CCMenuItemToggler* addToggle(char const* text, int tag, float x, float y, bool value) {
        auto t = CCMenuItemToggler::createWithStandardSprites(this, menu_selector(ShowcaseMenu::onToggle), 0.6f);
        t->setTag(tag);
        t->toggle(value);
        t->setPosition({x, y});
        m_menu->addChild(t);

        auto l = CCLabelBMFont::create(text, "bigFont.fnt");
        l->setScale(0.4f);
        l->setAnchorPoint({0.f, 0.5f});
        l->setPosition({x + 20.f, y});
        this->addChild(l);
        return t;
    }

    void addStepper(char const* name, float cx, float y, CCLabelBMFont** out, SEL_MenuHandler down, SEL_MenuHandler up) {
        auto minus = CCMenuItemSpriteExtra::create(ButtonSprite::create("-"), this, down);
        minus->setScale(0.6f);
        minus->setPosition({cx - 120.f, y});
        m_menu->addChild(minus);

        auto plus = CCMenuItemSpriteExtra::create(ButtonSprite::create("+"), this, up);
        plus->setScale(0.6f);
        plus->setPosition({cx + 120.f, y});
        m_menu->addChild(plus);

        auto l = CCLabelBMFont::create(name, "bigFont.fnt");
        l->setScale(0.45f);
        l->setPosition({cx, y});
        this->addChild(l);
        *out = l;
    }

    void refreshLabels() {
        auto& s = S();
        m_speedLabel->setString(fmt::format("Speed: {:.2f}x", s.speed).c_str());
        m_accLabel->setString(
            s.minAccuracy == 0 ? "Noclip min: sin limite" : fmt::format("Noclip min: {}%", s.minAccuracy).c_str()
        );
    }

    void onToggle(CCObject* sender) {
        auto t = static_cast<CCMenuItemToggler*>(sender);
        bool on = !t->isToggled();   // el callback corre antes de que cambie el estado
        auto& s = S();
        auto pl = PlayLayer::get();

        switch (t->getTag()) {
            case 1: s.noclip = on; break;
            case 2:
                s.stepper = on;
                if (!on) s.stepRequested = false;
                break;
            case 3: s.frameCounter = on; break;
            case 4: s.indicator = on; break;
            case 5:
                s.recording = on;
                if (on) {
                    if (s.playing) {
                        s.playing = false;
                        m_playToggle->toggle(false);
                    }
                    s.macro.clear();
                    Notification::create("Reinicia el nivel para grabar desde el frame 0", NotificationIcon::Info, 2.f)->show();
                } else if (pl) {
                    if (saveMacro(pl->m_level)) {
                        Notification::create("Macro guardada", NotificationIcon::Success, 1.5f)->show();
                    }
                }
                break;
            case 6:
                if (on) {
                    if (pl && !loadMacro(pl->m_level)) {
                        Notification::create("No hay macro guardada para este nivel", NotificationIcon::Warning, 2.f)->show();
                        // se deja el toggle apagado
                        t->toggle(true); // se invierte justo después del callback -> queda en false
                        break;
                    }
                    s.recording = false;
                    m_recToggle->toggle(false);
                }
                s.playing = on;
                break;
            default: break;
        }
        saveSettings();
    }

    void onSpeedDown(CCObject*) { changeSpeed(-0.05f); }
    void onSpeedUp(CCObject*) { changeSpeed(0.05f); }
    void changeSpeed(float d) {
        auto& s = S();
        s.speed = std::clamp(std::round((s.speed + d) * 20.f) / 20.f, 0.05f, 2.f);
        refreshLabels();
    }

    void onAccDown(CCObject*) { changeAcc(-5); }
    void onAccUp(CCObject*) { changeAcc(5); }
    void changeAcc(int d) {
        auto& s = S();
        s.minAccuracy = std::clamp(s.minAccuracy + d, 0, 100);
        refreshLabels();
    }

    void onClose(CCObject*) {
        opened() = nullptr;
        applySpeed();
        this->removeFromParentAndCleanup(true);
    }
};

void openMenu() {
    if (ShowcaseMenu::opened()) return;
    auto scene = CCDirector::get()->getRunningScene();
    if (!scene) return;

    // si estás en un nivel, se pausa antes de abrir el menú
    if (auto pl = PlayLayer::get()) {
        if (!scene->getChildByType<PauseLayer>(0)) pl->pauseGame(false);
    }
    auto m = ShowcaseMenu::create();
    if (!m) return;
    ShowcaseMenu::opened() = m;
    scene->addChild(m, 99999);
}

// ---------------------------------------------------------------------------
// Botón flotante (cara de dificultad Normal), arrastrable
// ---------------------------------------------------------------------------
class FloatingButton : public CCNode, public CCTouchDelegate {
protected:
    CCPoint m_grab = {0.f, 0.f};
    CCPoint m_startPos = {0.f, 0.f};
    bool m_dragging = false;

public:
    static FloatingButton* create() {
        auto r = new FloatingButton();
        if (r && r->init()) {
            r->autorelease();
            return r;
        }
        delete r;
        return nullptr;
    }

    bool init() override {
        if (!CCNode::init()) return false;
        auto win = CCDirector::get()->getWinSize();

        // diffIcon_02 = cara de dificultad Normal
        CCNode* face = CCSprite::createWithSpriteFrameName("diffIcon_02_btn_001.png");
        if (!face) face = CCLabelBMFont::create(":)", "bigFont.fnt");
        face->setScale(0.9f);
        this->addChild(face);

        this->setContentSize({48.f, 48.f});
        float x = Mod::get()->getSavedValue<float>("btn-x", win.width - 30.f);
        float y = Mod::get()->getSavedValue<float>("btn-y", win.height / 2.f);
        this->setPosition({x, y});

        this->schedule(schedule_selector(FloatingButton::tick), 0.5f);
        tick(0.f);
        return true;
    }

    void tick(float) {
        this->setVisible(Mod::get()->getSettingValue<bool>("show-floating-button"));
        this->setScale(static_cast<float>(Mod::get()->getSettingValue<double>("button-size")));
    }

    void onEnter() override {
        CCNode::onEnter();
        CCTouchDispatcher::get()->addTargetedDelegate(this, -700, true);
    }
    void onExit() override {
        CCTouchDispatcher::get()->removeDelegate(this);
        CCNode::onExit();
    }

    bool ccTouchBegan(CCTouch* t, CCEvent*) override {
        if (!this->isVisible() || !this->getParent()) return false;
        auto local = this->convertToNodeSpace(t->getLocation());
        if (local.getLength() > 26.f) return false;
        m_grab = this->getParent()->convertToNodeSpace(t->getLocation()) - this->getPosition();
        m_startPos = this->getPosition();
        m_dragging = false;
        return true;
    }

    void ccTouchMoved(CCTouch* t, CCEvent*) override {
        auto win = CCDirector::get()->getWinSize();
        auto p = this->getParent()->convertToNodeSpace(t->getLocation()) - m_grab;
        p.x = std::clamp(p.x, 24.f, win.width - 24.f);
        p.y = std::clamp(p.y, 24.f, win.height - 24.f);
        if (!m_dragging && (p - m_startPos).getLength() > 8.f) m_dragging = true;
        if (m_dragging) this->setPosition(p);
    }

    void ccTouchEnded(CCTouch*, CCEvent*) override {
        if (m_dragging) {
            auto p = this->getPosition();
            Mod::get()->setSavedValue<float>("btn-x", p.x);
            Mod::get()->setSavedValue<float>("btn-y", p.y);
        } else {
            openMenu();
        }
        m_dragging = false;
    }

    void ccTouchCancelled(CCTouch*, CCEvent*) override { m_dragging = false; }
};

// SceneManager no existe en Geode 6.1.0, así que el botón se mueve a cada escena nueva
// desde el hook de CCDirector::willSwitchToScene (ver main.cpp).
static FloatingButton* s_button = nullptr;

void attachFloatingButton(CCScene* scene) {
    if (!s_button || !scene) return;
    if (s_button->getParent() == scene) return;
    if (s_button->getParent()) s_button->removeFromParentAndCleanup(false); // false: conserva el scheduler
    scene->addChild(s_button, 99999);
}

void createFloatingButton() {
    if (s_button) return;
    s_button = FloatingButton::create();
    if (!s_button) return;
    s_button->retain();
    attachFloatingButton(CCDirector::get()->getRunningScene());
}

} // namespace sc

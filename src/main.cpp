#include "state.hpp"
#include "ui.hpp"
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/GJGameLevel.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/CCDirector.hpp>
#include <unordered_map>

using namespace geode::prelude;

$on_mod(Loaded) {
    sc::loadSettings();
}

// ---------------------------------------------------------------------------
// Lógica de juego: grabar / reproducir inputs, frame stepper
// ---------------------------------------------------------------------------
class $modify(SCBase, GJBaseGameLayer) {
    bool isMainPlay() {
        auto pl = PlayLayer::get();
        return pl && static_cast<GJBaseGameLayer*>(pl) == this;
    }

    void handleButton(bool down, int button, bool isPlayer1) {
        auto& s = sc::S();
        if (isMainPlay()) {
            // mientras se reproduce la macro se ignoran los toques reales
            if (s.playing) return;
            if (s.recording) {
                s.macro.push_back({
                    static_cast<int>(m_gameState.m_currentProgress), button, down, !isPlayer1
                });
            }
        }
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
    }

    void processCommands(float dt, bool isHalfTick, bool isLastTick) {
        auto& s = sc::S();
        if (isMainPlay() && s.playing) {
            int frame = static_cast<int>(m_gameState.m_currentProgress);
            while (s.cursor < s.macro.size() && s.macro[s.cursor].frame <= frame) {
                auto const& a = s.macro[s.cursor++];
                // llamada directa a la original: no pasa por nuestro hook
                GJBaseGameLayer::handleButton(a.down, a.button, !a.p2);
            }
        }
        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
    }

    void update(float dt) {
        auto& s = sc::S();
        if (isMainPlay()) {
            if (sc::cheatsActive()) s.cheated = true;
            if (s.stepper) {
                if (!s.stepRequested) return;   // congelado hasta pulsar "Step"
                s.stepRequested = false;
                dt = (1.f / 240.f) * 1.001f;    // un paso de física
            }
        }
        GJBaseGameLayer::update(dt);
    }
};

// ---------------------------------------------------------------------------
// PlayLayer: HUD, noclip, checkpoints, Safe Mode
// ---------------------------------------------------------------------------
class $modify(SCPlayLayer, PlayLayer) {
    struct Fields {
        CCLabelBMFont* frameLabel = nullptr;
        CCLabelBMFont* accLabel = nullptr;
        CCLabelBMFont* cheatLabel = nullptr;
        CCMenu* stepMenu = nullptr;
        std::unordered_map<CheckpointObject*, int> cpFrames;
    };

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;

        auto& s = sc::S();
        s.cheated = false;
        s.stepRequested = false;

        if (s.playing && !sc::loadMacro(level)) {
            s.playing = false;
            Notification::create("No hay macro guardada para este nivel", NotificationIcon::Warning, 2.f)->show();
        }
        sc::applySpeed();

        auto win = CCDirector::get()->getWinSize();
        auto makeLabel = [&](CCPoint pos, CCPoint anchor) {
            auto l = CCLabelBMFont::create("", "bigFont.fnt");
            l->setScale(0.35f);
            l->setAnchorPoint(anchor);
            l->setPosition(pos);
            l->setOpacity(170);
            m_uiLayer->addChild(l, 100);
            return l;
        };
        m_fields->frameLabel = makeLabel({6.f, win.height - 8.f}, {0.f, 1.f});
        m_fields->accLabel = makeLabel({6.f, win.height - 22.f}, {0.f, 1.f});
        m_fields->cheatLabel = makeLabel({win.width / 2.f, win.height - 6.f}, {0.5f, 1.f});

        auto stepBtn = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Step"), this, menu_selector(SCPlayLayer::onStep)
        );
        stepBtn->setScale(0.6f);
        auto menu = CCMenu::create();
        menu->addChild(stepBtn);
        menu->setPosition({win.width / 2.f, 30.f});
        m_uiLayer->addChild(menu, 100);
        m_fields->stepMenu = menu;

        // El HUD se actualiza con un scheduler propio porque el stepper
        // congela update() y aun así queremos ver cambios en pantalla.
        this->schedule(schedule_selector(SCPlayLayer::updateHud), 0.05f);
        updateHud(0.f);
        return true;
    }

    void onStep(CCObject*) {
        sc::S().stepRequested = true;
    }

    void updateHud(float) {
        auto& s = sc::S();
        auto f = m_fields.self();
        int frame = static_cast<int>(m_gameState.m_currentProgress);

        if (f->frameLabel) {
            f->frameLabel->setVisible(s.frameCounter);
            f->frameLabel->setString(fmt::format("Frame: {}", frame).c_str());
        }
        if (f->accLabel) {
            f->accLabel->setVisible(s.noclip);
            f->accLabel->setString(fmt::format("Noclip: {:.2f}%", sc::accuracy(frame)).c_str());
        }
        if (f->cheatLabel) {
            f->cheatLabel->setVisible(s.indicator);
            auto text = sc::cheatsText();
            if (text.empty()) {
                f->cheatLabel->setString("Cheats: OFF");
                f->cheatLabel->setColor({120, 255, 120});
            } else {
                f->cheatLabel->setString(("Cheats: " + text).c_str());
                f->cheatLabel->setColor({255, 90, 90});
            }
        }
        if (f->stepMenu) f->stepMenu->setVisible(s.stepper);
    }

    // --- Noclip con accuracy ------------------------------------------------
    void destroyPlayer(PlayerObject* player, GameObject* obj) {
        auto& s = sc::S();
        if (s.noclip && obj != m_anticheatSpike) {
            int frame = static_cast<int>(m_gameState.m_currentProgress);
            if (frame != s.lastDeadFrame) {
                s.deadFrames++;
                s.lastDeadFrame = frame;
            }
            // si se configuró un mínimo y la accuracy cae por debajo, sí mueres
            if (s.minAccuracy > 0 && sc::accuracy(frame) < static_cast<float>(s.minAccuracy)) {
                PlayLayer::destroyPlayer(player, obj);
            }
            return;
        }
        PlayLayer::destroyPlayer(player, obj);
    }

    // --- Checkpoints / macro en práctica -------------------------------------
    CheckpointObject* createCheckpoint() {
        auto cp = PlayLayer::createCheckpoint();
        if (cp) m_fields->cpFrames[cp] = static_cast<int>(m_gameState.m_currentProgress);
        return cp;
    }

    void loadFromCheckpoint(CheckpointObject* cp) {
        PlayLayer::loadFromCheckpoint(cp);
        auto it = m_fields->cpFrames.find(cp);
        if (it == m_fields->cpFrames.end()) return;

        int frame = it->second;
        m_gameState.m_currentProgress = frame;

        auto& s = sc::S();
        if (s.recording) sc::truncateMacro(frame);
        if (s.playing) {
            size_t i = 0;
            while (i < s.macro.size() && s.macro[i].frame < frame) i++;
            s.cursor = i;
        }
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        bool fromCheckpoint = m_isPracticeMode && m_checkpointArray->count() > 0;
        if (!fromCheckpoint) {
            m_fields->cpFrames.clear();
            sc::onFullRestart();
        }
        sc::applySpeed();
    }

    // --- Safe Mode ------------------------------------------------------------
    void levelComplete() {
        auto& s = sc::S();
        if (s.recording) sc::saveMacro(m_level);
        if (s.cheated) {
            // modo test: el juego no guarda la completación ni la manda a leaderboards
            m_isTestMode = true;
            Notification::create("Safe Mode: progreso con cheats NO guardado", NotificationIcon::Warning, 3.f)->show();
        }
        PlayLayer::levelComplete();
    }

    void onQuit() {
        auto& s = sc::S();
        if (s.recording) sc::saveMacro(m_level);
        s.stepRequested = false;
        CCDirector::get()->getScheduler()->setTimeScale(1.f);
        PlayLayer::onQuit();
    }
};

// Segunda barrera del Safe Mode: no guardar porcentajes de intentos con cheats.
class $modify(SCLevel, GJGameLevel) {
    void savePercentage(int percent, bool isPracticeMode, int clicks, int attempts, bool isChkValid) {
        if (sc::S().cheated && PlayLayer::get()) return;
        GJGameLevel::savePercentage(percent, isPracticeMode, clicks, attempts, isChkValid);
    }
};

// Crea el botón flotante una sola vez, al llegar al menú principal.
class $modify(SCMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        sc::createFloatingButton();
        return true;
    }
};

// Mantiene el botón flotante en todas las escenas (menú, niveles, etc.).
class $modify(SCDirector, CCDirector) {
    void willSwitchToScene(CCScene* newScene) {
        CCDirector::willSwitchToScene(newScene);
        sc::attachFloatingButton(newScene);
    }
};

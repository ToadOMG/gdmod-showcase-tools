#pragma once
#include <Geode/Geode.hpp>
#include <vector>
#include <string>
#include <filesystem>

namespace sc {

struct Action {
    int frame;
    int button;   // 1 = salto, 2 = izquierda, 3 = derecha (platformer)
    bool down;
    bool p2;
};

struct State {
    // cheats (no se guardan entre sesiones, para no dejarlos prendidos por olvido)
    bool noclip = false;
    bool stepper = false;
    float speed = 1.f;
    int minAccuracy = 0;      // 0 = noclip nunca te mata
    // macro
    bool recording = false;
    bool playing = false;
    std::vector<Action> macro;
    size_t cursor = 0;
    // visuales (sí se guardan)
    bool frameCounter = true;
    bool indicator = true;
    // intento actual
    bool stepRequested = false;
    bool cheated = false;
    int deadFrames = 0;
    int lastDeadFrame = -1;

    static State& get() {
        static State s;
        return s;
    }
};

inline State& S() { return State::get(); }

float effectiveSpeed();
void applySpeed();
bool cheatsActive();
std::string cheatsText();
float accuracy(int frame);

void onFullRestart();
void truncateMacro(int frame);
bool saveMacro(GJGameLevel* level);
bool loadMacro(GJGameLevel* level);

void loadSettings();
void saveSettings();

} // namespace sc

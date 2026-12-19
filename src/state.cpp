#include "state.hpp"
#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstring>
#include <fstream>
#include <sstream>

using namespace geode::prelude;

namespace sc {

float effectiveSpeed() {
    auto& s = S();
    // al reproducir la macro siempre va a velocidad normal
    return s.playing ? 1.f : s.speed;
}

void applySpeed() {
    float v = PlayLayer::get() ? effectiveSpeed() : 1.f;
    CCDirector::get()->getScheduler()->setTimeScale(v);
}

bool cheatsActive() {
    auto& s = S();
    return s.noclip || s.playing || s.stepper || std::abs(effectiveSpeed() - 1.f) > 0.001f;
}

std::string cheatsText() {
    auto& s = S();
    std::vector<std::string> v;
    if (s.noclip) v.push_back("Noclip");
    if (s.playing) v.push_back("Macro");
    if (std::abs(effectiveSpeed() - 1.f) > 0.001f) v.push_back(fmt::format("Speed {:.2f}x", effectiveSpeed()));
    if (s.stepper) v.push_back("Stepper");
    std::string out;
    for (size_t i = 0; i < v.size(); i++) {
        if (i) out += ", ";
        out += v[i];
    }
    return out;
}

float accuracy(int frame) {
    if (frame <= 0) return 100.f;
    float dead = static_cast<float>(S().deadFrames);
    return std::max(0.f, 100.f * (1.f - dead / static_cast<float>(frame)));
}

void onFullRestart() {
    auto& s = S();
    s.cursor = 0;
    s.deadFrames = 0;
    s.lastDeadFrame = -1;
    s.cheated = false;
    if (s.recording) s.macro.clear();
}

// Al volver a un checkpoint en práctica: se borra lo grabado después de ese frame
// y se suelta cualquier botón que haya quedado "mantenido" en la macro.
void truncateMacro(int frame) {
    auto& s = S();
    s.macro.erase(
        std::remove_if(s.macro.begin(), s.macro.end(), [&](Action const& a) { return a.frame > frame; }),
        s.macro.end()
    );
    bool held[2][4];
    std::memset(held, 0, sizeof(held));
    for (auto const& a : s.macro) held[a.p2 ? 1 : 0][std::clamp(a.button, 0, 3)] = a.down;
    for (int p = 0; p < 2; p++) {
        for (int b = 0; b < 4; b++) {
            if (held[p][b]) s.macro.push_back({frame, b, false, p == 1});
        }
    }
}

static std::string levelKey(GJGameLevel* level) {
    int id = level->m_levelID.value();
    if (id > 0) return std::to_string(id);
    std::string name = level->m_levelName;
    for (auto& c : name) {
        if (!std::isalnum(static_cast<unsigned char>(c))) c = '_';
    }
    return "local_" + name;
}

// Geode 6 reemplazó std::filesystem por asp::fs: getSaveDir() devuelve asp::fs::Path.
// Se usan las utilidades de Geode (utils::file) para no depender del tipo de ruta.
static std::string macroFile(GJGameLevel* level) {
    return levelKey(level) + ".txt";
}

bool saveMacro(GJGameLevel* level) {
    auto& s = S();
    if (!level || s.macro.empty()) return false;
    auto dir = Mod::get()->getSaveDir() / "macros";
    (void)utils::file::createDirectoryAll(dir);
    std::ostringstream out;
    out << "v1\n";
    for (auto const& a : s.macro) {
        out << a.frame << ' ' << a.button << ' ' << (a.down ? 1 : 0) << ' ' << (a.p2 ? 1 : 0) << '\n';
    }
    return utils::file::writeString(dir / macroFile(level), out.str()).isOk();
}

bool loadMacro(GJGameLevel* level) {
    auto& s = S();
    if (!level) return false;
    auto res = utils::file::readString(Mod::get()->getSaveDir() / "macros" / macroFile(level));
    if (res.isErr()) return false;
    std::istringstream in(res.unwrap());
    std::string line;
    std::getline(in, line);
    if (line.rfind("v1", 0) != 0) return false;
    std::vector<Action> out;
    while (std::getline(in, line)) {
        std::istringstream ss(line);
        int f, b, d, p;
        if (ss >> f >> b >> d >> p) out.push_back({f, b, d != 0, p != 0});
    }
    if (out.empty()) return false;
    s.macro = std::move(out);
    s.cursor = 0;
    return true;
}

void loadSettings() {
    auto& s = S();
    s.frameCounter = Mod::get()->getSavedValue<bool>("frame-counter", true);
    s.indicator = Mod::get()->getSavedValue<bool>("indicator", true);
}

void saveSettings() {
    auto& s = S();
    Mod::get()->setSavedValue<bool>("frame-counter", s.frameCounter);
    Mod::get()->setSavedValue<bool>("indicator", s.indicator);
}

} // namespace sc

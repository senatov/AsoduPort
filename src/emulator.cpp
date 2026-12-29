#include "emulator.h"

#include <cmath>
#include <random>

namespace asodu {

namespace {
constexpr double kPi = 3.14159265358979323846;
}

TelemetryEmulator::TelemetryEmulator() {
    // Analog tags: code, name, low limit, high limit + simulation params.
    struct AnalogDef {
        const char* code;
        const char* name;
        double low;
        double high;
        Sim sim;
    };
    const AnalogDef analogs[] = {
        {"T-101", "Reactor temperature", 60.0, 85.0, {75.0, 12.0, 20.0, 0.0, 0.6}},
        {"P-101", "Reactor pressure",     3.0,  5.5, {4.2, 0.8, 13.0, 1.0, 0.05}},
        {"F-101", "Feed flow",           80.0, 160.0, {120.0, 25.0, 17.0, 2.0, 1.5}},
        {"L-101", "Tank level",          40.0, 80.0, {65.0, 20.0, 29.0, 0.5, 1.0}},
        {"V-101", "Pump vibration",       0.0,  4.0, {2.5, 1.0, 7.0, 3.0, 0.15}},
    };
    for (const auto& a : analogs) {
        Channel c;
        c.code = a.code;
        c.name = a.name;
        c.lowLimit = a.low;
        c.highLimit = a.high;
        channels_.push_back(c);
        sims_.push_back(a.sim);
    }

    // Discrete tags.
    Channel pump1;
    pump1.code = "M-101";
    pump1.name = "Pump M-101 running";
    pump1.discrete = true;
    channels_.push_back(pump1);
    sims_.push_back({0, 0, 30.0, 0.0, 0}); // ON 25 s of every 30 s

    Channel pump2;
    pump2.code = "M-102";
    pump2.name = "Pump M-102 running";
    pump2.discrete = true;
    channels_.push_back(pump2);
    sims_.push_back({0, 0, 30.0, 15.0, 0}); // opposite phase

    Channel estop;
    estop.code = "AL-01";
    estop.name = "Emergency stop loop";
    estop.discrete = true;
    estop.alarmWhenOn = true;
    channels_.push_back(estop);
    sims_.push_back({0, 0, 47.0, 0.0, 0}); // short alarm pulse every 47 s
}

void TelemetryEmulator::update(double t) {
    static std::mt19937 rng{std::random_device{}()};
    std::uniform_real_distribution<double> noise(-1.0, 1.0);

    for (size_t i = 0; i < channels_.size(); ++i) {
        Channel& c = channels_[i];
        const Sim& s = sims_[i];
        if (!c.discrete) {
            c.value = s.mid
                    + s.amp * std::sin(2.0 * kPi * t / s.period + s.phase)
                    + s.noise * noise(rng);
        } else if (c.alarmWhenOn) {
            // Short alarm pulse at the start of every period.
            c.value = (std::fmod(t, s.period) < 1.5) ? 1.0 : 0.0;
        } else {
            // Pump duty cycle: ON during the first 25 s of each 30 s period,
            // phase-shifted per pump.
            double local = std::fmod(t + s.phase, s.period);
            if (local < 0) local += s.period;
            c.value = (local < 25.0) ? 1.0 : 0.0;
        }
    }
}

} // namespace asodu

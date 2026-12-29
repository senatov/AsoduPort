#include "emulator.h"

#include <algorithm>
#include <cmath>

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
        {"T-101", "Reactor temperature", 60.0, 85.0, {75.0, 12.0, 20.0, 0.0, 0.9}},
        {"P-101", "Reactor pressure",     3.0,  5.5, {4.2, 0.8, 13.0, 1.0, 0.06}},
        {"F-101", "Feed flow",           80.0, 160.0, {120.0, 25.0, 17.0, 2.0, 2.0}},
        {"L-101", "Tank level",          40.0, 80.0, {65.0, 20.0, 29.0, 0.5, 1.3}},
        {"V-101", "Pump vibration",       0.0,  4.0, {2.5, 1.0, 7.0, 3.0, 0.20}},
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

    // Fine stochasticity tuning (indexes match the analog table above):
    // OU noise, baseline drift and rare spikes per tag.
    sims_[0].ouSigma = 0.8;  sims_[0].ouTheta = 1.2; sims_[0].driftSigma = 0.05;  sims_[0].driftMax = 2.5;
    sims_[0].spikeProb = 0.004; sims_[0].spikeAmp = 0.08; // T-101
    sims_[1].ouSigma = 0.06; sims_[1].ouTheta = 1.5; sims_[1].driftSigma = 0.004; sims_[1].driftMax = 0.25;
    sims_[1].spikeProb = 0.003; sims_[1].spikeAmp = 0.10; // P-101
    sims_[2].ouSigma = 2.5;  sims_[2].ouTheta = 1.0; sims_[2].driftSigma = 0.15;  sims_[2].driftMax = 8.0;
    sims_[2].spikeProb = 0.004; sims_[2].spikeAmp = 0.07; // F-101
    sims_[3].ouSigma = 1.2;  sims_[3].ouTheta = 0.8; sims_[3].driftSigma = 0.08;  sims_[3].driftMax = 4.0;
    sims_[3].spikeProb = 0.003; sims_[3].spikeAmp = 0.06; // L-101
    sims_[4].ouSigma = 0.25; sims_[4].ouTheta = 2.0; sims_[4].driftSigma = 0.02;  sims_[4].driftMax = 0.4;
    sims_[4].spikeProb = 0.006; sims_[4].spikeAmp = 0.12; // V-101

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
    double dt = started_ ? std::max(0.0, std::min(t - lastT_, 1.0)) : 0.0;
    lastT_ = t;
    started_ = true;
    const double sq = std::sqrt(dt);

    for (size_t i = 0; i < channels_.size(); ++i) {
        Channel& c = channels_[i];
        Sim& s = sims_[i];
        if (!c.discrete) {
            // Correlated noise: Ornstein-Uhlenbeck (mean-reverting) process.
            s.ou += -s.ouTheta * s.ou * dt + s.ouSigma * sq * norm_(rng_);

            // Slow random walk of the baseline, clamped to driftMax.
            s.drift += s.driftSigma * sq * norm_(rng_);
            const double range = c.highLimit - c.lowLimit;
            const double dmax = s.driftMax > 0 ? s.driftMax : range * 0.1;
            s.drift = std::max(-dmax, std::min(dmax, s.drift));

            double v = s.mid + s.drift
                     + s.amp * std::sin(2.0 * kPi * t / s.period + s.phase)
                     + s.ou
                     + s.noise * (2.0 * uni_(rng_) - 1.0); // fine white jitter

            // Rare short spikes (sensor glitches).
            if (uni_(rng_) < s.spikeProb) {
                const double sign = uni_(rng_) < 0.5 ? -1.0 : 1.0;
                v += sign * s.spikeAmp * range * (0.3 + 0.7 * uni_(rng_));
            }
            c.value = v;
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

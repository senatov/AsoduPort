#include "emulator.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace asodu {
namespace {

constexpr double kPi = 3.14159265358979323846;

struct ChannelDefinition {
    ChannelConfig channel;
    SimParams params;
};

const std::array<ChannelDefinition, 5> kAnalogDefinitions{{
    {
        ChannelConfig{.code = "T-101", .name = "Reactor temperature",
                      .lowLimit = 60.0, .highLimit = 85.0},
        SimParams{.mid = 75.0, .amp = 12.0, .period = 20.0, .phase = 0.0,
                  .noise = 0.9, .ouSigma = 0.8, .ouTheta = 1.2,
                  .driftSigma = 0.05, .driftMax = 2.5,
                  .spikeProb = 0.004, .spikeAmp = 0.08},
    },
    {
        ChannelConfig{.code = "P-101", .name = "Reactor pressure",
                      .lowLimit = 3.0, .highLimit = 5.5},
        SimParams{.mid = 4.2, .amp = 0.8, .period = 13.0, .phase = 1.0,
                  .noise = 0.06, .ouSigma = 0.06, .ouTheta = 1.5,
                  .driftSigma = 0.004, .driftMax = 0.25,
                  .spikeProb = 0.003, .spikeAmp = 0.10},
    },
    {
        ChannelConfig{.code = "F-101", .name = "Feed flow",
                      .lowLimit = 80.0, .highLimit = 160.0},
        SimParams{.mid = 120.0, .amp = 25.0, .period = 17.0, .phase = 2.0,
                  .noise = 2.0, .ouSigma = 2.5, .ouTheta = 1.0,
                  .driftSigma = 0.15, .driftMax = 8.0,
                  .spikeProb = 0.004, .spikeAmp = 0.07},
    },
    {
        ChannelConfig{.code = "L-101", .name = "Tank level",
                      .lowLimit = 40.0, .highLimit = 80.0},
        SimParams{.mid = 65.0, .amp = 20.0, .period = 29.0, .phase = 0.5,
                  .noise = 1.3, .ouSigma = 1.2, .ouTheta = 0.8,
                  .driftSigma = 0.08, .driftMax = 4.0,
                  .spikeProb = 0.003, .spikeAmp = 0.06},
    },
    {
        ChannelConfig{.code = "V-101", .name = "Pump vibration",
                      .lowLimit = 0.0, .highLimit = 4.0},
        SimParams{.mid = 2.5, .amp = 1.0, .period = 7.0, .phase = 3.0,
                  .noise = 0.20, .ouSigma = 0.25, .ouTheta = 2.0,
                  .driftSigma = 0.02, .driftMax = 0.4,
                  .spikeProb = 0.006, .spikeAmp = 0.12},
    },
}};

const std::array<ChannelDefinition, 3> kDiscreteDefinitions{{
    {
        ChannelConfig{.code = "M-101", .name = "Pump M-101 running",
                      .lowLimit = 0.0, .highLimit = 1.0, .discrete = true},
        SimParams{.period = 30.0, .phase = 0.0},
    },
    {
        ChannelConfig{.code = "M-102", .name = "Pump M-102 running",
                      .lowLimit = 0.0, .highLimit = 1.0, .discrete = true},
        SimParams{.period = 30.0, .phase = 15.0},
    },
    {
        ChannelConfig{.code = "AL-01", .name = "Emergency stop loop",
                      .lowLimit = 0.0, .highLimit = 1.0, .discrete = true,
                      .alarmWhenOn = true},
        SimParams{.period = 47.0, .phase = 0.0},
    },
}};

void validateParams(const SimParams& params) {
    if (!std::isfinite(params.period) || params.period <= 0.0)
        throw std::invalid_argument("simulation period must be finite and positive");
}

} // namespace

TelemetryEmulator::TelemetryEmulator() {
    const auto append = [this](const ChannelDefinition& definition) {
        validateParams(definition.params);
        channels_.emplace_back(definition.channel);
        simulations_.push_back({definition.params, {}});
    };
    for (const auto& definition : kAnalogDefinitions)
        append(definition);
    for (const auto& definition : kDiscreteDefinitions)
        append(definition);
}

void TelemetryEmulator::update(double t) {
    if (!std::isfinite(t))
        throw std::invalid_argument("simulation time must be finite");
    if (channels_.size() != simulations_.size())
        throw std::logic_error("channel/simulation count mismatch");
    const double dt = started_ ? std::clamp(t - lastT_, 0.0, 1.0) : 0.0;
    lastT_ = t;
    started_ = true;
    const double sq = std::sqrt(dt);

    for (std::size_t i = 0; i < channels_.size(); ++i) {
        Channel& channel = channels_[i];
        Simulation& simulation = simulations_[i];
        const SimParams& params = simulation.params;
        SimState& state = simulation.state;
        if (!channel.discrete) {
            // Correlated Ornstein-Uhlenbeck noise and slow baseline drift.
            state.ou += -params.ouTheta * state.ou * dt +
                        params.ouSigma * sq * norm_(rng_);
            state.drift += params.driftSigma * sq * norm_(rng_);
            const double range = channel.highLimit - channel.lowLimit;
            const double driftMax = params.driftMax > 0.0
                ? params.driftMax : range * 0.1;
            state.drift = std::clamp(state.drift, -driftMax, driftMax);

            double value = params.mid + state.drift +
                           params.amp * std::sin(2.0 * kPi * t / params.period + params.phase) +
                           state.ou + params.noise * (2.0 * uni_(rng_) - 1.0);
            if (uni_(rng_) < params.spikeProb) {
                const double sign = uni_(rng_) < 0.5 ? -1.0 : 1.0;
                value += sign * params.spikeAmp * range *
                         (0.3 + 0.7 * uni_(rng_));
            }
            channel.value = value;
        } else if (channel.alarmWhenOn) {
            channel.value = std::fmod(t, params.period) < 1.5 ? 1.0 : 0.0;
        } else {
            double local = std::fmod(t + params.phase, params.period);
            if (local < 0.0)
                local += params.period;
            channel.value = local < 25.0 ? 1.0 : 0.0;
        }
    }
}

} // namespace asodu

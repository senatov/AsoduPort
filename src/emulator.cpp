#include "emulator.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

namespace asodu {
namespace {

constexpr double kPi = 3.14159265358979323846;

struct ChannelDefinition {
    ChannelConfig channel;
    SimParams params;
};

// Synthetic, physically plausible reactor telemetry around typical working
// points, not recorded plant history. mid/amp/noise/drift are raw ADC counts;
// canonical G8 profiles scale them to approximately 75 C, 4.1 bar, 120 flow,
// 60 % level, 1.95 vibration and 46.9 auxiliary units respectively. Each
// aggregate has independent periods, random streams and disturbance dynamics.
const std::array<ChannelDefinition, 6> kAnalogDefinitions{{
    {
        ChannelConfig{.code = "T-101", .name = "Reactor temperature",
                      .lowLimit = 60.0, .highLimit = 85.0},
        SimParams{.mid = 0.56, .amp = 0.012, .period = 23.7, .phase = 0.0,
                  .noise = 0.015, .rawRange = 0.5,
                  .ouSigma = 0.012, .ouTheta = 1.2,
                  .driftSigma = 0.006, .driftTheta = 0.03, .driftMax = 0.05,
                  .spikeProb = 0.02, .spikeAmp = 0.08, .spikeDecay = 0.8},
    },
    {
        ChannelConfig{.code = "P-101", .name = "Reactor pressure",
                      .lowLimit = 3.0, .highLimit = 5.5},
        SimParams{.mid = 0.42, .amp = 0.012, .period = 31.3, .phase = 1.0,
                  .noise = 0.008, .rawRange = 0.3,
                  .ouSigma = 0.018, .ouTheta = 1.5,
                  .driftSigma = 0.016, .driftTheta = 0.02, .driftMax = 0.10,
                  .spikeProb = 0.015, .spikeAmp = 0.10, .spikeDecay = 0.6},
    },
    {
        ChannelConfig{.code = "F-101", .name = "Feed flow",
                      .lowLimit = 80.0, .highLimit = 160.0},
        SimParams{.mid = 41.0, .amp = 1.2, .period = 19.1, .phase = 2.0,
                  .noise = 1.5, .rawRange = 50.0,
                  .ouSigma = 2.0, .ouTheta = 1.0,
                  .driftSigma = 0.9, .driftTheta = 0.025, .driftMax = 7.0,
                  .spikeProb = 0.05, .spikeAmp = 0.07, .spikeDecay = 1.4},
    },
    {
        ChannelConfig{.code = "L-101", .name = "Tank level",
                      .lowLimit = 40.0, .highLimit = 80.0},
        SimParams{.mid = 4.1, .amp = 0.10, .period = 37.9, .phase = 0.5,
                  .noise = 0.12, .rawRange = 5.0,
                  .ouSigma = 0.15, .ouTheta = 0.8,
                  .driftSigma = 0.06, .driftTheta = 0.015, .driftMax = 0.55,
                  .spikeProb = 0.02, .spikeAmp = 0.06, .spikeDecay = 0.35},
    },
    {
        ChannelConfig{.code = "V-101", .name = "Pump vibration",
                      .lowLimit = 0.0, .highLimit = 4.0},
        SimParams{.mid = 20.0, .amp = 1.0, .period = 5.3, .phase = 3.0,
                  .noise = 1.0, .rawRange = 40.0,
                  .ouSigma = 2.5, .ouTheta = 2.0,
                  .driftSigma = 0.55, .driftTheta = 0.04, .driftMax = 4.0,
                  .spikeProb = 0.08, .spikeAmp = 0.12, .spikeDecay = 2.5},
    },
    {
        ChannelConfig{.code = "X-101", .name = "Auxiliary process value",
                      .lowLimit = 35.0, .highLimit = 60.0},
        SimParams{.mid = 4.8, .amp = 0.06, .period = 27.7, .phase = 1.7,
                  .noise = 0.08, .rawRange = 3.0,
                  .ouSigma = 0.10, .ouTheta = 1.1,
                  .driftSigma = 0.05, .driftTheta = 0.02, .driftMax = 0.45,
                  .spikeProb = 0.025, .spikeAmp = 0.08, .spikeDecay = 0.7},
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

std::mt19937 makeChannelRng(std::uint32_t seed, std::size_t channelIndex) {
    std::seed_seq sequence{seed, static_cast<std::uint32_t>(channelIndex),
                           0x9e3779b9u, 0x85ebca6bu};
    return std::mt19937(sequence);
}

double advanceOrnsteinUhlenbeck(double value, double sigma, double theta,
                                double dt, double normal) {
    if (dt <= 0.0)
        return value;
    const double decay = std::exp(-theta * dt);
    const double innovation =
        sigma * std::sqrt(-std::expm1(-2.0 * theta * dt) / (2.0 * theta));
    return value * decay + innovation * normal;
}

void validateParams(const SimParams& params) {
    const double values[] = {
        params.mid,       params.amp,        params.period,
        params.phase,     params.noise,      params.rawRange,
        params.ouSigma,   params.ouTheta,    params.driftSigma,
        params.driftTheta, params.driftMax,   params.spikeProb,
        params.spikeAmp,  params.spikeDecay,
    };
    for (const double value : values) {
        if (!std::isfinite(value))
            throw std::invalid_argument("simulation parameter must be finite");
    }
    if (params.mid < 0.0 || params.amp < 0.0 || params.noise < 0.0 ||
        params.ouSigma < 0.0 || params.driftSigma < 0.0 ||
        params.driftMax < 0.0 || params.spikeAmp < 0.0) {
        throw std::invalid_argument("simulation amplitudes must be non-negative");
    }
    if (params.period <= 0.0 || params.rawRange <= 0.0 ||
        params.ouTheta <= 0.0 || params.driftTheta <= 0.0 ||
        params.spikeDecay <= 0.0) {
        throw std::invalid_argument(
            "simulation periods, ranges and decay rates must be positive");
    }
    if (params.spikeProb < 0.0 || params.spikeProb > 1.0)
        throw std::invalid_argument("simulation spike rate must be in [0, 1]");
}

} // namespace

TelemetryEmulator::Simulation::Simulation(const SimParams& params,
                                          std::uint32_t seed,
                                          std::size_t channelIndex)
    : params(params), rng(makeChannelRng(seed, channelIndex)) {}

TelemetryEmulator::TelemetryEmulator()
    : TelemetryEmulator(std::random_device{}()) {}

TelemetryEmulator::TelemetryEmulator(std::uint32_t seed) {
    const auto append = [this, seed](const ChannelDefinition& definition) {
        validateParams(definition.params);
        channels_.emplace_back(definition.channel);
        simulations_.emplace_back(definition.params, seed, simulations_.size());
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
    const double dt = started_ ? std::max(0.0, t - lastT_) : 0.0;
    lastT_ = t;
    started_ = true;

    for (std::size_t i = 0; i < channels_.size(); ++i) {
        Channel& channel = channels_[i];
        Simulation& simulation = simulations_[i];
        const SimParams& params = simulation.params;
        SimState& state = simulation.state;
        if (!channel.discrete) {
            if (dt > 0.0) {
                // Exact OU updates keep the statistics independent of frame rate.
                state.ou = advanceOrnsteinUhlenbeck(
                    state.ou, params.ouSigma, params.ouTheta, dt,
                    simulation.norm(simulation.rng));
                state.drift = advanceOrnsteinUhlenbeck(
                    state.drift, params.driftSigma, params.driftTheta, dt,
                    simulation.norm(simulation.rng));
                state.drift = std::clamp(state.drift, -params.driftMax,
                                         params.driftMax);
                state.spike *= std::exp(-params.spikeDecay * dt);

                const double spikeProbability =
                    -std::expm1(-params.spikeProb * dt);
                if (simulation.uni(simulation.rng) < spikeProbability) {
                    const double sign = simulation.uni(simulation.rng) < 0.5 ? -1.0 : 1.0;
                    state.spike +=
                        sign * params.spikeAmp * params.rawRange *
                        (0.3 + 0.7 * simulation.uni(simulation.rng));
                }
            }

            // A small private control-loop ripple remains, but stochastic
            // process dynamics dominate instead of six synchronized sine waves.
            const double angle = 2.0 * kPi * t / params.period + params.phase;
            const double ripple =
                params.amp *
                (std::sin(angle) +
                 0.35 * std::sin(angle * 1.618 + params.phase * 0.7));
            const double value =
                params.mid + state.drift + state.spike + state.ou + ripple +
                params.noise * (2.0 * simulation.uni(simulation.rng) - 1.0);
            // ADC counts are physically non-negative. Channel.value is
            // intentionally left to ProcessingEngine, the sole scaling owner.
            channel.rawValue = std::max(0.0, value);
        } else {
            double value = 0.0;
            if (channel.alarmWhenOn) {
                value = std::fmod(t, params.period) < 1.5 ? 1.0 : 0.0;
            } else {
                double local = std::fmod(t + params.phase, params.period);
                if (local < 0.0)
                    local += params.period;
                value = local < 25.0 ? 1.0 : 0.0;
            }
            channel.rawValue = value;
        }
    }
}

} // namespace asodu

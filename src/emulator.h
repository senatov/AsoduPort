#pragma once

#include <cmath>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace asodu {

// Tag definition used at the composition boundary. Channel itself is the
// mutable runtime DTO read by views and repositories.
struct ChannelConfig {
    std::string code;
    std::string name;
    double lowLimit = 0.0;
    double highLimit = 100.0;
    bool discrete = false;
    bool alarmWhenOn = false;
};

struct Channel {
    explicit Channel(ChannelConfig config)
        : code(std::move(config.code)),
          name(std::move(config.name)),
          lowLimit(config.lowLimit),
          highLimit(config.highLimit),
          discrete(config.discrete),
          alarmWhenOn(config.alarmWhenOn) {
        if (code.empty() || name.empty())
            throw std::invalid_argument("channel code and name must be non-empty");
        if (!std::isfinite(lowLimit) || !std::isfinite(highLimit) ||
            lowLimit >= highLimit)
            throw std::invalid_argument("channel limits must be finite and ordered");
    }

    std::string code;
    std::string name;
    double value = 0.0;       // engineering units (0/1 for discrete)
    double lowLimit = 0.0;    // lower setpoint (LRB in the original)
    double highLimit = 100.0; // upper setpoint (HRB in the original)
    bool discrete = false;
    bool alarmWhenOn = false;

    bool alarm() const {
        return discrete ? (alarmWhenOn && value > 0.5)
                        : (value < lowLimit || value > highLimit);
    }
};

// Configuration is separate from the mutable stochastic state.
struct SimParams {
    double mid = 0.0;
    double amp = 0.0;
    double period = 1.0;
    double phase = 0.0;
    double noise = 0.0;

    double ouSigma = 0.5;
    double ouTheta = 1.0;
    double driftSigma = 0.05;
    double driftMax = 1.0;
    double spikeProb = 0.004;
    double spikeAmp = 0.08;
};

struct SimState {
    double ou = 0.0;
    double drift = 0.0;
};

// Software telemetry source. Replaces hardware ADC / COM-port acquisition;
// no ADC hardware, serial ports, virtual disk, or resident DOS service is used.
class TelemetryEmulator {
public:
    TelemetryEmulator();

    // Advances the simulation to time t (seconds) and recomputes all values.
    void update(double t);

    const std::vector<Channel>& channels() const { return channels_; }

private:
    struct Simulation {
        SimParams params;
        SimState state;
    };

    std::vector<Channel> channels_;
    std::vector<Simulation> simulations_; // same size and order as channels_

    double lastT_ = 0.0;
    bool started_ = false;
    std::mt19937 rng_{std::random_device{}()};
    std::normal_distribution<double> norm_{0.0, 1.0};
    std::uniform_real_distribution<double> uni_{0.0, 1.0};
};

} // namespace asodu

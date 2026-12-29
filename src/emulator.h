#pragma once

#include <random>
#include <string>
#include <vector>

namespace asodu {

// One telemetered tag (analog or discrete), modeled after the original
// data structures VS01G08 (tag passport) and VS01C02 (current values)
// described in legacy/docs/manual_b.txt.
struct Channel {
    std::string code;         // tag code, e.g. "T-101"
    std::string name;         // human-readable name
    double value = 0.0;       // current value, engineering units (0/1 for discrete)
    double lowLimit = 0.0;    // lower setpoint (LRB in the original)
    double highLimit = 100.0; // upper setpoint (HRB in the original)
    bool discrete = false;    // discrete tag: value is 0 or 1
    bool alarmWhenOn = false; // discrete tag: ON state means alarm (e.g. emergency stop)

    bool alarm() const {
        return discrete ? (alarmWhenOn && value > 0.5)
                        : (value < lowLimit || value > highLimit);
    }
};

// Software telemetry source. Replaces the hardware ADC / COM-port
// subsystem of the original (legacy/comm): no ADC hardware, no serial
// ports and no "virtual disk" are required.
//
// Analog signals combine a slow sinusoidal component with fine
// stochasticity: correlated Ornstein-Uhlenbeck noise, a slow random
// baseline drift and rare short spikes, so the signal does not look
// like a perfectly predictable sine wave.
class TelemetryEmulator {
public:
    TelemetryEmulator();

    // Advances the simulation to time t (seconds) and recomputes all values.
    void update(double t);

    const std::vector<Channel>& channels() const { return channels_; }

private:
    struct Sim {
        double mid;    // baseline value
        double amp;    // sine amplitude
        double period; // oscillation period, seconds
        double phase;  // phase offset
        double noise;  // white noise amplitude (fine jitter)

        // Fine stochasticity parameters.
        double ouSigma = 0.5;   // Ornstein-Uhlenbeck noise intensity
        double ouTheta = 1.0;   // OU mean-reversion rate
        double driftSigma = 0.05; // baseline drift intensity
        double driftMax = 1.0;  // clamp for the baseline drift
        double spikeProb = 0.004; // probability of a spike per update
        double spikeAmp = 0.08; // spike amplitude, fraction of the range

        // Stochastic state.
        double ou = 0.0;    // Ornstein-Uhlenbeck state
        double drift = 0.0; // baseline drift state
    };

    std::vector<Channel> channels_;
    std::vector<Sim> sims_; // parallel to channels_

    double lastT_ = 0.0;
    bool started_ = false;
    std::mt19937 rng_{std::random_device{}()};
    std::normal_distribution<double> norm_{0.0, 1.0};
    std::uniform_real_distribution<double> uni_{0.0, 1.0};
};

} // namespace asodu

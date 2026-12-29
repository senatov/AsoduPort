#pragma once

#include "channel.h"

#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>

namespace asodu {

// Configuration is separate from the mutable stochastic state. All amplitudes
// are raw ADC counts; ProcessingEngine remains the sole G8 scaling owner.
struct SimParams {
    double mid = 0.0;
    double amp = 0.0;
    double period = 1.0;
    double phase = 0.0;
    double noise = 0.0;
    double rawRange = 1.0; // raw-count span used by drift/spike amplitudes

    double ouSigma = 0.5;
    double ouTheta = 1.0;
    double driftSigma = 0.05;
    double driftTheta = 0.05;
    double driftMax = 1.0;
    double spikeProb = 0.004; // expected events per second, not per frame
    double spikeAmp = 0.08;
    double spikeDecay = 1.0; // exponential decay rate per second
};

struct SimState {
    double ou = 0.0;
    double drift = 0.0;
    double spike = 0.0;
};

// Software raw-count telemetry source. Replaces hardware ADC / COM-port
// acquisition; ProcessingEngine converts these counts to engineering units.
// Demo view contract: indices 0..5 are T/P/F/L/V/X analog tags and 6..8 are
// M-101/M-102/AL-01 discrete tags; tests lock this order for menu/lamp mapping.
// No ADC hardware, serial ports, virtual disk, or resident DOS service is used.
class TelemetryEmulator {
public:
    TelemetryEmulator();
    // A fixed seed provides reproducible demos and independent channel streams
    // for correlation tests. The default constructor seeds from random_device.
    explicit TelemetryEmulator(std::uint32_t seed);

    // Advances the simulation to time t (seconds) and recomputes raw samples.
    void update(double t);

    std::vector<Channel>& channels() { return channels_; }
    const std::vector<Channel>& channels() const { return channels_; }

private:
    struct Simulation {
        Simulation(const SimParams& params, std::uint32_t seed,
                   std::size_t channelIndex);

        SimParams params;
        SimState state;
        std::mt19937 rng;
        std::normal_distribution<double> norm{0.0, 1.0};
        std::uniform_real_distribution<double> uni{0.0, 1.0};
    };

    std::vector<Channel> channels_;
    std::vector<Simulation> simulations_; // same size and order as channels_

    double lastT_ = 0.0;
    bool started_ = false;
};

} // namespace asodu

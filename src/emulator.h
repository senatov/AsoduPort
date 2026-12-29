#pragma once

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
        double noise;  // uniform noise amplitude
    };

    std::vector<Channel> channels_;
    std::vector<Sim> sims_; // parallel to channels_ for analog tags
};

} // namespace asodu

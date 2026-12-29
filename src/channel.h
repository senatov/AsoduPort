#pragma once

#include <cmath>
#include <stdexcept>
#include <string>
#include <utility>

namespace asodu {

struct AlarmState {
    bool processingValid = true;
    bool validity = false;
    bool regulation = false;
    bool rate = false;
    std::string error;

    bool any() const {
        return !processingValid || validity || regulation || rate;
    }
};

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
    double value = 0.0;        // processed engineering value
    double rawValue = 0.0;     // latest unfiltered emulator/acquisition value
    double filteredValue = 0.0; // previous filtered raw value for the next sample
    bool hasFilteredSample = false;
    double lowLimit = 0.0;     // numeric trend fallback and paired active limits
    double highLimit = 100.0;
    bool hasLowLimit = true;   // independent nullable active-setpoint presence
    bool hasHighLimit = true;
    bool discrete = false;
    bool alarmWhenOn = false;
    AlarmState alarms;

    bool alarm() const {
        return alarms.any() || (discrete && alarmWhenOn && value > 0.5);
    }
};

} // namespace asodu

#pragma once

#include <optional>

#include "CalibrationRequest.h"

// Inbound port for commands sent to this node (e.g. from the dashboard).
// Counterpart to Publisher, which only covers outbound traffic.
class CommandSource
{
public:
    virtual ~CommandSource() = default;

    // Non-blocking. Returns the pending calibration request, if any, and
    // consumes it - a second call returns std::nullopt until a new request
    // arrives.
    virtual std::optional<CalibrationRequest> takeCalibrationRequest() = 0;
};

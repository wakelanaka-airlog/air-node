#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

#include "CalibrationRequest.h"

// Outdoor air, used when the command payload is empty.
constexpr uint16_t kDefaultCalibrationTargetCo2Ppm = 425;

// Parses a calibration command payload: empty (-> default target) or a plain
// decimal CO2 ppm value within the SCD41's specified 400-5000 ppm range.
// Anything else is rejected. data need not be null-terminated.
std::optional<CalibrationRequest> parseCalibrationCommandPayload(const char* data, std::size_t length);

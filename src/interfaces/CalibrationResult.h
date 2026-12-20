#pragma once

#include <cstdint>

struct CalibrationResult
{
    uint64_t timestampUnixMillis;
    uint16_t targetCo2Ppm;
    bool success;
    // Correction the sensor applied; only meaningful when success is true.
    int16_t correctionPpm;
};

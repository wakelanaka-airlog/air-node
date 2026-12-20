#pragma once

#include <cstdint>

// A request to force-recalibrate the CO2 sensor (SCD41 FRC, datasheet
// section 3.7.1): the CO2 concentration the node is currently exposed to.
struct CalibrationRequest
{
    uint16_t targetCo2Ppm;
};

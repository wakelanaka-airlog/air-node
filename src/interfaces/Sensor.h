#pragma once

#include <cstdint>

#include "Measurement.h"

class Sensor
{
public:
    virtual ~Sensor() = default;

    virtual bool startPeriodicMeasurement() = 0;
    virtual bool stopPeriodicMeasurement() = 0;
    virtual bool isDataReady() = 0;
    virtual bool readMeasurement(Measurement& measurement) = 0;
    virtual bool setTemperatureOffset(float offsetCelsius) = 0;
    virtual bool setSensorAltitude(uint16_t altitudeMeters) = 0;
    // Must only be called with periodic measurement stopped, after the sensor
    // ran for > 3 minutes in air of constant CO2 concentration (datasheet
    // section 3.7.1). On success, correctionPpm holds the applied correction.
    virtual bool performForcedRecalibration(uint16_t targetCo2Ppm, int16_t& correctionPpm) = 0;
};

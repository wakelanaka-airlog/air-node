#pragma once

#include "CalibrationResult.h"
#include "Measurement.h"

class Publisher
{
public:
    virtual ~Publisher() = default;

    virtual bool publish(const Measurement& measurement) = 0;
    virtual bool publishCalibrationResult(const CalibrationResult& result) = 0;
};

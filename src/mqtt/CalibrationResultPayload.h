#pragma once

#include <cstddef>

#include "CalibrationResult.h"

bool formatCalibrationResultPayload(const CalibrationResult& result, char* buffer, std::size_t bufferSize,
                                    std::size_t& outLength);

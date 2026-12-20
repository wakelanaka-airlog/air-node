#include "mqtt/CalibrationResultPayload.h"

#include <cstdio>

bool formatCalibrationResultPayload(const CalibrationResult& result, char* buffer, const std::size_t bufferSize,
                                    std::size_t& outLength)
{
    const auto timestamp = static_cast<unsigned long long>(result.timestampUnixMillis);
    const int written = result.success
                            ? std::snprintf(buffer, bufferSize,
                                            "{\"timestamp\":%llu,\"targetCo2Ppm\":%u,\"success\":true,"
                                            "\"correctionPpm\":%d}",
                                            timestamp, result.targetCo2Ppm, result.correctionPpm)
                            : std::snprintf(buffer, bufferSize,
                                            "{\"timestamp\":%llu,\"targetCo2Ppm\":%u,\"success\":false,"
                                            "\"correctionPpm\":null}",
                                            timestamp, result.targetCo2Ppm);

    if (written < 0 || static_cast<std::size_t>(written) >= bufferSize)
    {
        return false;
    }

    outLength = static_cast<std::size_t>(written);
    return true;
}

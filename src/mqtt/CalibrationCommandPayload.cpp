#include "mqtt/CalibrationCommandPayload.h"

namespace
{
    // SCD41 specified CO2 accuracy range (datasheet, table 1).
    constexpr uint32_t kMinimumTargetCo2Ppm = 400;
    constexpr uint32_t kMaximumTargetCo2Ppm = 5000;
    constexpr std::size_t kMaximumDigits = 4;
}

std::optional<CalibrationRequest> parseCalibrationCommandPayload(const char* data, const std::size_t length)
{
    if (length == 0)
    {
        return CalibrationRequest{kDefaultCalibrationTargetCo2Ppm};
    }

    if (data == nullptr || length > kMaximumDigits)
    {
        return std::nullopt;
    }

    uint32_t value = 0;
    for (std::size_t i = 0; i < length; ++i)
    {
        if (data[i] < '0' || data[i] > '9')
        {
            return std::nullopt;
        }
        value = value * 10 + static_cast<uint32_t>(data[i] - '0');
    }

    if (value < kMinimumTargetCo2Ppm || value > kMaximumTargetCo2Ppm)
    {
        return std::nullopt;
    }

    return CalibrationRequest{static_cast<uint16_t>(value)};
}

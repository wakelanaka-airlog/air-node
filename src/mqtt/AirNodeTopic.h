#pragma once

#include <string>

namespace AirNodeTopic
{
    std::string measurementTopic(const std::string& room);

    std::string statusTopic(const std::string& room);

    // Subscribed by the node: payload is the target CO2 ppm.
    std::string calibrationCommandTopic(const std::string& room);

    // Published by the node: outcome of a forced recalibration.
    std::string calibrationResultTopic(const std::string& room);
}

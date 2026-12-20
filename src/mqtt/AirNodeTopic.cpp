#include "mqtt/AirNodeTopic.h"

namespace
{
    constexpr auto kTopicPrefix = "wakelanaka-airlog/air-node/";
}

std::string AirNodeTopic::measurementTopic(const std::string& room)
{
    return kTopicPrefix + room + "/measurement";
}

std::string AirNodeTopic::statusTopic(const std::string& room)
{
    return kTopicPrefix + room + "/status";
}

std::string AirNodeTopic::calibrationCommandTopic(const std::string& room)
{
    return kTopicPrefix + room + "/command/calibrate";
}

std::string AirNodeTopic::calibrationResultTopic(const std::string& room)
{
    return kTopicPrefix + room + "/calibration";
}

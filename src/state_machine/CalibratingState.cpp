#include "CalibratingState.h"

#include "InitState.h"
#include "Node.h"

#include <cstdio>

CalibratingState& CalibratingState::getInstance()
{
    static CalibratingState instance;
    return instance;
}

void CalibratingState::enter(Node& node)
{
    node.getLogger().info("Entering CalibratingState");
}

void CalibratingState::process(Node& node)
{
    const uint16_t targetCo2Ppm = node.getCalibrationRequest().targetCo2Ppm;

    // Datasheet 3.7.1: stop periodic measurement and wait 500 ms (done by
    // stopPeriodicMeasurement) before perform_forced_recalibration.
    node.getSensor().stopPeriodicMeasurement();

    int16_t correctionPpm = 0;
    const bool success = node.getSensor().performForcedRecalibration(targetCo2Ppm, correctionPpm);

    char message[96];
    if (success)
    {
        std::snprintf(message, sizeof(message), "Forced recalibration to %u ppm applied a correction of %d ppm",
                      targetCo2Ppm, correctionPpm);
        node.getLogger().info(message);
    }
    else
    {
        std::snprintf(message, sizeof(message), "Forced recalibration to %u ppm failed", targetCo2Ppm);
        node.getLogger().error(message);
    }

    const CalibrationResult result{node.getClock().nowUnixMillis(), targetCo2Ppm, success, success ? correctionPpm : int16_t{0}};
    if (!node.getPublisher().publishCalibrationResult(result))
    {
        node.getLogger().error("Failed to publish calibration result");
    }

    // Measurement is stopped either way - InitState re-applies the sensor
    // settings, restarts measurement and the post-restart settling window.
    node.transitionTo(InitState::getInstance());
}

void CalibratingState::exit(Node& node)
{
    node.getLogger().info("Exit CalibratingState");
}

#pragma once

#include <cstdint>

#include "CalibrationRequest.h"
#include "Clock.h"
#include "CommandSource.h"
#include "Logger.h"
#include "Measurement.h"
#include "NodeState.h"
#include "Publisher.h"
#include "Sensor.h"
#include "MeasurementStore.h"

class Node
{
public:
    Node(Sensor& sensor, Publisher& publisher, Clock& clock, Logger& logger, MeasurementStore& store,
         CommandSource& commandSource, NodeState& initialState, float temperatureOffsetCelsius = 4.f, uint16_t sensorAltitudeMeters = 0);

    void process();
    void transitionTo(NodeState& state);
    [[nodiscard]] NodeState* getState() const;
    [[nodiscard]] Sensor& getSensor() const;
    [[nodiscard]] Publisher& getPublisher() const;
    [[nodiscard]] Clock& getClock() const;
    [[nodiscard]] Logger& getLogger() const;
    void setMeasurement(const Measurement& measurement);
    [[nodiscard]] const Measurement& getMeasurement() const;
    [[nodiscard]] MeasurementStore& getMeasurementStore() const;
    [[nodiscard]] CommandSource& getCommandSource() const;
    void setCalibrationRequest(const CalibrationRequest& request);
    [[nodiscard]] const CalibrationRequest& getCalibrationRequest() const;
    void setLastRestartTime(uint64_t timestampUnixMillis);
    [[nodiscard]] uint64_t getLastRestartTime() const;
    [[nodiscard]] float getTemperatureOffsetCelsius() const;
    [[nodiscard]] uint16_t getSensorAltitudeMeters() const;

private:
    Sensor& sensor_;
    Publisher& publisher_;
    Clock& clock_;
    Logger& logger_;
    NodeState* state_;
    MeasurementStore& store_;
    CommandSource& commandSource_;
    Measurement measurement_;
    CalibrationRequest calibrationRequest_{};
    uint64_t lastRestartTimeUnixMillis_ = 0;
    float temperatureOffsetCelsius_;
    uint16_t sensorAltitudeMeters_;
};

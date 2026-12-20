#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "ErrorState.h"
#include "IdleState.h"
#include "InitState.h"
#include "Node.h"
#include "support/NullDoubles.h"

namespace
{
    class FakeSensor : public Sensor
    {
    public:
        bool startPeriodicMeasurement() override
        {
            ++startPeriodicMeasurementCount;
            callOrder.push_back("start");
            return startPeriodicMeasurementResult;
        }

        bool stopPeriodicMeasurement() override
        {
            ++stopPeriodicMeasurementCount;
            callOrder.push_back("stop");
            return stopPeriodicMeasurementResult;
        }

        bool isDataReady() override
        {
            return false;
        }

        bool readMeasurement(Measurement&) override
        {
            return false;
        }

        bool setTemperatureOffset(float offsetCelsius) override
        {
            ++setTemperatureOffsetCount;
            lastTemperatureOffsetCelsius = offsetCelsius;
            callOrder.push_back("setTemperatureOffset");
            return setTemperatureOffsetResult;
        }

        bool setSensorAltitude(uint16_t altitudeMeters) override
        {
            ++setSensorAltitudeCount;
            lastSensorAltitudeMeters = altitudeMeters;
            callOrder.push_back("setSensorAltitude");
            return setSensorAltitudeResult;
        }

        bool performForcedRecalibration(uint16_t, int16_t&) override
        {
            return false;
        }

        int startPeriodicMeasurementCount = 0;
        bool startPeriodicMeasurementResult = true;
        int stopPeriodicMeasurementCount = 0;
        bool stopPeriodicMeasurementResult = true;
        int setTemperatureOffsetCount = 0;
        bool setTemperatureOffsetResult = true;
        float lastTemperatureOffsetCelsius = 0.f;
        int setSensorAltitudeCount = 0;
        bool setSensorAltitudeResult = true;
        uint16_t lastSensorAltitudeMeters = 0;
        std::vector<std::string> callOrder;
    };

    class FakeLogger : public Logger
    {
    public:
        void info(const char* message) override
        {
            ++infoCount;
            lastInfoMessage = message ? message : "";
        }

        void error(const char*) override
        {
        }

        int infoCount = 0;
        std::string lastInfoMessage;
    };
}

TEST(InitStateTest, ProcessStartsPeriodicMeasurement)
{
    FakeSensor sensor;
    NullPublisher publisher;
    FixedClock clock;
    NullLogger logger;
    NullMeasurementStore store;
    NullCommandSource commandSource;
    Node node(sensor, publisher, clock, logger, store, commandSource, InitState::getInstance());

    node.process();

    EXPECT_EQ(sensor.startPeriodicMeasurementCount, 1);
}

TEST(InitStateTest, ProcessStopsPeriodicMeasurement)
{
    FakeSensor sensor;
    NullPublisher publisher;
    FixedClock clock;
    NullLogger logger;
    NullMeasurementStore store;
    NullCommandSource commandSource;
    Node node(sensor, publisher, clock, logger, store, commandSource, InitState::getInstance());

    node.process();

    EXPECT_EQ(sensor.stopPeriodicMeasurementCount, 1);
}

TEST(InitStateTest, ProcessStopsBeforeStarting)
{
    FakeSensor sensor;
    NullPublisher publisher;
    FixedClock clock;
    NullLogger logger;
    NullMeasurementStore store;
    NullCommandSource commandSource;
    Node node(sensor, publisher, clock, logger, store, commandSource, InitState::getInstance());

    node.process();

    ASSERT_EQ(sensor.callOrder.size(), 4u);
    EXPECT_EQ(sensor.callOrder.front(), "stop");
    EXPECT_EQ(sensor.callOrder.back(), "start");
}

TEST(InitStateTest, ProcessSetsTemperatureOffset)
{
    FakeSensor sensor;
    NullPublisher publisher;
    FixedClock clock;
    NullLogger logger;
    NullMeasurementStore store;
    NullCommandSource commandSource;
    Node node(sensor, publisher, clock, logger, store, commandSource, InitState::getInstance(), 1.5f);

    node.process();

    EXPECT_EQ(sensor.setTemperatureOffsetCount, 1);
    EXPECT_FLOAT_EQ(sensor.lastTemperatureOffsetCelsius, 1.5f);
}

TEST(InitStateTest, ProcessSetsTemperatureOffsetAfterStopAndBeforeStart)
{
    FakeSensor sensor;
    NullPublisher publisher;
    FixedClock clock;
    NullLogger logger;
    NullMeasurementStore store;
    NullCommandSource commandSource;
    Node node(sensor, publisher, clock, logger, store, commandSource, InitState::getInstance());

    node.process();

    ASSERT_EQ(sensor.callOrder.size(), 4u);
    EXPECT_EQ(sensor.callOrder[0], "stop");
    EXPECT_EQ(sensor.callOrder[1], "setTemperatureOffset");
    EXPECT_EQ(sensor.callOrder.back(), "start");
}

TEST(InitStateTest, ProcessSetsSensorAltitude)
{
    FakeSensor sensor;
    NullPublisher publisher;
    FixedClock clock;
    NullLogger logger;
    NullMeasurementStore store;
    NullCommandSource commandSource;
    Node node(sensor, publisher, clock, logger, store, commandSource, InitState::getInstance(), 4.f, 414);

    node.process();

    EXPECT_EQ(sensor.setSensorAltitudeCount, 1);
    EXPECT_EQ(sensor.lastSensorAltitudeMeters, 414);
}

TEST(InitStateTest, ProcessSetsSensorAltitudeAfterStopAndBeforeStart)
{
    // The SCD41 only accepts settings in idle mode (datasheet section 3.6).
    FakeSensor sensor;
    NullPublisher publisher;
    FixedClock clock;
    NullLogger logger;
    NullMeasurementStore store;
    NullCommandSource commandSource;
    Node node(sensor, publisher, clock, logger, store, commandSource, InitState::getInstance());

    node.process();

    ASSERT_EQ(sensor.callOrder.size(), 4u);
    EXPECT_EQ(sensor.callOrder[0], "stop");
    EXPECT_EQ(sensor.callOrder[2], "setSensorAltitude");
    EXPECT_EQ(sensor.callOrder[3], "start");
}

TEST(InitStateTest, ProcessTransitionsToIdleOnSuccess)
{
    FakeSensor sensor;
    NullPublisher publisher;
    FixedClock clock;
    NullLogger logger;
    NullMeasurementStore store;
    sensor.startPeriodicMeasurementResult = true;
    NullCommandSource commandSource;
    Node node(sensor, publisher, clock, logger, store, commandSource, InitState::getInstance());

    node.process();

    EXPECT_EQ(node.getState(), &IdleState::getInstance());
}

TEST(InitStateTest, ProcessSeedsLastRestartTimeOnSuccess)
{
    FakeSensor sensor;
    NullPublisher publisher;
    FixedClock clock;
    clock.currentTime = 1738156800000ULL;
    NullLogger logger;
    NullMeasurementStore store;
    sensor.startPeriodicMeasurementResult = true;
    NullCommandSource commandSource;
    Node node(sensor, publisher, clock, logger, store, commandSource, InitState::getInstance());

    node.process();

    EXPECT_EQ(node.getLastRestartTime(), 1738156800000ULL);
}

TEST(InitStateTest, ProcessDoesNotSeedLastRestartTimeOnFailure)
{
    FakeSensor sensor;
    NullPublisher publisher;
    FixedClock clock;
    clock.currentTime = 1738156800000ULL;
    NullLogger logger;
    NullMeasurementStore store;
    sensor.startPeriodicMeasurementResult = false;
    NullCommandSource commandSource;
    Node node(sensor, publisher, clock, logger, store, commandSource, InitState::getInstance());
    node.setLastRestartTime(123);

    node.process();

    EXPECT_EQ(node.getLastRestartTime(), 123ULL);
}

TEST(InitStateTest, ProcessTransitionsToErrorOnFailure)
{
    FakeSensor sensor;
    NullPublisher publisher;
    FixedClock clock;
    NullLogger logger;
    NullMeasurementStore store;
    sensor.startPeriodicMeasurementResult = false;
    NullCommandSource commandSource;
    Node node(sensor, publisher, clock, logger, store, commandSource, InitState::getInstance());

    node.process();

    EXPECT_EQ(node.getState(), &ErrorState::getInstance());
}

TEST(InitStateTest, EnterLogsInfo)
{
    FakeSensor sensor;
    NullPublisher publisher;
    FixedClock clock;
    FakeLogger logger;
    NullMeasurementStore store;
    NullCommandSource commandSource;
    Node node(sensor, publisher, clock, logger, store, commandSource, InitState::getInstance());

    InitState::getInstance().enter(node);

    EXPECT_EQ(logger.infoCount, 1);
    EXPECT_FALSE(logger.lastInfoMessage.empty());
}

TEST(InitStateTest, ExitLogsInfo)
{
    FakeSensor sensor;
    NullPublisher publisher;
    FixedClock clock;
    FakeLogger logger;
    NullMeasurementStore store;
    NullCommandSource commandSource;
    Node node(sensor, publisher, clock, logger, store, commandSource, InitState::getInstance());

    InitState::getInstance().exit(node);

    EXPECT_EQ(logger.infoCount, 1);
    EXPECT_FALSE(logger.lastInfoMessage.empty());
}

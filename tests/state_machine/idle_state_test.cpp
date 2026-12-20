#include <gtest/gtest.h>

#include <string>

#include "CalibratingState.h"
#include "IdleState.h"
#include "Node.h"
#include "ReadingState.h"
#include "support/NullDoubles.h"

namespace
{
    class FakeCommandSource : public CommandSource
    {
    public:
        std::optional<CalibrationRequest> takeCalibrationRequest() override
        {
            ++takeCount;
            auto request = pending;
            pending.reset();
            return request;
        }

        std::optional<CalibrationRequest> pending;
        int takeCount = 0;
    };

    class FakeSensor : public Sensor
    {
    public:
        bool startPeriodicMeasurement() override
        {
            return true;
        }

        bool stopPeriodicMeasurement() override
        {
            return true;
        }

        bool isDataReady() override
        {
            ++isDataReadyCount;
            return isDataReadyResult;
        }

        bool readMeasurement(Measurement&) override
        {
            return false;
        }

        bool setTemperatureOffset(float) override
        {
            return true;
        }

        bool setSensorAltitude(uint16_t) override
        {
            return true;
        }

        bool performForcedRecalibration(uint16_t, int16_t&) override
        {
            return false;
        }

        int isDataReadyCount = 0;
        bool isDataReadyResult = false;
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

TEST(IdleStateTest, ProcessChecksDataReady)
{
    FakeSensor sensor;
    NullPublisher publisher;
    FixedClock clock;
    NullLogger logger;
    NullMeasurementStore store;
    NullCommandSource commandSource;
    Node node(sensor, publisher, clock, logger, store, commandSource, IdleState::getInstance());

    node.process();

    EXPECT_EQ(sensor.isDataReadyCount, 1);
}

TEST(IdleStateTest, ProcessTransitionsToReadingWhenDataIsReadyOnFirstEverCheck)
{
    FakeSensor sensor;
    NullPublisher publisher;
    FixedClock clock;
    clock.currentTime = 2000000000000ULL;
    NullLogger logger;
    NullMeasurementStore store;
    sensor.isDataReadyResult = true;
    NullCommandSource commandSource;
    Node node(sensor, publisher, clock, logger, store, commandSource, IdleState::getInstance());

    node.process();

    EXPECT_EQ(node.getState(), &ReadingState::getInstance());
}

TEST(IdleStateTest, ProcessStaysInIdleWhileSensorIsStillSettling)
{
    FakeSensor sensor;
    NullPublisher publisher;
    FixedClock clock;
    clock.currentTime = 2000000000000ULL;
    NullLogger logger;
    NullMeasurementStore store;
    sensor.isDataReadyResult = true;
    NullCommandSource commandSource;
    Node node(sensor, publisher, clock, logger, store, commandSource, IdleState::getInstance());
    node.setLastRestartTime(clock.currentTime - 300000ULL); // 5 minutes ago

    node.process();

    EXPECT_EQ(node.getState(), &IdleState::getInstance());
}

TEST(IdleStateTest, ProcessTransitionsToReadingOnceSensorHasSettled)
{
    FakeSensor sensor;
    NullPublisher publisher;
    FixedClock clock;
    clock.currentTime = 2000000000000ULL;
    NullLogger logger;
    NullMeasurementStore store;
    sensor.isDataReadyResult = true;
    NullCommandSource commandSource;
    Node node(sensor, publisher, clock, logger, store, commandSource, IdleState::getInstance());
    node.setLastRestartTime(clock.currentTime - 660000ULL); // 11 minutes ago

    node.process();

    EXPECT_EQ(node.getState(), &ReadingState::getInstance());
}

TEST(IdleStateTest, ProcessStaysInIdleWhenClockStepsBackward)
{
    FakeSensor sensor;
    NullPublisher publisher;
    FixedClock clock;
    NullLogger logger;
    NullMeasurementStore store;
    sensor.isDataReadyResult = true;
    NullCommandSource commandSource;
    Node node(sensor, publisher, clock, logger, store, commandSource, IdleState::getInstance());
    node.setLastRestartTime(5000000ULL);
    clock.currentTime = 4000000ULL; // clock stepped backward, e.g. an SNTP resync correction

    node.process();

    EXPECT_EQ(node.getState(), &IdleState::getInstance());
}

TEST(IdleStateTest, ProcessResetsLastRestartTimeToNowWhenClockStepsBackward)
{
    FakeSensor sensor;
    NullPublisher publisher;
    FixedClock clock;
    NullLogger logger;
    NullMeasurementStore store;
    sensor.isDataReadyResult = true;
    NullCommandSource commandSource;
    Node node(sensor, publisher, clock, logger, store, commandSource, IdleState::getInstance());
    node.setLastRestartTime(5000000ULL);
    clock.currentTime = 4000000ULL;

    node.process();

    EXPECT_EQ(node.getLastRestartTime(), 4000000ULL);
}

TEST(IdleStateTest, ProcessTransitionsToReadingAfterFullSettlingDelayFollowingClockStepBackward)
{
    FakeSensor sensor;
    NullPublisher publisher;
    FixedClock clock;
    NullLogger logger;
    NullMeasurementStore store;
    sensor.isDataReadyResult = true;
    NullCommandSource commandSource;
    Node node(sensor, publisher, clock, logger, store, commandSource, IdleState::getInstance());
    node.setLastRestartTime(5000000ULL);
    clock.currentTime = 4000000ULL; // clock steps backward, absorbed without transitioning
    node.process();

    clock.currentTime = 4000000ULL + 10 * 60 * 1000; // full settling delay elapses from the new baseline
    node.process();

    EXPECT_EQ(node.getState(), &ReadingState::getInstance());
}

TEST(IdleStateTest, ProcessStaysInIdleWhenDataIsNotReady)
{
    FakeSensor sensor;
    NullPublisher publisher;
    FixedClock clock;
    NullLogger logger;
    NullMeasurementStore store;
    sensor.isDataReadyResult = false;
    NullCommandSource commandSource;
    Node node(sensor, publisher, clock, logger, store, commandSource, IdleState::getInstance());

    node.process();

    EXPECT_EQ(node.getState(), &IdleState::getInstance());
}

TEST(IdleStateTest, EnterLogsInfo)
{
    FakeSensor sensor;
    NullPublisher publisher;
    FixedClock clock;
    FakeLogger logger;
    NullMeasurementStore store;
    NullCommandSource commandSource;
    Node node(sensor, publisher, clock, logger, store, commandSource, IdleState::getInstance());

    IdleState::getInstance().enter(node);

    EXPECT_EQ(logger.infoCount, 1);
    EXPECT_FALSE(logger.lastInfoMessage.empty());
}

TEST(IdleStateTest, ExitLogsInfo)
{
    FakeSensor sensor;
    NullPublisher publisher;
    FixedClock clock;
    FakeLogger logger;
    NullMeasurementStore store;
    NullCommandSource commandSource;
    Node node(sensor, publisher, clock, logger, store, commandSource, IdleState::getInstance());

    IdleState::getInstance().exit(node);

    EXPECT_EQ(logger.infoCount, 1);
    EXPECT_FALSE(logger.lastInfoMessage.empty());
}

namespace
{
    // FRC requires > 3 minutes of periodic measurement (datasheet 3.7.1).
    constexpr uint64_t kNow = 2000000000000ULL;
    constexpr uint64_t kThreeMinutesMs = 3 * 60 * 1000;
}

TEST(IdleStateTest, ProcessTransitionsToCalibratingWhenRequestedAfterSensorRanThreeMinutes)
{
    FakeSensor sensor;
    NullPublisher publisher;
    FixedClock clock;
    clock.currentTime = kNow;
    NullLogger logger;
    NullMeasurementStore store;
    FakeCommandSource commandSource;
    commandSource.pending = CalibrationRequest{430};
    Node node(sensor, publisher, clock, logger, store, commandSource, IdleState::getInstance());
    node.setLastRestartTime(kNow - kThreeMinutesMs);

    node.process();

    EXPECT_EQ(node.getState(), &CalibratingState::getInstance());
    EXPECT_EQ(node.getCalibrationRequest().targetCo2Ppm, 430);
}

TEST(IdleStateTest, CalibrationTakesPrecedenceOverReadyMeasurement)
{
    FakeSensor sensor;
    sensor.isDataReadyResult = true;
    NullPublisher publisher;
    FixedClock clock;
    clock.currentTime = kNow;
    NullLogger logger;
    NullMeasurementStore store;
    FakeCommandSource commandSource;
    commandSource.pending = CalibrationRequest{425};
    Node node(sensor, publisher, clock, logger, store, commandSource, IdleState::getInstance());

    node.process();

    EXPECT_EQ(node.getState(), &CalibratingState::getInstance());
}

TEST(IdleStateTest, ProcessLeavesCalibrationRequestPendingWhileSensorRanLessThanThreeMinutes)
{
    FakeSensor sensor;
    NullPublisher publisher;
    FixedClock clock;
    clock.currentTime = kNow;
    NullLogger logger;
    NullMeasurementStore store;
    FakeCommandSource commandSource;
    commandSource.pending = CalibrationRequest{425};
    Node node(sensor, publisher, clock, logger, store, commandSource, IdleState::getInstance());
    node.setLastRestartTime(kNow - kThreeMinutesMs + 1);

    node.process();

    EXPECT_EQ(node.getState(), &IdleState::getInstance());
    EXPECT_EQ(commandSource.takeCount, 0);
    EXPECT_TRUE(commandSource.pending.has_value());
}

TEST(IdleStateTest, ProcessDoesNotTakeCalibrationRequestWhenClockSteppedBackward)
{
    FakeSensor sensor;
    NullPublisher publisher;
    FixedClock clock;
    clock.currentTime = kNow;
    NullLogger logger;
    NullMeasurementStore store;
    FakeCommandSource commandSource;
    commandSource.pending = CalibrationRequest{425};
    Node node(sensor, publisher, clock, logger, store, commandSource, IdleState::getInstance());
    node.setLastRestartTime(kNow + 1);

    node.process();

    EXPECT_EQ(node.getState(), &IdleState::getInstance());
    EXPECT_EQ(commandSource.takeCount, 0);
}

TEST(IdleStateTest, ProcessStaysInIdleWithoutCalibrationRequest)
{
    FakeSensor sensor;
    NullPublisher publisher;
    FixedClock clock;
    clock.currentTime = kNow;
    NullLogger logger;
    NullMeasurementStore store;
    FakeCommandSource commandSource;
    Node node(sensor, publisher, clock, logger, store, commandSource, IdleState::getInstance());

    node.process();

    EXPECT_EQ(node.getState(), &IdleState::getInstance());
    EXPECT_EQ(commandSource.takeCount, 1);
}

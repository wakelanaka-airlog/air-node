#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "CalibratingState.h"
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
            callOrder.push_back("start");
            return true;
        }

        bool stopPeriodicMeasurement() override
        {
            callOrder.push_back("stop");
            return true;
        }

        bool isDataReady() override
        {
            return false;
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

        bool performForcedRecalibration(uint16_t targetCo2Ppm, int16_t& correctionPpm) override
        {
            callOrder.push_back("frc");
            ++frcCount;
            lastTargetCo2Ppm = targetCo2Ppm;
            correctionPpm = correctionToReturn;
            return frcResult;
        }

        std::vector<std::string> callOrder;
        int frcCount = 0;
        uint16_t lastTargetCo2Ppm = 0;
        int16_t correctionToReturn = 0;
        bool frcResult = true;
    };

    class FakePublisher : public Publisher
    {
    public:
        bool publish(const Measurement&) override
        {
            return true;
        }

        bool publishCalibrationResult(const CalibrationResult& result) override
        {
            ++resultCount;
            lastResult = result;
            return publishResult;
        }

        int resultCount = 0;
        CalibrationResult lastResult{};
        bool publishResult = true;
    };

    class FakeLogger : public Logger
    {
    public:
        void info(const char* message) override
        {
            infoMessages.emplace_back(message ? message : "");
        }

        void error(const char* message) override
        {
            errorMessages.emplace_back(message ? message : "");
        }

        std::vector<std::string> infoMessages;
        std::vector<std::string> errorMessages;
    };

    struct Fixture
    {
        FakeSensor sensor;
        FakePublisher publisher;
        FixedClock clock;
        FakeLogger logger;
        NullMeasurementStore store;
        NullCommandSource commandSource;
        Node node{sensor, publisher, clock, logger, store, commandSource, CalibratingState::getInstance()};

        Fixture()
        {
            clock.currentTime = 1738156800000ULL;
            node.setCalibrationRequest(CalibrationRequest{430});
        }
    };
}

TEST(CalibratingStateTest, ProcessStopsMeasurementBeforeRecalibrating)
{
    // Datasheet 3.7.1: stop periodic measurement (and wait 500 ms, done by
    // stopPeriodicMeasurement itself) before perform_forced_recalibration.
    Fixture f;

    f.node.process();

    ASSERT_GE(f.sensor.callOrder.size(), 2u);
    EXPECT_EQ(f.sensor.callOrder[0], "stop");
    EXPECT_EQ(f.sensor.callOrder[1], "frc");
}

TEST(CalibratingStateTest, ProcessRecalibratesToRequestedTarget)
{
    Fixture f;

    f.node.process();

    EXPECT_EQ(f.sensor.frcCount, 1);
    EXPECT_EQ(f.sensor.lastTargetCo2Ppm, 430);
}

TEST(CalibratingStateTest, ProcessPublishesSuccessfulResult)
{
    Fixture f;
    f.sensor.correctionToReturn = -50;

    f.node.process();

    ASSERT_EQ(f.publisher.resultCount, 1);
    EXPECT_EQ(f.publisher.lastResult.timestampUnixMillis, 1738156800000ULL);
    EXPECT_EQ(f.publisher.lastResult.targetCo2Ppm, 430);
    EXPECT_TRUE(f.publisher.lastResult.success);
    EXPECT_EQ(f.publisher.lastResult.correctionPpm, -50);
}

TEST(CalibratingStateTest, ProcessPublishesFailedResultAndLogsError)
{
    Fixture f;
    f.sensor.frcResult = false;

    f.node.process();

    ASSERT_EQ(f.publisher.resultCount, 1);
    EXPECT_FALSE(f.publisher.lastResult.success);
    EXPECT_FALSE(f.logger.errorMessages.empty());
}

TEST(CalibratingStateTest, ProcessLogsErrorWhenResultCannotBePublished)
{
    Fixture f;
    f.publisher.publishResult = false;

    f.node.process();

    EXPECT_FALSE(f.logger.errorMessages.empty());
}

TEST(CalibratingStateTest, ProcessRestartsThroughInitOnSuccess)
{
    // Measurement was stopped for the FRC; InitState re-applies the sensor
    // settings, restarts measurement and the post-restart settling window.
    Fixture f;

    f.node.process();

    EXPECT_EQ(f.node.getState(), &InitState::getInstance());
}

TEST(CalibratingStateTest, ProcessRestartsThroughInitOnFailure)
{
    Fixture f;
    f.sensor.frcResult = false;

    f.node.process();

    EXPECT_EQ(f.node.getState(), &InitState::getInstance());
}

TEST(CalibratingStateTest, EnterLogsInfo)
{
    Fixture f;

    CalibratingState::getInstance().enter(f.node);

    EXPECT_EQ(f.logger.infoMessages.size(), 1u);
}

TEST(CalibratingStateTest, ExitLogsInfo)
{
    Fixture f;

    CalibratingState::getInstance().exit(f.node);

    EXPECT_EQ(f.logger.infoMessages.size(), 1u);
}

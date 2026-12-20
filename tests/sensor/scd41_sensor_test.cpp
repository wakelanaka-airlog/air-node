#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

#include "Scd41Sensor.h"

namespace
{
    uint8_t sensirionCrc8(const uint8_t* data, size_t length)
    {
        uint8_t crc = 0xFF;
        for (size_t i = 0; i < length; ++i)
        {
            crc ^= data[i];
            for (int bit = 0; bit < 8; ++bit)
            {
                crc = (crc & 0x80) ? static_cast<uint8_t>((crc << 1) ^ 0x31) : static_cast<uint8_t>(crc << 1);
            }
        }
        return crc;
    }

    std::vector<uint8_t> makeFrame(uint8_t high, uint8_t low)
    {
        const uint8_t data[] = {high, low};
        return {high, low, sensirionCrc8(data, 2)};
    }

    class FakeI2cBus : public I2cBus
    {
    public:
        bool write(uint8_t address, const uint8_t* data, size_t length) override
        {
            ++writeCount;
            lastWriteAddress = address;
            lastWriteData.assign(data, data + length);
            return writeResult;
        }

        bool read(uint8_t address, uint8_t* buffer, size_t length) override
        {
            ++readCount;
            lastReadAddress = address;
            lastReadLength = length;
            for (size_t i = 0; i < length && i < readData.size(); ++i)
            {
                buffer[i] = readData[i];
            }
            return readResult;
        }

        int writeCount = 0;
        bool writeResult = true;
        uint8_t lastWriteAddress = 0;
        std::vector<uint8_t> lastWriteData;

        int readCount = 0;
        bool readResult = true;
        uint8_t lastReadAddress = 0;
        size_t lastReadLength = 0;
        std::vector<uint8_t> readData;
    };

    class FakeDelay : public Delay
    {
    public:
        void delayMs(uint32_t milliseconds) override
        {
            ++callCount;
            lastMilliseconds = milliseconds;
        }

        int callCount = 0;
        uint32_t lastMilliseconds = 0;
    };
}

TEST(Scd41SensorTest, StartPeriodicMeasurementSendsLowPowerCommand)
{
    FakeI2cBus bus;
    FakeDelay delay;
    Scd41Sensor sensor(bus, delay);

    sensor.startPeriodicMeasurement();

    EXPECT_EQ(bus.writeCount, 1);
    EXPECT_EQ(bus.lastWriteAddress, Scd41Sensor::i2cAddress);
    ASSERT_EQ(bus.lastWriteData.size(), 2u);
    EXPECT_EQ(bus.lastWriteData[0], 0x21);
    EXPECT_EQ(bus.lastWriteData[1], 0xAC);
}

TEST(Scd41SensorTest, StopPeriodicMeasurementSendsCorrectCommand)
{
    FakeI2cBus bus;
    FakeDelay delay;
    Scd41Sensor sensor(bus, delay);

    sensor.stopPeriodicMeasurement();

    EXPECT_EQ(bus.writeCount, 1);
    EXPECT_EQ(bus.lastWriteAddress, Scd41Sensor::i2cAddress);
    ASSERT_EQ(bus.lastWriteData.size(), 2u);
    EXPECT_EQ(bus.lastWriteData[0], 0x3F);
    EXPECT_EQ(bus.lastWriteData[1], 0x86);
}

TEST(Scd41SensorTest, StopPeriodicMeasurementDelaysForSensorToSettle)
{
    FakeI2cBus bus;
    FakeDelay delay;
    Scd41Sensor sensor(bus, delay);

    sensor.stopPeriodicMeasurement();

    EXPECT_EQ(delay.callCount, 1);
    EXPECT_EQ(delay.lastMilliseconds, 500u);
}

TEST(Scd41SensorTest, StopPeriodicMeasurementReturnsTrueOnSuccessfulWrite)
{
    FakeI2cBus bus;
    FakeDelay delay;
    bus.writeResult = true;
    Scd41Sensor sensor(bus, delay);

    EXPECT_TRUE(sensor.stopPeriodicMeasurement());
}

TEST(Scd41SensorTest, StopPeriodicMeasurementReturnsFalseOnFailedWrite)
{
    FakeI2cBus bus;
    FakeDelay delay;
    bus.writeResult = false;
    Scd41Sensor sensor(bus, delay);

    EXPECT_FALSE(sensor.stopPeriodicMeasurement());
}

TEST(Scd41SensorTest, IsDataReadySendsCorrectCommand)
{
    FakeI2cBus bus;
    FakeDelay delay;
    bus.readData = makeFrame(0x00, 0x00);
    Scd41Sensor sensor(bus, delay);

    sensor.isDataReady();

    EXPECT_EQ(bus.writeCount, 1);
    EXPECT_EQ(bus.lastWriteAddress, Scd41Sensor::i2cAddress);
    ASSERT_EQ(bus.lastWriteData.size(), 2u);
    EXPECT_EQ(bus.lastWriteData[0], 0xE4);
    EXPECT_EQ(bus.lastWriteData[1], 0xB8);

    EXPECT_EQ(bus.readCount, 1);
    EXPECT_EQ(bus.lastReadAddress, Scd41Sensor::i2cAddress);
    EXPECT_EQ(bus.lastReadLength, 3u);
}

TEST(Scd41SensorTest, IsDataReadyDelaysBeforeReading)
{
    FakeI2cBus bus;
    FakeDelay delay;
    bus.readData = makeFrame(0x00, 0x00);
    Scd41Sensor sensor(bus, delay);

    sensor.isDataReady();

    EXPECT_EQ(delay.callCount, 1);
    EXPECT_EQ(delay.lastMilliseconds, 1u);
}

TEST(Scd41SensorTest, IsDataReadyReturnsTrueWhenReady)
{
    FakeI2cBus bus;
    FakeDelay delay;
    // Lower 11 bits non-zero => ready.
    bus.readData = makeFrame(0x00, 0x01);
    Scd41Sensor sensor(bus, delay);

    EXPECT_TRUE(sensor.isDataReady());
}

TEST(Scd41SensorTest, IsDataReadyChecksFullElevenBitMask)
{
    FakeI2cBus bus;
    FakeDelay delay;

    bus.readData = makeFrame(0x00, 0x80);
    Scd41Sensor sensor(bus, delay);

    EXPECT_TRUE(sensor.isDataReady());
}

TEST(Scd41SensorTest, IsDataReadyReturnsFalseWhenNotReady)
{
    FakeI2cBus bus;
    FakeDelay delay;
    // Lower 11 bits all zero => not ready.
    bus.readData = makeFrame(0x00, 0x00);
    Scd41Sensor sensor(bus, delay);

    EXPECT_FALSE(sensor.isDataReady());
}

TEST(Scd41SensorTest, IsDataReadyReturnsFalseOnCrcMismatch)
{
    FakeI2cBus bus;
    FakeDelay delay;
    bus.readData = makeFrame(0x00, 0x01); // would read as "ready" if trusted
    bus.readData[2] ^= 0xFF; // corrupt the CRC byte
    Scd41Sensor sensor(bus, delay);

    EXPECT_FALSE(sensor.isDataReady());
}

TEST(Scd41SensorTest, ReadMeasurementSendsCorrectCommand)
{
    FakeI2cBus bus;
    FakeDelay delay;
    const auto co2Frame = makeFrame(0x01, 0x94);
    const auto tempFrame = makeFrame(0x66, 0x67);
    const auto humidityFrame = makeFrame(0x80, 0x00);
    bus.readData = co2Frame;
    bus.readData.insert(bus.readData.end(), tempFrame.begin(), tempFrame.end());
    bus.readData.insert(bus.readData.end(), humidityFrame.begin(), humidityFrame.end());

    Scd41Sensor sensor(bus, delay);
    Measurement measurement{};

    sensor.readMeasurement(measurement);

    EXPECT_EQ(bus.writeCount, 1);
    EXPECT_EQ(bus.lastWriteAddress, Scd41Sensor::i2cAddress);
    ASSERT_EQ(bus.lastWriteData.size(), 2u);
    EXPECT_EQ(bus.lastWriteData[0], 0xEC);
    EXPECT_EQ(bus.lastWriteData[1], 0x05);

    EXPECT_EQ(bus.readCount, 1);
    EXPECT_EQ(bus.lastReadAddress, Scd41Sensor::i2cAddress);
    EXPECT_EQ(bus.lastReadLength, 9u);
}

TEST(Scd41SensorTest, ReadMeasurementReturnsTrueAndDecodesValuesCorrectly)
{
    FakeI2cBus bus;
    FakeDelay delay;
    // Raw values with known expected results:
    //  - CO2 is a direct ppm value, no formula: 0x0194 = 404.
    //  - T = -45 + 175 * raw / 65536: 0x6667 = 26215 -> ~25.00 degC.
    //  - RH = 100 * raw / 65536: 0x8000 = 32768 -> exactly 50%.
    const auto co2Frame = makeFrame(0x01, 0x94);
    const auto tempFrame = makeFrame(0x66, 0x67);
    const auto humidityFrame = makeFrame(0x80, 0x00);
    bus.readData = co2Frame;
    bus.readData.insert(bus.readData.end(), tempFrame.begin(), tempFrame.end());
    bus.readData.insert(bus.readData.end(), humidityFrame.begin(), humidityFrame.end());

    Scd41Sensor sensor(bus, delay);
    Measurement measurement{};

    EXPECT_TRUE(sensor.readMeasurement(measurement));
    EXPECT_EQ(measurement.co2Ppm, 404);
    EXPECT_NEAR(measurement.temperatureCelsius, 25.0f, 0.01f);
    EXPECT_NEAR(measurement.humidityPercent, 50.0f, 0.01f);
}

TEST(Scd41SensorTest, ReadMeasurementDelaysBeforeReading)
{
    FakeI2cBus bus;
    FakeDelay delay;
    bus.readData = makeFrame(0x00, 0x00);
    bus.readData.resize(9);
    Scd41Sensor sensor(bus, delay);
    Measurement measurement{};

    sensor.readMeasurement(measurement);

    EXPECT_EQ(delay.callCount, 1);
    EXPECT_EQ(delay.lastMilliseconds, 1u);
}

TEST(Scd41SensorTest, SetTemperatureOffsetSendsCorrectCommand)
{
    FakeI2cBus bus;
    FakeDelay delay;
    Scd41Sensor sensor(bus, delay);

    sensor.setTemperatureOffset(0.f);

    EXPECT_EQ(bus.writeCount, 1);
    EXPECT_EQ(bus.lastWriteAddress, Scd41Sensor::i2cAddress);
    ASSERT_EQ(bus.lastWriteData.size(), 5u);
    EXPECT_EQ(bus.lastWriteData[0], 0x24);
    EXPECT_EQ(bus.lastWriteData[1], 0x1D);
}

TEST(Scd41SensorTest, SetTemperatureOffsetEncodesValueAndCrcPerDatasheetExample)
{
    // Datasheet example (section 3.6.1): set offset to 5.4 degC ->
    // word 0x07e6, CRC 0x48.
    FakeI2cBus bus;
    FakeDelay delay;
    Scd41Sensor sensor(bus, delay);

    sensor.setTemperatureOffset(5.4f);

    ASSERT_EQ(bus.lastWriteData.size(), 5u);
    EXPECT_EQ(bus.lastWriteData[2], 0x07);
    EXPECT_EQ(bus.lastWriteData[3], 0xE6);
    EXPECT_EQ(bus.lastWriteData[4], 0x48);
}

TEST(Scd41SensorTest, SetTemperatureOffsetEncodesZeroAsZeroWord)
{
    FakeI2cBus bus;
    FakeDelay delay;
    Scd41Sensor sensor(bus, delay);

    sensor.setTemperatureOffset(0.f);

    ASSERT_EQ(bus.lastWriteData.size(), 5u);
    EXPECT_EQ(bus.lastWriteData[2], 0x00);
    EXPECT_EQ(bus.lastWriteData[3], 0x00);
}

TEST(Scd41SensorTest, SetTemperatureOffsetDelaysAfterWriting)
{
    FakeI2cBus bus;
    FakeDelay delay;
    Scd41Sensor sensor(bus, delay);

    sensor.setTemperatureOffset(0.f);

    EXPECT_EQ(delay.callCount, 1);
    EXPECT_EQ(delay.lastMilliseconds, 1u);
}

TEST(Scd41SensorTest, SetTemperatureOffsetReturnsTrueOnSuccessfulWrite)
{
    FakeI2cBus bus;
    FakeDelay delay;
    bus.writeResult = true;
    Scd41Sensor sensor(bus, delay);

    EXPECT_TRUE(sensor.setTemperatureOffset(0.f));
}

TEST(Scd41SensorTest, SetTemperatureOffsetReturnsFalseOnFailedWrite)
{
    FakeI2cBus bus;
    FakeDelay delay;
    bus.writeResult = false;
    Scd41Sensor sensor(bus, delay);

    EXPECT_FALSE(sensor.setTemperatureOffset(0.f));
}

TEST(Scd41SensorTest, SetSensorAltitudeSendsCorrectCommand)
{
    FakeI2cBus bus;
    FakeDelay delay;
    Scd41Sensor sensor(bus, delay);

    sensor.setSensorAltitude(0);

    EXPECT_EQ(bus.writeCount, 1);
    EXPECT_EQ(bus.lastWriteAddress, Scd41Sensor::i2cAddress);
    ASSERT_EQ(bus.lastWriteData.size(), 5u);
    EXPECT_EQ(bus.lastWriteData[0], 0x24);
    EXPECT_EQ(bus.lastWriteData[1], 0x27);
}

TEST(Scd41SensorTest, SetSensorAltitudeEncodesValueAndCrcPerDatasheetExample)
{
    // Datasheet example (section 3.6.3): set altitude to 1950 m ->
    // word 0x079e, CRC 0x09.
    FakeI2cBus bus;
    FakeDelay delay;
    Scd41Sensor sensor(bus, delay);

    sensor.setSensorAltitude(1950);

    ASSERT_EQ(bus.lastWriteData.size(), 5u);
    EXPECT_EQ(bus.lastWriteData[2], 0x07);
    EXPECT_EQ(bus.lastWriteData[3], 0x9E);
    EXPECT_EQ(bus.lastWriteData[4], 0x09);
}

TEST(Scd41SensorTest, SetSensorAltitudeDelaysAfterWriting)
{
    FakeI2cBus bus;
    FakeDelay delay;
    Scd41Sensor sensor(bus, delay);

    sensor.setSensorAltitude(0);

    EXPECT_EQ(delay.callCount, 1);
    EXPECT_EQ(delay.lastMilliseconds, 1u);
}

TEST(Scd41SensorTest, SetSensorAltitudeReturnsTrueOnSuccessfulWrite)
{
    FakeI2cBus bus;
    FakeDelay delay;
    bus.writeResult = true;
    Scd41Sensor sensor(bus, delay);

    EXPECT_TRUE(sensor.setSensorAltitude(0));
}

TEST(Scd41SensorTest, SetSensorAltitudeReturnsFalseOnFailedWrite)
{
    FakeI2cBus bus;
    FakeDelay delay;
    bus.writeResult = false;
    Scd41Sensor sensor(bus, delay);

    EXPECT_FALSE(sensor.setSensorAltitude(0));
}

TEST(Scd41SensorTest, PerformForcedRecalibrationSendsCommandWithTargetAndCrc)
{
    // Datasheet example (section 3.7.1) writes word 0x01e0 / CRC 0xb4. The
    // example labels it "490 ppm", but 0x01e0 is 480 ppm - and 0xb4 is the
    // CRC of 0x01e0, so 480 is the consistent value.
    FakeI2cBus bus;
    FakeDelay delay;
    bus.readData = makeFrame(0x7F, 0xCE);
    Scd41Sensor sensor(bus, delay);
    int16_t correctionPpm = 0;

    sensor.performForcedRecalibration(480, correctionPpm);

    EXPECT_EQ(bus.lastWriteAddress, Scd41Sensor::i2cAddress);
    ASSERT_EQ(bus.lastWriteData.size(), 5u);
    EXPECT_EQ(bus.lastWriteData[0], 0x36);
    EXPECT_EQ(bus.lastWriteData[1], 0x2F);
    EXPECT_EQ(bus.lastWriteData[2], 0x01);
    EXPECT_EQ(bus.lastWriteData[3], 0xE0);
    EXPECT_EQ(bus.lastWriteData[4], 0xB4);
}

TEST(Scd41SensorTest, PerformForcedRecalibrationWaitsCommandExecutionTimeBeforeReading)
{
    FakeI2cBus bus;
    FakeDelay delay;
    bus.readData = makeFrame(0x7F, 0xCE);
    Scd41Sensor sensor(bus, delay);
    int16_t correctionPpm = 0;

    sensor.performForcedRecalibration(480, correctionPpm);

    EXPECT_EQ(delay.callCount, 1);
    EXPECT_EQ(delay.lastMilliseconds, 400u);
    EXPECT_EQ(bus.readCount, 1);
    EXPECT_EQ(bus.lastReadAddress, Scd41Sensor::i2cAddress);
    EXPECT_EQ(bus.lastReadLength, 3u);
}

TEST(Scd41SensorTest, PerformForcedRecalibrationDecodesCorrectionPerDatasheetExample)
{
    // Datasheet example (section 3.7.1): response 0x7fce / CRC 0x7b -> -50 ppm.
    FakeI2cBus bus;
    FakeDelay delay;
    bus.readData = makeFrame(0x7F, 0xCE);
    Scd41Sensor sensor(bus, delay);
    int16_t correctionPpm = 0;

    EXPECT_TRUE(sensor.performForcedRecalibration(480, correctionPpm));

    EXPECT_EQ(correctionPpm, -50);
}

TEST(Scd41SensorTest, PerformForcedRecalibrationDecodesPositiveCorrection)
{
    FakeI2cBus bus;
    FakeDelay delay;
    bus.readData = makeFrame(0x80, 0x1E); // 0x801e - 0x8000 = +30 ppm
    Scd41Sensor sensor(bus, delay);
    int16_t correctionPpm = 0;

    EXPECT_TRUE(sensor.performForcedRecalibration(425, correctionPpm));

    EXPECT_EQ(correctionPpm, 30);
}

TEST(Scd41SensorTest, PerformForcedRecalibrationFailsWhenSensorReportsFailure)
{
    // Datasheet: a response of 0xffff indicates the FRC failed.
    FakeI2cBus bus;
    FakeDelay delay;
    bus.readData = makeFrame(0xFF, 0xFF);
    Scd41Sensor sensor(bus, delay);
    int16_t correctionPpm = 0;

    EXPECT_FALSE(sensor.performForcedRecalibration(425, correctionPpm));
}

TEST(Scd41SensorTest, PerformForcedRecalibrationFailsOnCrcMismatch)
{
    FakeI2cBus bus;
    FakeDelay delay;
    bus.readData = {0x7F, 0xCE, 0x00};
    Scd41Sensor sensor(bus, delay);
    int16_t correctionPpm = 0;

    EXPECT_FALSE(sensor.performForcedRecalibration(480, correctionPpm));
}

TEST(Scd41SensorTest, PerformForcedRecalibrationFailsAndDoesNotReadWhenWriteFails)
{
    FakeI2cBus bus;
    FakeDelay delay;
    bus.writeResult = false;
    Scd41Sensor sensor(bus, delay);
    int16_t correctionPpm = 0;

    EXPECT_FALSE(sensor.performForcedRecalibration(425, correctionPpm));
    EXPECT_EQ(bus.readCount, 0);
}

TEST(Scd41SensorTest, PerformForcedRecalibrationFailsWhenReadFails)
{
    FakeI2cBus bus;
    FakeDelay delay;
    bus.readResult = false;
    Scd41Sensor sensor(bus, delay);
    int16_t correctionPpm = 0;

    EXPECT_FALSE(sensor.performForcedRecalibration(425, correctionPpm));
}

#include <gtest/gtest.h>

#include <cstring>

#include "mqtt/CalibrationCommandPayload.h"

namespace
{
    std::optional<CalibrationRequest> parse(const char* payload)
    {
        return parseCalibrationCommandPayload(payload, std::strlen(payload));
    }
}

TEST(CalibrationCommandPayloadTest, ParsesTargetPpm)
{
    const auto request = parse("430");

    ASSERT_TRUE(request.has_value());
    EXPECT_EQ(request->targetCo2Ppm, 430);
}

TEST(CalibrationCommandPayloadTest, EmptyPayloadUsesDefaultOutdoorTarget)
{
    const auto request = parseCalibrationCommandPayload(nullptr, 0);

    ASSERT_TRUE(request.has_value());
    EXPECT_EQ(request->targetCo2Ppm, kDefaultCalibrationTargetCo2Ppm);
    EXPECT_EQ(kDefaultCalibrationTargetCo2Ppm, 425);
}

TEST(CalibrationCommandPayloadTest, AcceptsLowerBoundOfSpecifiedRange)
{
    ASSERT_TRUE(parse("400").has_value());
}

TEST(CalibrationCommandPayloadTest, AcceptsUpperBoundOfSpecifiedRange)
{
    ASSERT_TRUE(parse("5000").has_value());
}

TEST(CalibrationCommandPayloadTest, RejectsTargetBelowSpecifiedRange)
{
    EXPECT_FALSE(parse("399").has_value());
}

TEST(CalibrationCommandPayloadTest, RejectsTargetAboveSpecifiedRange)
{
    EXPECT_FALSE(parse("5001").has_value());
}

TEST(CalibrationCommandPayloadTest, RejectsNonNumericPayload)
{
    EXPECT_FALSE(parse("abc").has_value());
}

TEST(CalibrationCommandPayloadTest, RejectsTrailingGarbage)
{
    EXPECT_FALSE(parse("425ppm").has_value());
}

TEST(CalibrationCommandPayloadTest, RejectsNegativeNumber)
{
    EXPECT_FALSE(parse("-425").has_value());
}

TEST(CalibrationCommandPayloadTest, RejectsWhitespace)
{
    EXPECT_FALSE(parse(" 425").has_value());
}

TEST(CalibrationCommandPayloadTest, RejectsOverlongNumberWithoutOverflowing)
{
    // 65961 wraps to 425 in a uint16_t - must not be accepted as 425.
    EXPECT_FALSE(parse("65961").has_value());
    EXPECT_FALSE(parse("0000000000425").has_value());
}

TEST(CalibrationCommandPayloadTest, OnlyReadsTheGivenLength)
{
    // MQTT payloads are not null-terminated.
    const char payload[] = {'4', '3', '0', '9'};

    const auto request = parseCalibrationCommandPayload(payload, 3);

    ASSERT_TRUE(request.has_value());
    EXPECT_EQ(request->targetCo2Ppm, 430);
}

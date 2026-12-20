#include <gtest/gtest.h>

#include <cstring>

#include "mqtt/CalibrationResultPayload.h"

TEST(CalibrationResultPayloadTest, FormatsSuccessfulCalibration)
{
    const CalibrationResult result{1738156800000ULL, 425, true, -50};
    char buffer[160];
    std::size_t outLength = 0;

    ASSERT_TRUE(formatCalibrationResultPayload(result, buffer, sizeof(buffer), outLength));

    EXPECT_STREQ(buffer,
                 "{\"timestamp\":1738156800000,\"targetCo2Ppm\":425,\"success\":true,\"correctionPpm\":-50}");
    EXPECT_EQ(outLength, std::strlen(buffer));
}

TEST(CalibrationResultPayloadTest, FormatsFailedCalibrationWithNullCorrection)
{
    const CalibrationResult result{1000ULL, 430, false, 0};
    char buffer[160];
    std::size_t outLength = 0;

    ASSERT_TRUE(formatCalibrationResultPayload(result, buffer, sizeof(buffer), outLength));

    EXPECT_STREQ(buffer, "{\"timestamp\":1000,\"targetCo2Ppm\":430,\"success\":false,\"correctionPpm\":null}");
}

TEST(CalibrationResultPayloadTest, ReturnsFalseWhenBufferTooSmall)
{
    const CalibrationResult result{1738156800000ULL, 425, true, -50};
    char buffer[16];
    std::size_t outLength = 0;

    EXPECT_FALSE(formatCalibrationResultPayload(result, buffer, sizeof(buffer), outLength));
}

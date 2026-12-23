#include "InitState.h"
#include "Node.h"
#include "Scd41Sensor.h"
#include "platform/esp32/Esp32Delay.h"
#include "platform/esp32/Esp32I2cBus.h"
#include "platform/esp32/Esp32Logger.h"
#include "platform/esp32/Esp32SntpClock.h"
#include "platform/esp32/MqttPublisher.h"
#include "platform/esp32/Esp32WifiStation.h"

#include <cstddef>
#include <cstdlib>
#include <string>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_netif.h"
#include "logging/FilteringLogger.h"
#include "storage/InMemoryMeasurementStore.h"


namespace
{
#ifdef CONFIG_NODE_DEVELOPMENT_MODE
    constexpr bool developmentMode = true;
#else
    constexpr bool developmentMode = false;
#endif
    constexpr auto kTag = "app_main";
    constexpr uint16_t kWifiConnectTimeoutMs = 30000;

    constexpr uint8_t kScd41ReadingIntervalSeconds = 30;
    constexpr uint8_t kOvernightOutageSurvivalHours = 12;
    constexpr std::size_t kMeasurementStoreCapacity =
        kOvernightOutageSurvivalHours * 3600 / kScd41ReadingIntervalSeconds;
}

extern "C" [[noreturn]] void app_main()
{
    esp_err_t nvsResult = nvs_flash_init();
    if (nvsResult == ESP_ERR_NVS_NO_FREE_PAGES || nvsResult == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        nvs_flash_erase();
        nvsResult = nvs_flash_init();
        if (nvsResult != ESP_OK)
        {
            ESP_LOGE(kTag, "NVS could not be initialize");
            abort();
        }
    }

    esp_netif_init();
    esp_event_loop_create_default();

    static Esp32WifiStation wifiStation(CONFIG_WIFI_SSID, CONFIG_WIFI_PASSWORD);
    if (!wifiStation.waitUntilConnected(kWifiConnectTimeoutMs))
    {
        ESP_LOGE(kTag, "WiFi did not connect within %lu ms - halting the node",
                 static_cast<unsigned long>(kWifiConnectTimeoutMs));
        abort();
    }

    static Esp32Logger logger{};
    static FilteringLogger filteringLogger{logger, developmentMode};

    static Esp32SntpClock clock(CONFIG_SNTP_SERVER, filteringLogger);

    static_assert(CONFIG_NODE_I2C_SDA_GPIO != CONFIG_NODE_I2C_SCL_GPIO,
                  "NODE_I2C_SDA_GPIO and NODE_I2C_SCL_GPIO must be different pins");
    static Esp32I2cBus i2cBus{
        I2C_NUM_0, static_cast<gpio_num_t>(CONFIG_NODE_I2C_SDA_GPIO),
        static_cast<gpio_num_t>(CONFIG_NODE_I2C_SCL_GPIO), filteringLogger
    };
    static Esp32Delay delay{};
    static Scd41Sensor scd41Sensor{i2cBus, delay};

    static MqttPublisher publisher{
        CONFIG_MQTT_BROKER_URI, CONFIG_MQTT_USERNAME, CONFIG_MQTT_PASSWORD,
        CONFIG_NODE_ROOM, filteringLogger
    };

    static InMemoryMeasurementStore measurementStore{kMeasurementStoreCapacity};

    constexpr float temperatureOffsetCelsius = CONFIG_NODE_TEMPERATURE_OFFSET_CENTIDEGREES_C / 100.f;
    static Node node{
        scd41Sensor, publisher, clock, filteringLogger, measurementStore, publisher, InitState::getInstance(),
        temperatureOffsetCelsius, CONFIG_NODE_SENSOR_ALTITUDE_METERS
    };

    while (true)
    {
        node.process();
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

#pragma once

#include <atomic>
#include <cstdint>
#include <string>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "mqtt_client.h"

#include "CommandSource.h"
#include "Logger.h"
#include "Publisher.h"

// Owns the node's single MQTT connection, so it serves both directions:
// outbound readings/status (Publisher) and inbound commands (CommandSource).
class MqttPublisher : public Publisher, public CommandSource
{
public:
    MqttPublisher(const char* brokerUri, const char* username, const char* password, const std::string& room,
                  Logger& logger);
    ~MqttPublisher() override;

    MqttPublisher(const MqttPublisher&) = delete;
    MqttPublisher& operator=(const MqttPublisher&) = delete;

    bool publish(const Measurement& measurement) override;
    bool publishCalibrationResult(const CalibrationResult& result) override;
    std::optional<CalibrationRequest> takeCalibrationRequest() override;

private:
    static void handleMqttEvent(void* handlerArgs, esp_event_base_t base, int32_t eventId, void* eventData);
    void publishOnlineStatus() const;
    void subscribeToCommands() const;
    void handleIncomingData(const esp_mqtt_event_handle_t event);
    bool publishAndWaitForAck(const std::string& topic, const char* payload, std::size_t length, bool retain);

    esp_mqtt_client_handle_t client_;
    Logger& logger_;
    std::string topic_;
    std::string statusTopic_;
    std::string calibrationCommandTopic_;
    std::string calibrationResultTopic_;
    std::atomic<bool> connected_{false};
    SemaphoreHandle_t publishAcked_;
    std::atomic<int> pendingMsgId_{-1};
    // Written by the MQTT task, consumed by the state machine's task.
    // 0 = no request pending (0 ppm is never a valid target).
    std::atomic<uint16_t> pendingCalibrationTargetCo2Ppm_{0};
};

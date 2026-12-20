#include "MqttPublisher.h"

#include <cstring>

#include "mqtt/AirNodeTopic.h"
#include "mqtt/CalibrationCommandPayload.h"
#include "mqtt/CalibrationResultPayload.h"
#include "mqtt/MeasurementPayload.h"

namespace
{
    constexpr uint32_t kPublishAckTimeoutMs = 5000;
    constexpr auto kOnlinePayload = "online";
    constexpr auto kOfflinePayload = "offline";
    constexpr int kStatusQos = 1;
    constexpr int kCommandQos = 1;
    constexpr int kKeepaliveSeconds = 15;
}

MqttPublisher::MqttPublisher(const char* brokerUri, const char* username, const char* password,
                             const std::string& room, Logger& logger)
    : logger_{logger}
      , topic_{AirNodeTopic::measurementTopic(room)}
      , statusTopic_{AirNodeTopic::statusTopic(room)}
      , calibrationCommandTopic_{AirNodeTopic::calibrationCommandTopic(room)}
      , calibrationResultTopic_{AirNodeTopic::calibrationResultTopic(room)}
{
    publishAcked_ = xSemaphoreCreateBinary();

    esp_mqtt_client_config_t mqttConfig = {};
    mqttConfig.broker.address.uri = brokerUri;
    mqttConfig.credentials.username = username;
    mqttConfig.credentials.authentication.password = password;
    mqttConfig.session.keepalive = kKeepaliveSeconds;
    mqttConfig.session.last_will.topic = statusTopic_.c_str();
    mqttConfig.session.last_will.msg = kOfflinePayload;
    mqttConfig.session.last_will.msg_len = 0;
    mqttConfig.session.last_will.qos = kStatusQos;
    mqttConfig.session.last_will.retain = true;

    client_ = esp_mqtt_client_init(&mqttConfig);
    esp_mqtt_client_register_event(client_, MQTT_EVENT_ANY, &MqttPublisher::handleMqttEvent, this);
    esp_mqtt_client_start(client_);
}

MqttPublisher::~MqttPublisher()
{
    esp_mqtt_client_stop(client_);
    esp_mqtt_client_destroy(client_);
    vSemaphoreDelete(publishAcked_);
}

void MqttPublisher::handleMqttEvent(void* handlerArgs, esp_event_base_t, int32_t eventId, void* eventData)
{
    auto* self = static_cast<MqttPublisher*>(handlerArgs);
    switch (static_cast<esp_mqtt_event_id_t>(eventId))
    {
    case MQTT_EVENT_CONNECTED:
        self->connected_ = true;
        // Clean session: subscriptions don't survive a reconnect.
        self->subscribeToCommands();
        self->publishOnlineStatus();
        break;
    case MQTT_EVENT_DISCONNECTED:
        self->connected_ = false;
        break;
    case MQTT_EVENT_PUBLISHED:
        {
            auto* event = static_cast<esp_mqtt_event_handle_t>(eventData);
            if (event->msg_id == self->pendingMsgId_)
            {
                xSemaphoreGive(self->publishAcked_);
            }
            break;
        }
    case MQTT_EVENT_DATA:
        self->handleIncomingData(static_cast<esp_mqtt_event_handle_t>(eventData));
        break;
    default:
        break;
    }
}

void MqttPublisher::handleIncomingData(const esp_mqtt_event_handle_t event)
{
    const bool isCalibrationCommand =
        event->topic_len == static_cast<int>(calibrationCommandTopic_.size()) &&
        std::memcmp(event->topic, calibrationCommandTopic_.data(), calibrationCommandTopic_.size()) == 0;
    if (!isCalibrationCommand)
    {
        return;
    }

    // A valid command is a few bytes; a fragmented (multi-event) payload is
    // never one, so reject it rather than reassembling it.
    if (event->current_data_offset != 0 || event->data_len != event->total_data_len)
    {
        logger_.error("Rejected fragmented calibration command");
        return;
    }

    const auto request = parseCalibrationCommandPayload(event->data, static_cast<std::size_t>(event->data_len));
    if (!request)
    {
        logger_.error("Rejected invalid calibration command payload");
        return;
    }

    pendingCalibrationTargetCo2Ppm_ = request->targetCo2Ppm;
    logger_.info("Calibration command received");
}

std::optional<CalibrationRequest> MqttPublisher::takeCalibrationRequest()
{
    const uint16_t target = pendingCalibrationTargetCo2Ppm_.exchange(0);
    if (target == 0)
    {
        return std::nullopt;
    }
    return CalibrationRequest{target};
}

bool MqttPublisher::publish(const Measurement& measurement)
{
    char payload[192];
    std::size_t length = 0;
    if (!formatMeasurementPayload(measurement, payload, sizeof(payload), length))
    {
        return false;
    }
    return publishAndWaitForAck(topic_, payload, length, false);
}

bool MqttPublisher::publishCalibrationResult(const CalibrationResult& result)
{
    char payload[160];
    std::size_t length = 0;
    if (!formatCalibrationResultPayload(result, payload, sizeof(payload), length))
    {
        return false;
    }
    // Retained, so the dashboard can show the last calibration of each node
    // even if it wasn't connected when it happened.
    return publishAndWaitForAck(calibrationResultTopic_, payload, length, true);
}

bool MqttPublisher::publishAndWaitForAck(const std::string& topic, const char* payload, const std::size_t length,
                                         const bool retain)
{
    if (!connected_)
    {
        return false;
    }

    xSemaphoreTake(publishAcked_, 0);

    pendingMsgId_ = esp_mqtt_client_publish(client_, topic.c_str(), payload, static_cast<int>(length), 1,
                                            retain ? 1 : 0);
    if (pendingMsgId_ == -1)
    {
        return false;
    }

    const bool acked = xSemaphoreTake(publishAcked_, pdMS_TO_TICKS(kPublishAckTimeoutMs)) == pdTRUE;
    if (!acked)
    {
        pendingMsgId_ = -1;
    }
    return acked;
}

void MqttPublisher::publishOnlineStatus() const
{
    esp_mqtt_client_publish(client_, statusTopic_.c_str(), kOnlinePayload,
                            static_cast<int>(std::strlen(kOnlinePayload)), kStatusQos, true);
}

void MqttPublisher::subscribeToCommands() const
{
    if (esp_mqtt_client_subscribe(client_, calibrationCommandTopic_.c_str(), kCommandQos) == -1)
    {
        logger_.error("Failed to subscribe to calibration command topic");
    }
}

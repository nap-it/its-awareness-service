#include "autowareReceiver.h"


AutowareDataReceiver::AutowareDataReceiver(const data_mqtt_server& mqtt_data, std::atomic<bool> *shutdown_flag)
        : mqtt_data_(mqtt_data),
      mqtt_server_(mqtt_data, [this](const std::string &topic, const std::string &msg)
                   { this->onMessage(topic, msg); }),
      shutdown_flag_(shutdown_flag)
{

}

void AutowareDataReceiver::run()
{
    spdlog::info("[AutowareDataReceiver::run] Starting AutowareDataReceiver run loop...");

    // Wait until MQTT is connected
    while (!shutdown_flag_->load() && !mqtt_server_.is_connected()) {
        spdlog::info("[AutowareDataReceiver::AutowareDataReceiver] Waiting for MQTT connection...");
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    spdlog::info("[AutowareDataReceiver::AutowareDataReceiver] AutowareDataReceiver initialized and MQTT connected");

    while (!shutdown_flag_->load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    spdlog::info("[AutowareDataReceiver::run] Shutting down Autoware Data Receiver");
}

void AutowareDataReceiver::onMessage(std::string topic, std::string message)
{
    rapidjson::Document d;
    d.Parse(message.c_str());

    if (d.HasParseError()) {
        spdlog::error("[AutowareDataReceiver::onMessage] Error parsing message: {}", message);
        return;
    }

    if (!d.IsObject()) {
        spdlog::warn("[AutowareDataReceiver::onMessage] Ignoring message: JSON payload must be an object");
        return;
    }

    double latitude = 0.0;
    double longitude = 0.0;
    double speed = 0.0;
    double acceleration = 0.0;
    double heading = 0.0;
    double heading_rate = 0.0;

    if (!readNumberField(d, "latitude", latitude) ||
        !readNumberField(d, "longitude", longitude) ||
        !readNumberField(d, "speed", speed) ||
        !readNumberField(d, "acceleration", acceleration) ||
        !readNumberField(d, "heading", heading) ||
        !readNumberField(d, "heading_rate", heading_rate)) {
        return;
    }

    if(latitude == 0 && longitude == 0){
        spdlog::warn("[AutowareDataReceiver::onMessage] Latitude and Longitude are 0. Skipping message...");
        return;
    }

    const double yawrate = heading_rate * RAD_TO_DEG;

    // Construct JSON message to publish
    rapidjson::Document pubDoc;
    pubDoc.SetObject();
    auto& allocator = pubDoc.GetAllocator();

    pubDoc.AddMember("latitude", latitude, allocator);
    pubDoc.AddMember("longitude", longitude, allocator);
    pubDoc.AddMember("speedValue", speed, allocator);
    pubDoc.AddMember("headingValue", heading, allocator);
    pubDoc.AddMember("yawRateValue", yawrate, allocator);

    // Acceleration
    rapidjson::Value accelObj;
    accelObj.SetObject();
    accelObj.AddMember("value", acceleration, allocator);
    accelObj.AddMember("confidence", 1023, allocator);
    pubDoc.AddMember("longitudinalAcceleration", accelObj, allocator);

    // Convert Document to string
    rapidjson::StringBuffer buffer;
    rapidjson::Writer<rapidjson::StringBuffer> writer(buffer);
    pubDoc.Accept(writer);
    std::string jsonStr = buffer.GetString();

    // Publish the message
    try {
        spdlog::info("[AutowareDataReceiver::onMessage] Publishing autoware data to topic {}: {}", mqtt_data_.publish_topic, jsonStr);
        mqtt_server_.publish(mqtt_data_.publish_topic, jsonStr);
    } catch (const std::exception& e) {
        spdlog::error("[AutowareDataReceiver::onMessage] Failed to publish autoware data info: {}", e.what());
    } catch (...) {
        spdlog::error("[AutowareDataReceiver::onMessage] Unknown error during MQTT publish");
    }
}


bool AutowareDataReceiver::readNumberField(const rapidjson::Document& document, const char* field, double& value) const
{
    if (!document.HasMember(field)) {
        spdlog::warn("[AutowareDataReceiver::onMessage] Ignoring message: missing required numeric field '{}'", field);
        return false;
    }

    const rapidjson::Value& json_value = document[field];
    if (!json_value.IsNumber()) {
        spdlog::warn("[AutowareDataReceiver::onMessage] Ignoring message: field '{}' must be numeric", field);
        return false;
    }

    value = json_value.GetDouble();
    return true;
}
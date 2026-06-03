#include "rsuDataReceiver.h"

#include <algorithm>
#include <cmath>
#include <limits>

RSUDataReceiver::RSUDataReceiver(const data_mqtt_server& mqtt_data, int period_sending, std::atomic<bool> *shutdown_flag)
    : mqtt_data_(mqtt_data),
      period_sending_(period_sending),
      mqtt_server_(mqtt_data),
      shutdown_flag_(shutdown_flag)
{

}


void RSUDataReceiver::run()
{
    spdlog::info("[RSUDataReceiver::run] Starting RSUDataReceiver run loop...");

    while (!shutdown_flag_->load() && !mqtt_server_.is_connected()) {
        spdlog::info("[RSUDataReceiver::run] Waiting for MQTT connection...");
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    if (shutdown_flag_->load()) {
        spdlog::info("[RSUDataReceiver::run] Shutdown requested before MQTT connection was established.");
        return;
    }

    spdlog::info("[RSUDataReceiver::run] RSUDataReceiver initialized and MQTT connected");
    if (!loadRSUInfoFromINI(ini_path_)) {
        spdlog::error("[RSUDataReceiver::run] Failed to load RSU information. Requesting adapter shutdown.");
        shutdown_flag_->store(true);
        return;
    }

    while (!shutdown_flag_->load()) {
        sendRSUInfo();

        int remaining_sleep_ms = period_sending_;
        while (!shutdown_flag_->load() && remaining_sleep_ms > 0) {
            const int sleep_ms = std::min(remaining_sleep_ms, 100);
            std::this_thread::sleep_for(std::chrono::milliseconds(sleep_ms));
            remaining_sleep_ms -= sleep_ms;
        }
    }

    spdlog::info("[RSUDataReceiver::run] Shutdown requested, exiting RSUDataReceiver run loop.");
}

bool RSUDataReceiver::loadRSUInfoFromINI(const std::string& path) {
    INIReader reader(path);

    if (reader.ParseError() != 0) {
        spdlog::error("[RSUDataReceiver::loadRSUInfoFromINI] Can't load RSU INI file: {}", path);
        return false;
    }

    const std::string latitude_value = reader.Get("mobility", "latitude", "");
    const std::string longitude_value = reader.Get("mobility", "longitude", "");
    if (latitude_value.empty() || longitude_value.empty()) {
        spdlog::error("[RSUDataReceiver::loadRSUInfoFromINI] Missing required [mobility] latitude or longitude in {}", path);
        return false;
    }

    const double invalid_coordinate = std::numeric_limits<double>::quiet_NaN();
    const double latitude = reader.GetReal("mobility", "latitude", invalid_coordinate);
    const double longitude = reader.GetReal("mobility", "longitude", invalid_coordinate);
    if (std::isnan(latitude) || std::isnan(longitude)) {
        spdlog::error("[RSUDataReceiver::loadRSUInfoFromINI] Invalid [mobility] latitude or longitude in {}", path);
        return false;
    }

    std::lock_guard<std::mutex> lock(data_mutex_);

    latitude_ = latitude;
    longitude_ = longitude;

    spdlog::info("[RSUDataReceiver::loadRSUInfoFromINI] RSU INI loaded: lat={}, lon={}", latitude_, longitude_);
    return true;
}

void RSUDataReceiver::sendRSUInfo()
{
    spdlog::debug("[RSUDataReceiver::sendRSUInfo] Fetching RSU information...");

    rapidjson::Document pubDoc;
    pubDoc.SetObject();
    auto& allocator = pubDoc.GetAllocator();

    
    {
        std::lock_guard<std::mutex> lock(data_mutex_);
        pubDoc.AddMember("latitude", latitude_, allocator);
        pubDoc.AddMember("longitude", longitude_, allocator);
    }

    rapidjson::StringBuffer buffer;
    rapidjson::Writer<rapidjson::StringBuffer> writer(buffer);
    pubDoc.Accept(writer);
    std::string jsonStr = buffer.GetString();

    try {
        spdlog::debug("[RSUDataReceiver::sendRSUInfo] Publishing RSU to topic {}: {}", mqtt_data_.publish_topic, jsonStr);
        mqtt_server_.publish(mqtt_data_.publish_topic, jsonStr);
    } catch (const std::exception& e) {
        spdlog::error("[RSUDataReceiver::sendRSUInfo] Failed to publish RSU info: {}", e.what());
    } catch (...) {
        spdlog::error("[RSUDataReceiver::sendRSUInfo] Unknown error during MQTT publish");
    }
}

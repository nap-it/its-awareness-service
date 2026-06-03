#include "GPSDataReceiver.h"

#include <chrono>
#include <cmath>
#include <stdexcept>
#include <thread>


GPSReader::GPSReader(const std::string& host, const std::string& port) {
    if (gps_open(host.c_str(), port.c_str(), &gps_data) != 0) {
        throw std::runtime_error("Unable to connect to gpsd.");
    }

    gps_stream(&gps_data, WATCH_ENABLE | WATCH_JSON, NULL);
}


GPSReader::~GPSReader() {
    gps_stream(&gps_data, WATCH_DISABLE, NULL);
    gps_close(&gps_data);
}


bool GPSReader::readLocation(double &latitude, double &longitude, double &altitude, double &speed, double &heading) {
    char message[4096]; // Buffer for GPS messages

    if (gps_waiting(&gps_data, 2000000)) { // Wait for up to 2 seconds
        if (gps_read(&gps_data, message, sizeof(message)) == -1) {
            spdlog::error("[GPSReader::readLocation] Failed to read data from gpsd.");
            return false;
        }

        // Debug output
        spdlog::debug("[GPSReader::readLocation] Fix mode: {}, lat: {}, lon: {}, alt: {}, speed: {}, heading: {}",
                      gps_data.fix.mode,
                      gps_data.fix.latitude,
                      gps_data.fix.longitude,
                      gps_data.fix.altitude,
                      gps_data.fix.speed,
                      gps_data.fix.track);

        // Check if GPS data is valid
        if (gps_data.fix.mode >= MODE_2D &&
            !std::isnan(gps_data.fix.latitude) &&
            !std::isnan(gps_data.fix.longitude)) {

            latitude = gps_data.fix.latitude;
            longitude = gps_data.fix.longitude;
            altitude = gps_data.fix.altitude;
            speed = gps_data.fix.speed;
            heading = gps_data.fix.track;
            return true;
        } else {
            spdlog::debug("[GPSReader::readLocation] Waiting for a valid GPS fix...");
        }
    } else {
        spdlog::warn("[GPSReader::readLocation] No data available from GPS.");
    }

    return false;
}

GPSDataReceiver::GPSDataReceiver(std::shared_ptr<GPSInfo> GPSInfo_shared,
                                 std::shared_ptr<std::mutex> data_mutex,
                                 data_mqtt_server mqtt_data,
                                 GPSConfig gps_config,
                                 std::atomic<bool> *shutdown_flag)
    : gps_reader_(gps_config.host, gps_config.port),
      mqtt_server_(mqtt_data),
      mqtt_data_(mqtt_data),
      GPSInfo_shared_(GPSInfo_shared),
      data_mutex_(data_mutex),
      shutdown_flag_(shutdown_flag)
{

}

void GPSDataReceiver::run() {
    spdlog::info("[GPSDataReceiver::run] Starting");

    while (!shutdown_flag_->load() && !mqtt_server_.is_connected()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    if (shutdown_flag_->load()) {
        spdlog::info("[GPSDataReceiver::run] Shutdown requested before MQTT connection was established.");
        return;
    }

    double latitude, longitude, altitude, speed, heading;

    bool gps_fix = gps_reader_.readLocation(latitude, longitude, altitude, speed, heading);
    while (!shutdown_flag_->load() && !gps_fix) {
        gps_fix = gps_reader_.readLocation(latitude, longitude, altitude, speed, heading);
        spdlog::warn("[GPSDataReceiver::run] Waiting for GPS fix...");
    }

    if (shutdown_flag_->load()) {
        spdlog::info("[GPSDataReceiver::run] Shutdown requested before GPS fix was acquired.");
        return;
    }

    spdlog::info("[GPSDataReceiver::run] GPS fix acquired!");

    while (!shutdown_flag_->load()) {
        updateGPSdata();
    }

    spdlog::info("[GPSDataReceiver::run] Shutdown requested, exiting GPSDataReceiver run loop.");
}

void GPSDataReceiver::updateGPSdata() {
    double latitude, longitude, altitude, speed, heading;

    bool get_data = gps_reader_.readLocation(latitude, longitude, altitude, speed, heading);
    if (!get_data) {
        spdlog::debug("[GPSDataReceiver::updateGPSdata] No valid GPS data available. Skipping publish.");
        return;
    }

    rapidjson::Document gpsUpdated;
    gpsUpdated.SetObject();
    auto &allocator = gpsUpdated.GetAllocator();

    {
        std::lock_guard<std::mutex> lock(*data_mutex_);
        GPSInfo_shared_->latitude = latitude;
        GPSInfo_shared_->longitude = longitude;
        GPSInfo_shared_->altitude = altitude;
        GPSInfo_shared_->speed = speed;
        GPSInfo_shared_->heading = heading;
    }

    if (!std::isnan(latitude)) gpsUpdated.AddMember("latitude", latitude, allocator);
    if (!std::isnan(longitude)) gpsUpdated.AddMember("longitude", longitude, allocator);
    if (!std::isnan(altitude)) gpsUpdated.AddMember("altitudeValue", altitude, allocator);
    if (!std::isnan(altitude)) gpsUpdated.AddMember("altitudeConfidence", 15, allocator);
    if (!std::isnan(speed)) gpsUpdated.AddMember("speedValue", speed, allocator);
    if (!std::isnan(heading)) gpsUpdated.AddMember("headingValue", heading, allocator);

    rapidjson::StringBuffer buffer;
    rapidjson::Writer<rapidjson::StringBuffer> writer(buffer);
    gpsUpdated.Accept(writer);
    std::string message = buffer.GetString();

    try {
        mqtt_server_.publish(mqtt_data_.publish_topic, message);
        spdlog::debug("[GPSDataReceiver::updateGPSdata] Published: {}", message);
    } catch (const std::exception& e) {
        spdlog::error("[GPSDataReceiver::updateGPSdata] Failed to publish: {}", e.what());
    } catch (...) {
        spdlog::error("[GPSDataReceiver::updateGPSdata] Unknown error during MQTT publish");
    }
}

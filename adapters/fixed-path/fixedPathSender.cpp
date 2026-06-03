#include "fixedPathSender.h"


FixedPathSender::FixedPathSender(const data_mqtt_server& mqtt_data, std::string file_data, int period_sending, std::atomic<bool> *shutdown_flag)
    : mqtt_data_(mqtt_data),
      file_name_(file_data),
      period_sending_(period_sending),
      mqtt_server_(mqtt_data),
      shutdown_flag_(shutdown_flag)
{

}

void FixedPathSender::run()
{
    spdlog::info("[FixedPathSender::run] Starting FixedPathSender run loop...");

    // Wait until MQTT is connected
    while (!shutdown_flag_->load() && !mqtt_server_.is_connected()) {
        spdlog::info("Waiting for MQTT connection...");
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    if (shutdown_flag_->load()) {
        spdlog::info("[FixedPathSender::run] Shutdown requested before MQTT connection was established.");
        return;
    }

    spdlog::info("[FixedPathSender::run] FixedPathSender initialized and MQTT connected");

    // Read all waypoints from file once at the beginning
    std::vector<dynamics> list_coordinates = readDataFromFile(file_name_);
    if (list_coordinates.empty()) {
        spdlog::error("[FixedPathSender::run] No fixed-path waypoints loaded from '{}'. Exiting sender loop.", file_name_);
        return;
    }

    while (!shutdown_flag_->load()) {
        for (const auto& coordinate : list_coordinates) {
            if (shutdown_flag_->load()) {
                spdlog::info("[FixedPathSender::run] Shutdown requested, exiting FixedPathSender run loop.");
                return;
            }

            sendInfo(coordinate);
            std::this_thread::sleep_for(std::chrono::milliseconds(period_sending_));

            if (shutdown_flag_->load()) {
                spdlog::info("[FixedPathSender::run] Shutdown requested, exiting FixedPathSender run loop.");
                return;
            }
        }

    }

    spdlog::info("[FixedPathSender::run] Shutdown requested, exiting FixedPathSender run loop.");

}


std::vector<dynamics> FixedPathSender::readDataFromFile(const std::string& filepath)
{
    std::vector<dynamics> fixedData;
    std::ifstream file(filepath);

    if (!file.is_open()) {
        spdlog::error("Failed to open file: {}", filepath);
        return fixedData;
    }

    std::string line;
    int line_number = 0;

    while (std::getline(file, line)) {
        line_number++;

        // Skip empty lines and comments
        if (line.empty() || line[0] == '#') {
            continue;
        }

        // Replace commas with spaces for easier parsing
        std::replace(line.begin(), line.end(), ',', ' ');

        std::istringstream iss(line);
        double latitude, longitude, speed, heading;

        if (iss >> latitude >> longitude >> speed >> heading) {
            fixedData.push_back({latitude, longitude, speed, heading});
            spdlog::debug("[FixedPathSender::readDataFromFile] Line {}: lat={}, lon={}, speed={}, heading={}", line_number, latitude, longitude, speed, heading);
        } else {
            spdlog::warn("[FixedPathSender::readDataFromFile] Failed to parse line {}: {}", line_number, line);
        }
    }

    file.close();
    spdlog::info("[FixedPathSender::readDataFromFile] Loaded {} data from {}", fixedData.size(), filepath);
    return fixedData;
}


void FixedPathSender::sendInfo(dynamics data)
{
    
    rapidjson::Document pubDoc;
    pubDoc.SetObject();
    auto& allocator = pubDoc.GetAllocator();
    
    pubDoc.AddMember("latitude", data.latitude, allocator);
    pubDoc.AddMember("longitude", data.longitude, allocator);
    pubDoc.AddMember("speedValue", data.speed, allocator);
    pubDoc.AddMember("headingValue", data.heading, allocator);


    rapidjson::StringBuffer buffer;
    rapidjson::Writer<rapidjson::StringBuffer> writer(buffer);
    pubDoc.Accept(writer);
    std::string jsonStr = buffer.GetString();

    try {
        mqtt_server_.publish(mqtt_data_.publish_topic, jsonStr);
        spdlog::debug("[FixedPathSender::sendInfo] Publishing data to topic {}: {}", mqtt_data_.publish_topic, jsonStr);

    } catch (const std::exception& e) {
        spdlog::error("[FixedPathSender::sendInfo] Failed to publish: {}", e.what());
    } catch (...) {
        spdlog::error("[FixedPathSender::sendInfo] Unknown error during MQTT publish");
    }
}

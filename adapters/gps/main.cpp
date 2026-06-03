#include <iostream>
#include <sstream>
#include <thread>
#include <memory>
#include <algorithm>
#include <cctype>
#include <signal.h>
#include <atomic>

#include "GPSDataReceiver.h"
#include "config_reader.hpp"

/// @brief Global flag set by the signal handler to request graceful shutdown.
std::atomic<bool> shutdown_requested(false);

/**
 * @brief Signal handler for SIGTERM (Docker stop) and SIGINT (Ctrl+C)
 * 
 * Sets the shutdown flag to true, allowing threads to exit gracefully.
 * Docker sends SIGTERM with a 10-second timeout before force-killing the container.
 * 
 * @param signal Signal number (SIGTERM=15, SIGINT=2)
 */
void signal_handler(int signal) {
    if (signal == SIGTERM || signal == SIGINT) {
        spdlog::warn("[main::signal_handler] Received signal {}, initiating graceful shutdown", signal);
        shutdown_requested = true;
    }
}

/**
 * @brief Converts a string to lowercase.
 * @param input The input string to convert.
 * @return The lowercase version of the input string.
 */
std::string toLowerCase(std::string input) {
    std::string result = input;
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    return result;
}

/**
 * @brief Reads MQTT configuration from config.ini.
 * @param path Path to the .ini file.
 * @param adapter_server Reference to the MQTT adapter config object.
 * @param spdlog_level Logging level reference.
 */
void readConfigFile(const std::string& path,
                    data_mqtt_server& adapter_server,
                    GPSConfig& gps_config,
                    spdlog::level::level_enum& spdlog_level) {
    INIReader reader(path);

    std::string host = reader.Get("gps-adapter", "host", "localhost");
    long port = reader.GetInteger("gps-adapter", "port", 1883);
    adapter_server.address = "tcp://" + host + ":" + std::to_string(port);
    spdlog::info("[mainGPS::readConfigFile] MQTT address: {}", adapter_server.address);

    adapter_server.publish_topic = reader.Get("gps-adapter", "topic_publish", "");
    spdlog::info("[mainGPS::readConfigFile] Publish topic: {}", adapter_server.publish_topic);
    adapter_server.client_id = reader.Get("gps-adapter", "client_id", "GPSAdapter");

    gps_config.host = reader.Get("gpsd", "host", "localhost");
    gps_config.port = reader.Get("gpsd", "port", "2947");
    spdlog::info("[mainGPS::readConfigFile] GPS host: {}, GPS port: {}", gps_config.host, gps_config.port);

     // --- SPDLOG Configuration --- //
    std::string spdlog_level_str = reader.Get("spdlog", "level", "info");
    std::string spdlog_level_str_lower = toLowerCase(spdlog_level_str);

    spdlog_level = spdlog::level::from_str(spdlog_level_str_lower);

    if (spdlog_level == spdlog::level::info && spdlog_level_str_lower != "info") {
        spdlog::warn("[mainGPS::readConfigFile] Unknown log level '{}', defaulting to 'info'", spdlog_level_str_lower);
    }
}

/**
 * @brief Application entry point for the GPS adapter.
 *
 * Loads configuration, starts the GPSDataReceiver thread, and blocks
 * until a shutdown signal is received.
 *
 * @return 0 on clean exit.
 */
int main() {

    signal(SIGTERM, signal_handler);
    signal(SIGINT, signal_handler);

    data_mqtt_server mqtt_adapter;
    GPSConfig gps_config;
    spdlog::level::level_enum spdlog_level;

    // Load config
    readConfigFile("/config.ini", mqtt_adapter, gps_config, spdlog_level);
    spdlog::set_level(spdlog_level);

    // Init shared state
    auto gps_info = std::make_shared<GPSInfo>();
    auto data_mutex = std::make_shared<std::mutex>();

    // Start GPS receiver
    GPSDataReceiver gps_receiver(gps_info, data_mutex, mqtt_adapter, gps_config, &shutdown_requested);
    std::thread gps_thread(&GPSDataReceiver::run, &gps_receiver);

    while (!shutdown_requested) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    spdlog::warn("[main] Shutdown requested - waiting for threads to complete...");

    // Wait for thread
    gps_thread.join();

    return 0;
}

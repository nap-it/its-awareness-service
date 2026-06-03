#include <iostream>
#include <sstream>
#include <thread>
#include <memory>
#include <signal.h>
#include <atomic>

#include "fixedPathSender.h"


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
void readConfigFile(const std::string& path_config,
                    data_mqtt_server& adapter_server,
                    std::string & file_data,
                    int& period_sending,
                    spdlog::level::level_enum& spdlog_level) {
    INIReader reader(path_config);

    std::string host = reader.Get("fixed-path", "host", "localhost");
    long port = reader.GetInteger("fixed-path", "port", 1883);
    adapter_server.address = "tcp://" + host + ":" + std::to_string(port);
    spdlog::info("[mainFixedPath::readConfigFile] MQTT address: {}", adapter_server.address);

    adapter_server.publish_topic = reader.Get("fixed-path", "topic_publish", "");
    spdlog::info("[mainFixedPath::readConfigFile] Publish topic: {}", adapter_server.publish_topic);
    adapter_server.client_id = reader.Get("fixed-path", "client_id", "fixed-path-sender");

    file_data = reader.Get("fixed-path", "file_data", "");
    spdlog::info("[mainFixedPath::readConfigFile] File name: {}", file_data);

    period_sending = reader.GetInteger("fixed-path", "sending_interval_ms", 1000);
    spdlog::info("[mainFixedPath::readConfigFile] Sending interval: {} ms", period_sending);


    // --- SPDLOG Configuration --- //
    std::string spdlog_level_str = reader.Get("spdlog", "level", "info");
    std::string spdlog_level_str_lower = toLowerCase(spdlog_level_str);

    spdlog_level = spdlog::level::from_str(spdlog_level_str_lower);

    if (spdlog_level == spdlog::level::info && spdlog_level_str_lower != "info") {
        spdlog::warn("[mainFixedPath::readConfigFile] Unknown log level '{}', defaulting to 'info'", spdlog_level_str_lower);
    }
}



/**
 * @brief Application entry point for the fixed-path adapter.
 *
 * Loads configuration, starts the FixedPathSender thread, and blocks
 * until a shutdown signal is received.
 *
 * @return 0 on clean exit.
 */
int main() {

    signal(SIGTERM, signal_handler);
    signal(SIGINT, signal_handler);

    // ==================== Configuration Loading ====================
    data_mqtt_server mqtt_adapter;
    int period_sending;
    std::string file_data;
    spdlog::level::level_enum spdlog_level;


    // Read config file
    readConfigFile("/config.ini", mqtt_adapter, file_data, period_sending, spdlog_level);

    // Set spdlog log level
    spdlog::set_level(spdlog_level);

    // ==================== Thread Creation ====================
    // Start FixedPathSender receiver
    FixedPathSender receiver(mqtt_adapter, file_data, period_sending, &shutdown_requested);
    std::thread receiver_thread(&FixedPathSender::run, &receiver);
    
    spdlog::info("[main] Receiver thread started successfully");

    // ==================== Main Loop (Graceful Shutdown Handler) ====================
    while (!shutdown_requested) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    // ==================== Thread Cleanup ====================
    spdlog::warn("[main] Shutdown requested - waiting for threads to complete...");
  
    receiver_thread.join();

    spdlog::info("[main] FixedPathSender thread exited, shutting down cleanly");
    return 0;
}

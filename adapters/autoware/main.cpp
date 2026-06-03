#include <iostream>
#include <sstream>
#include <thread>
#include <memory>
#include <algorithm>
#include <signal.h>
#include <atomic>

#include "autowareReceiver.h"
#include "config_reader.hpp"
#include "spdlog/spdlog.h"

// Global flag for graceful shutdown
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
                    spdlog::level::level_enum& spdlog_level)
{
    INIReader reader(path);

    std::string host = reader.Get("autoware", "host", "127.0.0.1");
    long port = reader.GetInteger("autoware", "port", 1883);
    adapter_server.address = "tcp://" + host + ":" + std::to_string(port);
    spdlog::info("[autoware::readConfigFile] MQTT address: {}", adapter_server.address);

    std::string topicsStr = reader.Get("autoware", "topic_subscribe", "aw/out/pose");
    std::string topic;
    std::istringstream iss(topicsStr);
    while (std::getline(iss, topic, ',')) {
        adapter_server.subscription_topic.push_back(topic);
        spdlog::info("[autoware::readConfigFile] Subscription topic: {}", topic);
    }

    adapter_server.publish_topic = reader.Get("autoware", "topic_publish", "messenger/adapters");
    spdlog::info("[autoware::readConfigFile] Publish topic: {}", adapter_server.publish_topic);
    adapter_server.client_id = reader.Get("autoware", "client_id", "clientAdapterAutoware");


    // --- SPDLOG Configuration --- //

    std::string spdlog_level_str = reader.Get("spdlog", "level", "info");
    std::string spdlog_level_str_lower = toLowerCase(spdlog_level_str);

    spdlog_level = spdlog::level::from_str(spdlog_level_str_lower);

    if (spdlog_level == spdlog::level::info && spdlog_level_str_lower != "info") {
        spdlog::warn("[autoware::readConfigFile] Unknown log level '{}', defaulting to 'info'", spdlog_level_str_lower);
    }
}

int main() {

    signal(SIGTERM, signal_handler);
    signal(SIGINT, signal_handler);

    data_mqtt_server mqtt_adapter;
    spdlog::level::level_enum spdlog_level;

    // Load config
    readConfigFile("/config.ini", mqtt_adapter, spdlog_level);

    // Set spdlog log level
    spdlog::set_level(spdlog_level);

    //Wait for 5 seconds before starting the app
    spdlog::info("[autoware::main]Waiting for 5 seconds before starting the adapter...");
    std::this_thread::sleep_for(std::chrono::seconds(5));


    // Start receiver
    AutowareDataReceiver receiver(mqtt_adapter, &shutdown_requested);
    std::thread receiver_thread(&AutowareDataReceiver::run, &receiver);

    while (!shutdown_requested) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    spdlog::warn("[autoware::main] Shutdown requested - waiting for threads to complete...");

    receiver_thread.join();

    spdlog::info("[autoware::main] AutowareDataReceiver thread exited, shutting down cleanly");
    return 0;
}

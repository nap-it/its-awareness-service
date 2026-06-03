#include <iostream>
#include <sstream>

#include "CamDataReceiver.h"
#include "VamDataReceiver.h"
#include "MessageSender.h"
#include "VruClusterProcessor.h"
#include "dataReceiverCommon.h"
#include "fileReader.h"
#include <filesystem>
#include <thread>

#include <memory>
#include <signal.h>
#include <atomic>

/**
 * @file main.cpp
 * @brief Entry point for the BasicService application.
 */

/**
 * @brief Global flag used to request a graceful shutdown.
 */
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
        shutdown_requested.store(true);
    }
}

/**
 * @brief Starts the BasicService runtime, loads configuration, and launches worker threads.
 *
 * The function configures signal handling, loads the application settings,
 * initializes shared state, and then starts the receiver and sender threads.
 *
 * @return int Exit status code.
 */
int main() {

    signal(SIGTERM, signal_handler);
    signal(SIGINT, signal_handler);

   
    data_mqtt_server mqtt_data;  ///< MQTT configuration for outgoing application data. 
    data_mqtt_server receiver_data; ///< MQTT configuration for the incoming receiver data. 
    data_mqtt_server mqtt_data_cluster; ///< MQTT configuration for cluster-related messages. 
    StationInfo station_info; ///< Station metadata loaded from configuration. 
    VehicleCharacteristics vehicle_characteristics; ///< Vehicle-specific characteristics loaded from configuration. 
    VruCharacteristics vru_characteristics; ///< VRU-specific characteristics loaded from configuration.
    MessageConfig message_config; ///< Message-level runtime configuration.
    spdlog::level::level_enum spdlog_level; ///< Log level used by spdlog.
    bool performanceLogsSender; ///< Enables performance logging in the sender and receivers.

    // Read configuration file
    bool config_loaded = readConfigFile("/config.ini", mqtt_data, receiver_data, mqtt_data_cluster, station_info, vehicle_characteristics, vru_characteristics, message_config, spdlog_level, performanceLogsSender);
    
    if (!config_loaded) {
        spdlog::error("[main] Failed to load configuration file.");
        return 1;
    }

    // Set spdlog level
    spdlog::set_level(spdlog_level);
    
    // Shared state initialization    
    std::shared_ptr<SharedMessageData> message_shared_data = std::make_shared<SharedMessageData>(); ///< Shared message container exchanged between producer and consumer threads. 
    std::shared_ptr<std::mutex> message_info_mutex = std::make_shared<std::mutex>(); ///< Mutex protecting access to shared CAM/VAM data.
    std::shared_ptr<ClusterState> cluster_state = std::make_shared<ClusterState>(ClusterState::VRU_IDLE); ///< Current VRU clustering state shared across components.
    std::shared_ptr<PendingAction> pending_action = std::make_shared<PendingAction>(PendingAction::NONE); ///< Pending cluster action requested by the processor.

    MessageSender msg_sender(message_shared_data, message_info_mutex, mqtt_data, message_config, vehicle_characteristics, station_info, cluster_state, pending_action, performanceLogsSender, &shutdown_requested);
    
    // Start threads
    std::thread sender_thread(&MessageSender::run, &msg_sender);
    std::thread receiver_thread;
    std::unique_ptr<CamDataReceiver> cam_data_receiver;
    std::unique_ptr<VamDataReceiver> vam_data_receiver;
    std::unique_ptr<VruClusterProcessor> vru_cluster_processor;
    std::unique_ptr<std::thread> cluster_processor_thread = nullptr;
    
    if (message_config.messageType == "CAM") {
        cam_data_receiver = std::make_unique<CamDataReceiver>(message_shared_data, message_info_mutex, receiver_data, station_info, vehicle_characteristics, performanceLogsSender, &shutdown_requested);
        spdlog::info("[Messenger] Initializing CAM Data Receiver");
        receiver_thread = std::thread(&CamDataReceiver::run, cam_data_receiver.get());
    }
    else {
        vam_data_receiver = std::make_unique<VamDataReceiver>(message_shared_data, message_info_mutex, receiver_data, station_info, vru_characteristics, performanceLogsSender, &shutdown_requested);
        
        if (message_config.vruCluster == 1) {
            spdlog::info("[Messenger] VRU Clustering is enabled");
            vru_cluster_processor = std::make_unique<VruClusterProcessor>(message_shared_data, message_info_mutex, mqtt_data_cluster, station_info, message_config, cluster_state, pending_action,vru_characteristics, performanceLogsSender, &shutdown_requested);
            cluster_processor_thread = std::make_unique<std::thread>(&VruClusterProcessor::run, vru_cluster_processor.get());
        }
        
        spdlog::info("[Messenger] Initializing VAM Data Receiver");
        receiver_thread = std::thread(&VamDataReceiver::run, vam_data_receiver.get());
    }


    // Main thread waits for shutdown signal
    while (!shutdown_requested) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    
    // Join threads before exiting to ensure graceful shutdown
    if (sender_thread.joinable()) {
        sender_thread.join();
    }
    if (receiver_thread.joinable()) {
        receiver_thread.join();
    }
    
    if (cluster_processor_thread && cluster_processor_thread->joinable()) {
        cluster_processor_thread->join();
    }

    return 0;
}

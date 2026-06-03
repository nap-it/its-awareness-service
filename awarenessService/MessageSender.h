#ifndef MESSAGESENDER_H
#define MESSAGESENDER_H

#include <thread>
#include <chrono>
#include <mutex>
#include <math.h>
#include <cmath>
#include <sstream>
#include <filesystem>
#include <iostream>
#include <atomic>
#include <rapidjson/document.h>
#include "rapidjson/stringbuffer.h"
#include "rapidjson/writer.h"
#include "spdlog/spdlog.h"
#include "spdlog/sinks/basic_file_sink.h"
#include "mqttwrapper.h"
#include "dataStructures.h"

/**
 * @file MessageSender.h
 * @brief Publishes CAM/VAM messages over MQTT based on ETSI triggering rules.
 */

/**
 * @class MessageSender
 * @brief Generates and publishes CAM (Cooperative Awareness Messages) and VAM (Vulnerable Road User Awareness Messages).
 *
 * This class monitors shared message containers, applies ETSI-defined triggering rules,
 * publishes messages via MQTT when conditions are met.
 */
class MessageSender
{
public:
    /**
     * @brief Constructor for the MessageSender class.
     *
     * @param msg_shared_data Shared pointer to the message containers (CAM/VAM).
     * @param msgInfo_mutex Shared pointer to the mutex protecting message containers.
     * @param mqtt_data MQTT configuration for publishing messages.
     * @param message_config Message type and feature configuration (CAM, VAM, clustering).
     * @param vehicle_characteristics Vehicle-specific characteristics (length, width, role).
     * @param station_info Station metadata (ID, type).
     * @param cluster_state Shared VRU clustering state.
     * @param pending_action Shared pending cluster action.
     * @param performanceLogs Enable performance logging to CSV.
     */
    MessageSender(std::shared_ptr<SharedMessageData> msg_shared_data,
              std::shared_ptr<std::mutex> msgInfo_mutex,
              data_mqtt_server mqtt_data,
              MessageConfig message_config,
              VehicleCharacteristics vehicle_characteristics,
              StationInfo station_info,
              std::shared_ptr<ClusterState> cluster_state,
              std::shared_ptr<PendingAction> pending_action,
              bool performanceLogs,
              std::atomic<bool> *shutdown_flag);

    /**
     * @brief Main execution loop for message publishing.
     *
     * Continuously monitors shared data and publishes CAM or VAM messages based on:
     * - ETSI triggering rules (time, distance, heading, speed changes).
     * - VRU clustering state and operations (if enabled).
     *
     * Runs until the application terminates.
     */
    void run();

private:

    /**
     * @brief Determines which optional containers to publish in the current message.
     *
     * The shared message mutex must be held by the caller.
     * @param time_now Time now in milliseconds since UNIX epoch.
     * @param low_frequency_sent Time when the low frequency container was last sent.
     * @return Structure indicating which optional containers to publish.
     */
    optionalContainers containersToPublish(unsigned long int time_now, unsigned long int low_frequency_sent);


    /**
     * @brief Copies the current shared containers into a complete publishable message.
     *
     * The shared message mutex must be held by the caller.
     * @param generationDeltaTime The CAM/VAM generation delta time.
     * @param optional_containers_to_publish Structure indicating which optional containers to publish.
     * @param message Destination message document.
     */
    void copyMessage(unsigned int generationDeltaTime, optionalContainers optional_containers_to_publish, rapidjson::Document &message);

    /**
     * @brief Applies one send-cycle update to the VRU cluster operation container.
     *
     * The shared message mutex must be held by the caller.
     */
    void updateVruClusterOperationContainer();

    /**
     * @brief Clears completed VRU cluster operation containers after they have been copied.
     *
     * The shared message mutex must be held by the caller.
     */
    void clearCompletedVruClusterOperationContainer();

    /**
     * @brief Publishes a copied CAM message over MQTT.
     * @param message Message snapshot to publish.
     * @param time_now Time now in milliseconds since UNIX epoch.
     */
    void publishCam(rapidjson::Document &message, unsigned long int time_now);


    /**
     * @brief Publishes a copied VAM message over MQTT.
     * @param message Message snapshot to publish.
     * @param time_now Time now in milliseconds since UNIX epoch.
     */
    void publishVam(rapidjson::Document &message, unsigned long int time_now);

    /**
     * @brief Checks if the message and publishes the message in MQTT.
     * The message is only blocked (not published) if **all** required fields are found  to be set to the 'unavailable'.
     * @param message Message to be published.
     * @return True if the message was successfully published to the MQTT broker. False otherwise.
     */
    bool mqttPublish(rapidjson::Document & message);

    /**
     * @brief Retrieves the current station dynamics information from the shared data.
     *
     * The shared message mutex must be held by the caller.
     * @return The current station dynamics information.
     */
    stationDynamicsInfo getCurrentStationInfo();

    /**
     * @brief Determines if a new message should be sent based on the current time and vehicle state.
     * @param time_now Time now in milliseconds since UNIX epoch.
      * @param last_message Structure containing information about the last message sent.
      * @param current_station_info Current station dynamics information.
     * @return True if a new message should be sent, false otherwise.
     */
    bool shouldSendMessage(unsigned long int time_now, last_message_sent last_message, stationDynamicsInfo current_station_info);

    /**
     * @brief Calculates the value of GenerationDeltaTime according to the ETSI standards.
     * @param time_now Time now in milliseconds since UNIX epoch.
     * @return The value of GenerationDeltaTime.
     */
    unsigned int calculateGenerationDeltaTime(unsigned long int time_now);




    /**
    * @brief Converts degrees to radians.
    * @param degree Angle in degrees.
    * @return Angle in radians.
    */
    double toRadians(double degree);

    /**
    * @brief Calculates the Haversine distance between two geographic coordinates.
    * @param lat1 Latitude of the first point in degrees.
    * @param lon1 Longitude of the first point in degrees.
    * @param lat2 Latitude of the second point in degrees.
    * @param lon2 Longitude of the second point in degrees.
    * @return Distance between the two points in meters.
    */
    double haversine(double lat1, double lon1, double lat2, double lon2);

    const int PERIOD_RUN_FUNCTION_MS = 100;   ///< Period to run the main function in milliseconds.

    MqttWrapper mqtt_server_;                   ///< MQTT object for communication.
    data_mqtt_server mqtt_data_;                ///< Data for the configuration for the MQTT connection.
    std::shared_ptr<SharedMessageData> msg_shared_data_;   ///< Shared pointer to the message containers.
    std::shared_ptr<std::mutex> msgInfo_mutex_; ///< Mutex protecting access to shared message containers.
    VehicleCharacteristics vehicle_characteristics_; ///< Vehicle-specific characteristics loaded from configuration.
    StationInfo station_info_; ///< Station metadata loaded from configuration.
    MessageConfig message_config_; ///< Message type and runtime feature configuration.
    last_message_sent last_message_sent_; ///< State of the last published message, used to check triggering rules.
    std::shared_ptr<ClusterState> cluster_state_; ///< Current VRU clustering state.
    std::shared_ptr<PendingAction> pending_action_; ///< Pending cluster action to execute.
    std::chrono::steady_clock::time_point join_deadline_;
    std::chrono::steady_clock::time_point breakup_deadline_;
    std::chrono::steady_clock::time_point leave_deadline_;
    bool leave_timer_started_ = false;
    bool join_timer_started_ = false;
    bool breakup_timer_started_ = false;
    // File logger
    std::shared_ptr<spdlog::logger> sender_file_logger_; ///< Logger for performance metrics (optional).
    bool performanceLogs_; ///< Flag to enable performance logging.
    std::atomic<bool> *shutdown_flag_; ///< Shared shutdown flag used to stop the publishing loop.

    // ETSI constants for message generation
    const unsigned int MAX_TIME_PERIOD_MS = 1000; ///< Maximum time period between messages (milliseconds).
    const unsigned int MIN_DISTANCE_M = 4; ///< Minimum distance traveled to trigger a message (meters).
    const unsigned int MIN_HEADING_CHANGE_DEG = 4; ///< Minimum heading change to trigger a message (degrees).
    const double MIN_SPEED_CHANGE_MPS = 0.5; ///< Minimum speed change to trigger a message (meters/second).
    const unsigned int CAM_LOW_FREQUENCY_PERIOD = 500; ///< Period of low-frequency container for CAMs (milliseconds).
    const unsigned int VAM_LOW_FREQUENCY_PERIOD = 2000; ///< Period of low-frequency container for VAMs (milliseconds).
    const double EARTH_RADIUS_M = 6371000.0; ///< Average radius of Earth (meters).

};

#endif // MESSAGESENDER_H

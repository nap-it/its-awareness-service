#include <iostream>
#include <sstream>
#include <string>

#include "config_reader.hpp"
#include "dataStructures.h"
#include "mqttwrapper.h"

/**
 * @brief Converts all characters of a string to lower case.
 * @param input string to be converted to lower case.
 * @return string in lower case.
 */
std::string toLowerCase(std::string input);

/**
 * @brief Converts all characters of a string to UPPER CASE.
 * @param input string to be converted to upper case.
 * @return string in upper case.
 */
std::string toUpperCase(std::string input);


/**
 * @brief Reads MQTT configuration from a specified configuration file.
 * @param path Path to the configuration file.
 * @param data_server data structure containing MQTT configuration for MessageSender.
 * @param receiver_server data structure containing MQTT configuration for DataReceiver.
 * @param mqtt_data_cluster data structure containing MQTT configuration for Cluster processing.
 * @param station_info Station information structure.
 * @param vehicle_characteristics Vehicle characteristics structure.
 * @param vru_characteristics VRU characteristics structure.
 * @param message_config Message configuration structure.
 * @param spdlog_level spdlog logging level.
 * @param performanceLogsSender Flag to enable performance logging for MessageSender.
 * 
 * @return true if the configuration file was read successfully, false otherwise.
 */
bool readConfigFile(const std::string& path, 
    data_mqtt_server& data_server, 
    data_mqtt_server& receiver_server,
    data_mqtt_server& mqtt_data_cluster,
    StationInfo& station_info,
    VehicleCharacteristics& vehicle_characteristics,
    VruCharacteristics& vru_characteristics,
    MessageConfig& message_config,
    spdlog::level::level_enum& spdlog_level,
    bool& performanceLogsSender);

#ifndef FIXED_PATH_SENDER_H
#define FIXED_PATH_SENDER_H

#include "mqttwrapper.h"
#include "rapidjson/document.h"
#include "spdlog/spdlog.h"
#include "rapidjson/stringbuffer.h"
#include "rapidjson/writer.h"
#include "config_reader.hpp"
#include <memory>
#include <mutex>
#include <chrono>
#include <thread>
#include <vector>
#include <fstream>
#include <sstream>


/**
 * @brief Holds a single waypoint for the fixed-path sender.
 */
struct dynamics{
    double latitude;  ///< Latitude in degrees.
    double longitude; ///< Longitude in degrees.
    double speed;     ///< Speed in m/s.
    double heading;   ///< Heading in degrees.
};

/**
 * @brief Class for publishing fixed-path waypoint data over MQTT.
 *
 */
class FixedPathSender {
public:
    /**
     * @brief Constructor.
     *
     * @param mqtt_data Configuration for the MQTT connection.
     * @param file_data Path to the file with fixed-path waypoint data.
     * @param period_sending Period for sending fixed-path information.
     * @param shutdown_flag Shared shutdown flag used to stop the send loop.
     */
    FixedPathSender(const data_mqtt_server& mqtt_data, std::string file_data, int period_sending, std::atomic<bool> *shutdown_flag);

    /**
     * @brief Starts the fixed-path send loop.
     *
     * Reads all waypoints from the configured file, then cycles through them
     * repeatedly, sending each one and sleeping for period_sending_ milliseconds,
     * until shutdown is requested.
     */
    void run();
    
private:
    
    /**
     * @brief Serialises one waypoint to JSON and publishes it via MQTT.
     *
     * @param data The dynamics waypoint to send.
     */
    void sendInfo(dynamics data);

    /**
     * @brief Reads a text file of fixed-path waypoints into a vector.
     *
     * Each line must contain four space- or comma-separated values:
     * latitude, longitude, speed and heading. Empty lines and lines
     * starting with '#' are skipped.
     *
     * @param filepath Path to the waypoint file.
     * @return Vector of dynamics structs parsed from the file.
     */
    std::vector<dynamics> readDataFromFile(const std::string& filepath);


    data_mqtt_server mqtt_data_;                  ///< Configuration for the MQTT connection.
    MqttWrapper mqtt_server_;                     ///< MQTT server for publishing messages.

    std::string file_name_;                     ///< Path to the file with the fixed data

    int period_sending_;               ///< Period for sending fixed-path information.
    std::atomic<bool> *shutdown_flag_; ///< Shared shutdown flag.

};

#endif // FIXED_PATH_SENDER_H

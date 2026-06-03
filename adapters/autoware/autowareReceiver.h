#ifndef AUTOWARERECEIVER_H
#define AUTOWARERECEIVER_H

#include <memory>
#include <mutex>
#include <chrono>
#include <thread>
#include <atomic>
#include <cmath>
#include "mqttwrapper.h"
#include "rapidjson/document.h"
#include "spdlog/spdlog.h"
#include "rapidjson/stringbuffer.h"
#include "rapidjson/writer.h"



/**
 * @brief Class for collecting and processing PIX information from info.ini
 *
 */
class AutowareDataReceiver {
public:
    /**
     * @brief Constructor.
     *
     * @param mqtt_data Configuration for the MQTT connection.
     * @param shutdown_flag Pointer to the shutdown flag.
     */
    AutowareDataReceiver(const data_mqtt_server& mqtt_data, std::atomic<bool> *shutdown_flag);

    /**
     * @brief Main function to start the data receiving process.
     */
    void run();

private:
    /*
     * @brief Callback function for handling incoming MQTT messages.
     *
     * @param topic The topic of the received message.
     * @param message The content of the received message.
     */
    void onMessage(std::string topic, std::string message);

    /*
        * @brief Helper function to read a numeric field from a JSON document.
        *
        * @param document The JSON document to read from.
        * @param field The name of the field to read.
        * @param value Reference to store the read value.
        * @return True if the field was successfully read and is a number, false otherwise.
    */
    bool readNumberField(const rapidjson::Document& document, const char* field, double& value) const;

    data_mqtt_server mqtt_data_;    //< Configuration for the MQTT connection.
    MqttWrapper mqtt_server_;   //< MQTT wrapper for handling MQTT communication.
    std::atomic<bool> *shutdown_flag_; //< Shared shutdown flag used to stop the receiver loop.

    static constexpr double RAD_TO_DEG = 180.0 / 3.14159265358979323846; //< Constant for converting radians to degrees.
};

#endif // AUTOWARERECEIVER_H

#ifndef RSURECEIVER_H
#define RSURECEIVER_H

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
#include <atomic>
#include <algorithm>


/**
 * @brief Class for collecting and processing RSU information from info.ini
 *
 */
class RSUDataReceiver {
public:
    /**
     * @brief Constructs the RSUDataReceiver.
     *
     * @param mqtt_data Configuration for the MQTT connection.
     * @param period_sending Interval in milliseconds between successive RSU info sends.
     * @param shutdown_flag Pointer to a shared atomic boolean flag for graceful shutdown.
     */
    RSUDataReceiver(const data_mqtt_server& mqtt_data, int period_sending, std::atomic<bool> *shutdown_flag);

    /**
     * @brief Starts the RSU sender loop.
     *
     * Loads RSU configuration from the INI file, then repeatedly calls
     * sendRSUInfo() at the configured interval until shutdown is requested.
     */
    void run();
    
private:
    
    /**
     * @brief Loads RSU configuration from an INI file.
     *
     * Reads station identity and mobility parameters (interface, channel, txPower,
     * bandwidth, stationType, macAddress, latitude, longitude) from @p path.
     *
     * @param path Path to the INI file.
     * @return True if the INI file was loaded successfully, false otherwise.
     */
    bool loadRSUInfoFromINI(const std::string& path);

    /**
     * @brief Serialises the current RSU position to JSON and publishes it via MQTT.
     */
    void sendRSUInfo();


    data_mqtt_server mqtt_data_;                  ///< Configuration for the MQTT connection.
    std::mutex data_mutex_;      ///< Mutex for synchronizing access to RSU information.
    MqttWrapper mqtt_server_;                     ///< MQTT server for publishing messages.

    std::string ini_path_ = "/info.ini";                    ///< Path to the INI file.
    int period_sending_;               ///< Period for sending RSU information.
    std::atomic<bool> *shutdown_flag_;  ///< Shared shutdown flag.

    double latitude_;            ///< RSU latitude in degrees.
    double longitude_;           ///< RSU longitude in degrees.
};

#endif // RSURECEIVER_H

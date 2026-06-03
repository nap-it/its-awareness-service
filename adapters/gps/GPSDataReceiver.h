#ifndef GPSDATARECEIVER_H
#define GPSDATARECEIVER_H

#include <gps.h>
#include "spdlog/spdlog.h"
#include "dataStructure.h"
#include "mqttwrapper.h"
#include <rapidjson/document.h>
#include "rapidjson/stringbuffer.h"
#include "rapidjson/writer.h"
#include <atomic>
#include <memory>
#include <mutex>
#include <string>

/**
 * @brief Class for reading GPS data.
 *
 * This class provides an interface for reading GPS data from gpsd.
 */
class GPSReader {
public:
    /**
     * @brief Constructor.
     *
     * Connects to the gpsd server using the provided host and port.
     *
     * @param host gpsd host.
     * @param port gpsd port.
     */
    GPSReader(const std::string& host, const std::string& port);

    /**
     * @brief Destructor.
     */
    ~GPSReader();

    /**
     * @brief Reads the current GPS location data.
     *
     * @param latitude Output parameter for the latitude in degrees.
     * @param longitude Output parameter for the longitude in degrees.
     * @param altitude Output parameter for the altitude in meters.
     * @param speed Output parameter for the speed in meters per second.
     * @param heading Output parameter for the heading in degrees.
     * @return True if the location data was read successfully, false otherwise.
     */
    bool readLocation(double &latitude, double &longitude, double &altitude, double &speed, double &heading);

private:
    gps_data_t gps_data;     ///< Internal GPS data structure (defined in gps.h)

};

/**
 * @brief Class for colleting and processing GPS data.
 *
 * This class collects GPS data and make the data available through share memory.
 */
class GPSDataReceiver {
public:
    /**
     * @brief Constructs the GPSDataReceiver.
     *
     * @param GPSInfo_shared Shared pointer to the GPSInfo object containing GPS data.
     * @param data_mutex Shared pointer to the mutex for synchronizing access to GPSInfo.
     * @param mqtt_data Configuration for the MQTT connection.
     * @param gps_config Configuration for connecting to the GPS.
     * @param shutdown_flag Shared pointer to the atomic flag for graceful shutdown.
     */
    GPSDataReceiver(std::shared_ptr<GPSInfo> GPSInfo_shared,
        std::shared_ptr<std::mutex> data_mutex,
        data_mqtt_server mqtt_data,
        GPSConfig gps_config,
        std::atomic<bool> *shutdown_flag);

    /**
     * @brief Starts the GPS data receiver loop.
     *
     * Blocks until an initial GPS fix is acquired, then continuously calls
     * updateGPSdata() to read and publish GPS data.
     */
    void run();

private:
    /**
     * @brief Reads the latest GPS fix and publishes it as a JSON MQTT message.
     *
     * Only non-NaN fields are included in the published document.
     */
    void updateGPSdata();

    GPSReader gps_reader_;      ///< Object to collect GPS data
    MqttWrapper mqtt_server_;       ///< MQTT object for communication.
    data_mqtt_server mqtt_data_;    ///< Data for the configuration for the MQTT connection.
    std::shared_ptr<GPSInfo> GPSInfo_shared_;   ///< Shared pointer to CAM information.
    std::shared_ptr<std::mutex> data_mutex_;    ///< Mutex for synchronizing access to CAM information.
    std::atomic<bool> *shutdown_flag_; ///< Shared shutdown flag.

};



#endif //GPSDATARECEIVER_H

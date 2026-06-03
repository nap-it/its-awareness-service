#ifndef DATARECEIVERCOMMON_H
#define DATARECEIVERCOMMON_H

#include <memory>
#include <thread>
#include <mutex>
#include <atomic>
#include <optional>
#include <unordered_map>
#include <vector>

#include "MessageSender.h"
#include "VruClusterProcessor.h"
#include "spdlog/spdlog.h"
#include "mqttwrapper.h"

// Forward declarations if needed
// class SharedMessageData;
// class data_mqtt_server;
// class VehicleFixedData;

#define UPDATE_VALUE_TIMEOUT_MS 1500
class dataReceiverCommon
{
public:
    /**
     * @brief Constructor initializing common receiver state shared by CAM and VAM receivers.
     * @param msg_shared_data Shared message container data.
     * @param msgInfo_mutex Mutex protecting shared message data.
     * @param station_info Station identification and type.
     * @param messageType Message family handled by this receiver.
     */
    dataReceiverCommon(
              std::shared_ptr<SharedMessageData> msg_shared_data,
              std::shared_ptr<std::mutex> msgInfo_mutex,
              StationInfo station_info,
              std::string messageType
            );

    /**
     * @brief Creates the BasicContainer with station type and unavailable reference position values.
     */
    void create_basic_container();

    /**
     * @brief Updates BasicContainer from received JSON values.
     * @param receivedJson JSON document containing basic-container fields.
     * @param timestamp ETSI generation delta time for freshness tracking.
     */
    void update_basic_container(rapidjson::Document *receivedJson, unsigned int timestamp);

protected:
    /**
     * @brief Expires stale BasicContainer values and updates basic-container availability.
     * @param time_now Current ETSI generation delta time.
     */
    void expireStaleBasicContainerValues(unsigned int time_now);

    /**
     * @brief Checks whether the current basic reference position has usable latitude, longitude, and altitude.
     * @return true when all reference-position values are numeric and not ETSI unavailable sentinels.
     */
    bool isBasicReferencePositionAvailable() const;

private:
    /**
     * @brief Supported primitive value types for basic-container validation.
     */
    enum class BasicValueType {
        Integer,
        Number
    };

    /**
     * @brief Validation and unavailable-value metadata for one BasicContainer input field.
     */
    struct BasicFieldSpec {
        BasicValueType type;
        double min;
        double max;
        bool has_unavailable;
        double unavailable;
    };

    /**
     * @brief Field metadata used for BasicContainer validation and unavailable-value handling.
     */
    const std::unordered_map<std::string, BasicFieldSpec> BasicField = {
        {"stationType", {BasicValueType::Integer, 1, 255, true, 0}},
        {"latitude", {BasicValueType::Number, -90.0, 90.0, true, 900000001}},
        {"longitude", {BasicValueType::Number, -180.0, 180.0, true, 1800000001}},
        {"semiMajorAxisLength", {BasicValueType::Integer, 1, 4094, true, 4095}},
        {"semiMinorAxisLength", {BasicValueType::Integer, 1, 4094, true, 4095}},
        {"semiMajorAxisOrientation", {BasicValueType::Number, 0.0, 360.0, true, 3601}},
        {"altitudeValue", {BasicValueType::Number, -1000.0, 8000.0, true, 800001}},
        {"altitudeConfidence", {BasicValueType::Integer, 0, 14, true, 15}},
    };

    /**
     * @brief Reads and validates one BasicContainer input value from received JSON.
     * @param receivedJson JSON document containing incoming fields.
     * @param field Field name to read and remove from the document.
     * @return Validated numeric value, or std::nullopt if missing/invalid.
     */
    std::optional<double> readValue(rapidjson::Document *receivedJson, const std::string &field);

    /**
     * @brief Updates freshness tracking for a basic field, removing unavailable values from tracking.
     * @param field Field freshness key.
     * @param timestamp ETSI generation delta time.
     * @param value Received value used to detect unavailable sentinel values.
     */
    void markChangedValue(const std::string &field, unsigned int timestamp, double value);

    /**
     * @brief Updates the shared BasicContainer availability flag from current freshness tracking.
     */
    void updateBasicContainerAvailabilityStatus();

    /**
     * @brief Returns the configured unavailable value for a basic field as an integer.
     * @param field Basic field name.
     * @return ETSI unavailable sentinel value.
     */
    int unavailableInt(const std::string &field);

    // Shared resources
    std::shared_ptr<SharedMessageData> msg_shared_data_;
    std::shared_ptr<std::mutex> msgInfo_mutex_;
    StationInfo station_info_;
    std::string messageType_;
    std::unordered_map<std::string, unsigned int> changed_values_ts_;
};

#endif // DATARECEIVERCOMMON_H

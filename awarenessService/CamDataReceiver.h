/**
 * @file CamDataReceiver.h
 * @brief Receives and processes Cooperative Awareness Messages (CAM) from MQTT and manages CAM container structures.
 */

#ifndef CAMDATARECEIVER_H
#define CAMDATARECEIVER_H

#include <thread>
#include <chrono>
#include <atomic>
#include <cstddef>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <sstream>
#include <vector>

#include <rapidjson/document.h>
#include "rapidjson/stringbuffer.h"
#include "rapidjson/writer.h"
#include "spdlog/spdlog.h"
#include "spdlog/sinks/basic_file_sink.h"
#include "mqttwrapper.h"
#include "dataStructures.h"
#include "dataReceiverCommon.h"


#define UPDATE_VALUE_TIMEOUT_MS 1500 ///< Timeout in milliseconds for parameter update detection

/**
 * @class CamDataReceiver
 * @brief Manages creation and updates of ETSI Cooperative Awareness Messages (CAM).
 *
 * CamDataReceiver handles the complete lifecycle of CAM data structures, including:
 * - Creating initial CAM containers (basic, high-frequency, low-frequency, special vehicle)
 * - Subscribing to MQTT topics for receiving vehicle data updates
 * - Updating CAM containers with incoming sensor/position data
 * - Managing container serialization for MQTT publication
 * - Supporting both basic vehicles and RSUs (Road Side Units)
 */
class CamDataReceiver : public dataReceiverCommon
{
public:
    /**
     * @brief Constructor initializing CAM data receiver with MQTT and shared data.
     * @param cam_shared_data Shared pointer to CAM container data structures
     * @param data_mutex Mutex protecting access to shared CAM data
     * @param mqtt_data MQTT server configuration for subscription
     * @param station_info Station identification and type (vehicle or RSU)
     * @param vehicle_characteristics Vehicle role and optional data flags
     * @param performanceLogs Enable performance logging for latency measurement
     * @param shutdown_flag Pointer to global shutdown flag for graceful termination
     */
    CamDataReceiver(std::shared_ptr<SharedMessageData> cam_shared_data,
                    std::shared_ptr<std::mutex> data_mutex,
                    data_mqtt_server mqtt_data,
                    StationInfo station_info,
                    VehicleCharacteristics vehicle_characteristics,
                    bool performanceLogs,
                    std::atomic<bool> *shutdown_flag
                  );

    /**
     * @brief Main execution loop for CAM data receiver.
     *
     * Waits for MQTT connection and monitors for incoming messages via onMessage callback.
     * Updates CAM container structures based on received sensor data from external sources.
     */
    void run();



private:

    /**
     * @brief Logical CAM container location for a tracked CAM field.
     */
    enum class CamFieldContainer {
        None,
        BasicVehicleHighFrequency,
        RsuHighFrequency,
        BasicVehicleLowFrequency,
        SpecialVehicle
    };

    /**
     * @brief Validation, unavailable-value, presence, and container metadata for one CAM field.
     */
    struct CamFieldSpec {
        MessageValueType type;
        double min;
        double max;
        bool has_unavailable;
        double unavailable;
        MessageFieldPresence presence;
        CamFieldContainer container = CamFieldContainer::None;
    };

   
    /**
     * @brief Callback invoked when MQTT message arrives on subscribed topics.
     * @param topic MQTT topic on which the message was received
     * @param msg Message payload in JSON format
     */
    void onMessage(const std::string &topic, const std::string &msg);

        /**
     * @brief Monitors and detects parameter changes that require CAM container updates.
     *
     * Periodically checks if received data differs from previously stored values,
     * triggering container updates when changes are detected beyond timeout thresholds.
     */
    void checkUpdateParameters();


    // ============== CAM Container Creation Methods ==============

    /**
     * @brief Initializes complete CAM structure with empty/unavailable values.
     *
     * Creates basic container, high-frequency container, low-frequency container,
     * and special vehicle container with ETSI-defined unavailable sentinel values.
     */
    void create_basic_cam_struct();

    /**
     * @brief Creates the HighFrequencyContainer based on station type.
     *
     * Dispatches to vehicle or RSU high-frequency container creation.
     */
    void create_high_frequency_container();

    /**
     * @brief Creates the LowFrequencyContainer with vehicle role and lights.
     */
    void create_low_frequency_container();

    /**
     * @brief Creates SpecialVehicleContainer based on vehicle role.
     *
     * Dispatches to appropriate special container type (public transport, emergency, etc.).
     */
    void create_special_vehicle_container();

    /**
     * @brief Creates BasicVehicleContainerHighFrequency with heading, speed, acceleration data.
     */
    void create_basic_vehicle_high_frequency_container();

    /**
     * @brief Creates RSUContainerHighFrequency for Road Side Unit specific data.
     */
    void create_rsu_high_frequency_container();

    /**
     * @brief Creates BasicVehicleContainerLowFrequency with exterior lights and path history.
     */
    void create_basic_vehicle_low_frequency_container();

    // ============== Special Vehicle Container Creation Methods ==============

    /**
     * @brief Creates PublicTransportContainer for public transit vehicles.
     */
    void create_publicTransportContainer();

    /**
     * @brief Creates SpecialTransportContainer for special transport (hazmat, oversized, etc.).
     */
    void create_specialTransportContainer();

    /**
     * @brief Creates DangerousGoodsContainer for hazardous material transport.
     */
    void create_dangerousGoodsContainer();

    /**
     * @brief Creates RoadWorksContainer for road maintenance/construction vehicles.
     */
    void create_roadWorksContainer();

    /**
     * @brief Creates RescueContainer for rescue and recovery vehicles.
     */
    void create_rescueContainer();

    /**
     * @brief Creates EmergencyContainer for emergency vehicles (police, ambulance).
     */
    void create_emergencyContainer();

    /**
     * @brief Creates SafetyCarContainer for safety escort vehicles.
     */
    void create_safetyCarContainer();

    // ============== Helpers Creation Methods ==============
    
    /**
     * @brief Creates ProtectedCommunicationZonesRSU structure within RSUContainerHighFrequency.
     */
    void create_protectedCommunicationZonesRSU();

    /**
     * @brief Creates AccelerationControl structure within BasicVehicleContainerHighFrequency.
     */
    void create_AccelerationControl();

    /**
     * @brief Creates SteeringWheelAngle structure within BasicVehicleContainerHighFrequency.
     */
    void create_SteeringWheelAngle();

    /**
     * @brief Creates AccelerationComponent structure.
     * @return rapidjson::Value representing the acceleration component
     */
    rapidjson::Value create_AccelerationComponent();

    /**
     * @brief Creates CenDsrcTollingZone structure within BasicVehicleContainerHighFrequency.
     */
    void create_cenDsrcTollingZone();


    // ============== CAM Container Update Methods ==============

    /**
     * @brief Updates all CAM containers based on received JSON message data.
     * @param msg JSON string containing updated vehicle/sensor parameters
     */
    void update_Cam_Struct(const std::string &msg);

    /**
     * @brief Updates HighFrequencyContainer based on station type.
     * @param receivedJson JSON document containing dynamics updates
     * @param timestamp ETSI generation delta time
     */
    void update_high_frequency_container(rapidjson::Document *receivedJson, unsigned int timestamp);

    /**
     * @brief Updates LowFrequencyContainer with lights and path history.
     * @param receivedJson JSON document containing lights and optional fields
     * @param timestamp ETSI generation delta time
     */
    void update_low_frequency_container(rapidjson::Document *receivedJson, unsigned int timestamp);

    /**
     * @brief Updates SpecialVehicleContainer based on vehicle role.
     * @param receivedJson JSON document with special vehicle data
     * @param timestamp ETSI generation delta time
     */
    void update_special_vehicle_container(rapidjson::Document *receivedJson, unsigned int timestamp);

    /**
     * @brief Updates BasicVehicleContainerHighFrequency with vehicle dynamics.
     * @param receivedJson JSON document with heading, speed, acceleration, curvature, etc.
     * @param timestamp ETSI generation delta time
     */
    void update_basic_vehicle_high_frequency_container(rapidjson::Document *receivedJson, unsigned int timestamp);

    /**
     * @brief Updates RSUContainerHighFrequency for road-side units.
     * @param receivedJson JSON document containing RSU-specific data
     * @param timestamp ETSI generation delta time
     */
    void update_rsu_high_frequency_container(rapidjson::Document *receivedJson, unsigned int timestamp);


    /**
     * @brief Updates BasicVehicleLowFrequencyContainer with lights and path history.
     * @param receivedJson JSON document containing lights and optional fields
     * @param timestamp ETSI generation delta time
     */
    void update_basic_vehicle_low_frequency_container(rapidjson::Document *receivedJson, unsigned int timestamp);

    /**
     * @brief Updates path history with current position delta.
     * Maintains a circular array of up to max_path_history_size_ previous position deltas for path reconstruction.
     */
     void updatePathHistory();
    
    /**
     * @brief Updates PublicTransportContainer with transit-specific data.
     * @param receivedJson JSON document with embarkation status and pt activation
     * @param timestamp ETSI generation delta time
     */
    void update_publicTransportContainer(rapidjson::Document *receivedJson, unsigned int timestamp);

    /**
     * @brief Updates SpecialTransportContainer with transport type and lights.
     * @param receivedJson JSON document with transport characteristics
     * @param timestamp ETSI generation delta time
     */
    void update_specialTransportContainer(rapidjson::Document *receivedJson, unsigned int timestamp);

    /**
     * @brief Updates DangerousGoodsContainer with hazmat classification.
     * @param receivedJson JSON document with goods code
     * @param timestamp ETSI generation delta time
     */
    void update_dangerousGoodsContainer(rapidjson::Document *receivedJson, unsigned int timestamp);

    /**
     * @brief Updates RoadWorksContainer with construction/maintenance info.
     * @param receivedJson JSON document with roadworks type and lane closures
     * @param timestamp ETSI generation delta time
     */
    void update_roadWorksContainer(rapidjson::Document *receivedJson, unsigned int timestamp);

    /**
     * @brief Updates RescueContainer with rescue vehicle indicators.
     * @param receivedJson JSON document with light/siren status
     * @param timestamp ETSI generation delta time
     */
    void update_rescueContainer(rapidjson::Document *receivedJson, unsigned int timestamp);

    /**
     * @brief Updates EmergencyContainer with emergency vehicle indicators.
     * @param receivedJson JSON document with lights and incident data
     * @param timestamp ETSI generation delta time
     */
    void update_emergencyContainer(rapidjson::Document *receivedJson, unsigned int timestamp);

    /**
     * @brief Updates SafetyCarContainer with safety escort indicators.
     * @param receivedJson JSON document with safety-specific data
     * @param timestamp ETSI generation delta time
     */
    void update_safetyCarContainer(rapidjson::Document *receivedJson, unsigned int timestamp);

    
    // ============== CAM Container emove/Set Unavalable Methods ==============
    
    /**
     * @brief Removes a stale optional CAM field/group from its logical container.
     * @param field Tracked optional field/group key.
     * @param container Logical container where the optional field/group is stored.
     */
    void removeCamFieldGroup(const std::string &field, CamFieldContainer container);

    /**
     * @brief Sets a stale mandatory CAM field to its unavailable value.
     * @param field Tracked mandatory field key.
     * @param spec Field metadata from cam_field_specs_.
     */
    void setMandatoryCamFieldUnavailable(const std::string &field, const CamFieldSpec &spec);

    /**
     * @brief Sets a stale mandatory BasicVehicleContainerHighFrequency field to unavailable.
     */
    void setMandatoryBasicVehicleHighFrequencyFieldUnavailable(const std::string &field, const CamFieldSpec &spec);

    /**
     * @brief Sets a stale mandatory BasicVehicleContainerLowFrequency field to unavailable.
     */
    void setMandatoryBasicVehicleLowFrequencyFieldUnavailable(const std::string &field, const CamFieldSpec &spec);

    /**
     * @brief Sets a stale mandatory SpecialVehicleContainer field to unavailable.
     */
    void setMandatorySpecialVehicleFieldUnavailable(const std::string &field, const CamFieldSpec &spec);

    /**
     * @brief Removes a stale optional BasicVehicleContainerHighFrequency field/group.
     */
    void removeBasicVehicleHighFrequencyField(const std::string &field);

    /**
     * @brief Removes a stale optional RSU high-frequency field/group.
     */
    void removeRsuHighFrequencyField(const std::string &field);

    /**
     * @brief Removes a stale optional SpecialVehicleContainer field/group.
     */
    void removeSpecialVehicleField(const std::string &field);

    /**
     * @brief Removes a stale optional PublicTransportContainer field/group.
     */
    void removePublicTransportField(const std::string &field);

    /**
     * @brief Removes a stale optional RoadWorksContainer field/group.
     */
    void removeRoadWorksField(const std::string &field);

    /**
     * @brief Removes a stale optional EmergencyContainer field/group.
     */
    void removeEmergencyField(const std::string &field);

    /**
     * @brief Removes a stale optional SafetyCarContainer field/group.
     */
    void removeSafetyCarField(const std::string &field);

    // ============== Helpers ==============
    /**
     * @brief Validates a received CAM field against cam_field_specs_.
     * @param container JSON object containing the field.
     * @param field JSON member name to validate.
     * @param spec_key Key used to find validation metadata in cam_field_specs_.
     * @return true when the field exists and matches type/range/unavailable rules.
     */
    bool validateCamField(rapidjson::Value &container, const std::string &field, const std::string &spec_key);

    /**
     * @brief Checks if a station type should be treated as a vehicle station.
     * @param station_type ETSI station type.
     * @return true when station_type belongs to vehicle_station_types_.
     */
    bool isVehicleStationType(unsigned int station_type) const;

    /**
     * @brief Checks whether a named member is not an unavailable CAM value.
     * @param container JSON object containing the field.
     * @param field JSON member name to inspect.
     * @param spec_key Key used to find unavailable metadata in cam_field_specs_.
     * @return true when the member exists and is usable.
     */
    bool isCamFieldValueAvailable(const rapidjson::Value &container, const std::string &field, const std::string &spec_key) const;

    /**
     * @brief Checks whether a JSON value is not an unavailable CAM value.
     * @param value JSON value to inspect.
     * @param spec_key Key used to find unavailable metadata in cam_field_specs_.
     * @return true when the value is usable.
     */
    bool isCamFieldValueAvailable(const rapidjson::Value &value, const std::string &spec_key) const;

    /**
     * @brief Reads a flat CauseCode/SubCauseCode pair from received CAM special-vehicle data.
     * @param received_json JSON object containing exactly one valid cause-code field.
     * @param cause_code_name Output cause-code field name.
     * @param sub_cause_code Output SubCauseCode value.
     * @return true if exactly one valid cause-code field was found and validated.
     */
    bool readCamCcAndScc(rapidjson::Value &received_json, std::string &cause_code_name, int &sub_cause_code) const;

    /**
     * @brief Updates freshness tracking for a CAM field or optional group.
     * @param field Tracked field/group key.
     * @param timestamp ETSI generation delta time.
     * @param value_available Whether the just-received value/group content is usable.
     */
    void markCamFieldUpdated(const std::string &field, unsigned int timestamp, bool value_available = true);

    /**
     * @brief Recomputes shared CAM container availability flags from current freshness tracking.
     */
    void updateCamContainerAvailabilityStatuses();

    /**
     * @brief Returns the configured unavailable value for a CAM field as an integer.
     */
    int unavailableCamInt(const std::string &field) const;

    /**
     * @brief Returns the configured unavailable value for a CAM boolean field.
     */
    bool unavailableCamBool(const std::string &field) const;

    /**
     * @brief Calculates the generation delta time for ETSI compliance.
     * @return Delta time in milliseconds
     */
    unsigned int calculateGenerationDeltaTime();


    // ============== Member Variables ==============

    std::shared_ptr<rapidjson::Document> camInfo_shared_; ///< Shared pointer to CAM data structure for synchronization with base class
    std::shared_ptr<std::mutex> camInfo_mutex_; ///< Mutex protecting access to CAM shared data structures

    rapidjson::Document basic_container_; ///< BasicContainer storing reference position and timestamp
    rapidjson::Document high_frequency_container_; ///< HighFrequencyContainer with vehicle dynamics
    rapidjson::Document low_frequency_container_; ///< LowFrequencyContainer with role and lights
    rapidjson::Document special_vehicle_container_; ///< SpecialVehicleContainer with role-specific data

    std::deque<std::array<float,4>> path_values_history_;     ///< Circular array storing path deltas: [lat_delta, lon_delta, alt_delta, timestamp]
    std::array<float,4> last_point_;     ///< Last position added to path history: [0]=latitude, [1]=longitude, [2]=altitude, [3]=timestamp

    std::unordered_map<std::string, unsigned int> changed_values_ts_;     ///< Timestamp tracking when each parameter last changed (for timeout detection)

    bool last_point_initialized_ = false; ///< Flag indicating whether initial path point has been set

    std::unordered_map<std::string, double> powerOf{{"1e-1",0.1},{"1e-2", 0.01},{"1e-7",0.0000001}};     ///< Map of power-of-10 values for unit conversion (e.g., "1e-2" -> 0.01)


    MqttWrapper mqtt_server_; ///< MQTT wrapper for subscribing to incoming vehicle/sensor data
    data_mqtt_server mqtt_data_; ///< MQTT configuration including topic and broker settings


    StationInfo station_info_; ///< Station identification (stationID, stationType)

    VehicleCharacteristics vehicle_characteristics_; ///< Vehicle role and optional container flags (e.g., emergency, hazmat)

    std::shared_ptr<SharedMessageData> cam_shared_data_; ///< Shared CAM container structures (basic, high-frequency, low-frequency, special)

    std::shared_ptr<spdlog::logger> receiver_file_logger_; ///< File logger for performance measurements
    bool performanceLogs_; ///< Flag enabling latency logging to CSV file

    
    OptionalValues optional_values_;  ///< Flags indicating which optional CAM containers to include in messages

    std::atomic<bool> *shutdown_flag_; ///< Pointer to global shutdown flag for graceful termination

    static constexpr std::array<unsigned int, 6> vehicle_station_types_{5, 6, 7, 8, 10, 11}; ///< ETSI station types corresponding to vehicles (car, bus, truck, motorcycle, pedestrian, cyclist)

    static constexpr std::size_t max_path_history_size_ = 23; ///< Maximum number of position deltas stored in path history 

    static constexpr float path_history_position_threshold_ = 0.000009F; ///<  Position-change threshold used to avoid adding path-history points for negligible movement. ~1 meter in latitude/longitude degrees


        /**
     * @brief Field metadata used for CAM validation, freshness handling, and stale-value cleanup.
     */
    const std::unordered_map<std::string, CamFieldSpec> cam_field_specs_{
        {"headingValue", {MessageValueType::Number, 0, 360, true, 3601, MessageFieldPresence::Mandatory, CamFieldContainer::BasicVehicleHighFrequency}},
        {"headingConfidence", {MessageValueType::Number, 0.1, 12.6, true, 127, MessageFieldPresence::Mandatory, CamFieldContainer::BasicVehicleHighFrequency}},
        {"speedValue", {MessageValueType::Number, 0, 163.82, true, 16383, MessageFieldPresence::Mandatory, CamFieldContainer::BasicVehicleHighFrequency}},
        {"speedConfidence", {MessageValueType::Number, 0.01, 1.26, true, 127, MessageFieldPresence::Mandatory, CamFieldContainer::BasicVehicleHighFrequency}},
        {"driveDirection", {MessageValueType::Integer, 0, 1, true, 2, MessageFieldPresence::Mandatory, CamFieldContainer::BasicVehicleHighFrequency}},
        {"vehicleLengthValue", {MessageValueType::Number, 0.1, 102.2, true, 1023, MessageFieldPresence::Mandatory, CamFieldContainer::BasicVehicleHighFrequency}},
        {"vehicleLengthConfidenceIndication", {MessageValueType::Integer, 0, 3, true, 4, MessageFieldPresence::Mandatory, CamFieldContainer::BasicVehicleHighFrequency}},
        {"vehicleWidth", {MessageValueType::Number, 0.1, 6.1, true, 62, MessageFieldPresence::Mandatory, CamFieldContainer::BasicVehicleHighFrequency}},
        {"longitudinalAcceleration", {MessageValueType::Number, 0, 0, false, 0, MessageFieldPresence::Mandatory, CamFieldContainer::BasicVehicleHighFrequency}},
        {"longitudinalAcceleration.value", {MessageValueType::Number, -16.0, 16.0, true, 161, MessageFieldPresence::Mandatory}},
        {"longitudinalAcceleration.confidence", {MessageValueType::Number, 0.1, 10.1, true, 102, MessageFieldPresence::Mandatory}},
        {"curvatureValue", {MessageValueType::Integer, -1023, 1022, true, 1023, MessageFieldPresence::Mandatory, CamFieldContainer::BasicVehicleHighFrequency}},
        {"curvatureConfidence", {MessageValueType::Integer, 0, 6, true, 7, MessageFieldPresence::Mandatory, CamFieldContainer::BasicVehicleHighFrequency}},
        {"curvatureCalculationMode", {MessageValueType::Integer, 0, 1, true, 2, MessageFieldPresence::Mandatory, CamFieldContainer::BasicVehicleHighFrequency}},
        {"yawRateValue", {MessageValueType::Number, -327.66, 327.66, true, 32767, MessageFieldPresence::Mandatory, CamFieldContainer::BasicVehicleHighFrequency}},
        {"yawRateConfidence", {MessageValueType::Integer, 0, 7, true, 8, MessageFieldPresence::Mandatory, CamFieldContainer::BasicVehicleHighFrequency}},
        {"accelerationControl", {MessageValueType::Integer, 0, 0, false, 0, MessageFieldPresence::Optional, CamFieldContainer::BasicVehicleHighFrequency}},
        {"brakePedalEngaged", {MessageValueType::Boolean, 0, 0, false, 0, MessageFieldPresence::Optional}},
        {"gasPedalEngaged", {MessageValueType::Boolean, 0, 0, false, 0, MessageFieldPresence::Optional}},
        {"emergencyBrakeEngaged", {MessageValueType::Boolean, 0, 0, false, 0, MessageFieldPresence::Optional}},
        {"collisionWarningEngaged", {MessageValueType::Boolean, 0, 0, false, 0, MessageFieldPresence::Optional}},
        {"accEngaged", {MessageValueType::Boolean, 0, 0, false, 0, MessageFieldPresence::Optional}},
        {"cruiseControlEngaged", {MessageValueType::Boolean, 0, 0, false, 0, MessageFieldPresence::Optional}},
        {"speedLimiterEngaged", {MessageValueType::Boolean, 0, 0, false, 0, MessageFieldPresence::Optional}},
        {"lanePosition", {MessageValueType::Integer, -1, 14, false, 0, MessageFieldPresence::Optional, CamFieldContainer::BasicVehicleHighFrequency}},
        {"steeringWheelAngle", {MessageValueType::Number, 0, 0, false, 0, MessageFieldPresence::Optional, CamFieldContainer::BasicVehicleHighFrequency}},
        {"steeringWheelAngleValue", {MessageValueType::Number, -766.5, 766.5, true, 768, MessageFieldPresence::Optional}},
        {"steeringWheelAngleConfidence", {MessageValueType::Integer, 1, 126, true, 127, MessageFieldPresence::Optional}},
        {"lateralAcceleration", {MessageValueType::Number, 0, 0, false, 0, MessageFieldPresence::Optional, CamFieldContainer::BasicVehicleHighFrequency}},
        {"lateralAcceleration.value", {MessageValueType::Number, -16.0, 16.0, true, 161, MessageFieldPresence::Optional}},
        {"lateralAcceleration.confidence", {MessageValueType::Number, 0.1, 10.1, true, 102, MessageFieldPresence::Optional}},
        {"verticalAcceleration", {MessageValueType::Number, 0, 0, false, 0, MessageFieldPresence::Optional, CamFieldContainer::BasicVehicleHighFrequency}},
        {"verticalAcceleration.value", {MessageValueType::Number, -16.0, 16.0, true, 161, MessageFieldPresence::Optional}},
        {"verticalAcceleration.confidence", {MessageValueType::Number, 0.1, 10.1, true, 102, MessageFieldPresence::Optional}},
        {"performanceClass", {MessageValueType::Integer, 1, 2, true, 0, MessageFieldPresence::Optional, CamFieldContainer::BasicVehicleHighFrequency}},
        {"cenDsrcTollingZone", {MessageValueType::Integer, 0, 0, false, 0, MessageFieldPresence::Optional, CamFieldContainer::BasicVehicleHighFrequency}},
        {"protectedZoneLatitude", {MessageValueType::Number, -90.0, 90.0, true, 900000001, MessageFieldPresence::Optional}},
        {"protectedZoneLongitude", {MessageValueType::Number, -180.0, 180.0, true, 1800000001, MessageFieldPresence::Optional}},
        {"cenDsrcTollingZoneId", {MessageValueType::Integer, 0, 134217727, false, 0, MessageFieldPresence::Optional}},
        {"protectedCommunicationZonesRSU", {MessageValueType::Integer, 0, 0, false, 0, MessageFieldPresence::Optional, CamFieldContainer::RsuHighFrequency}},
        {"protectedZoneType", {MessageValueType::Integer, 0, 1, false, 0, MessageFieldPresence::Optional}},
        {"expiryTime", {MessageValueType::Integer, 0, 4398046511.103, false, 0, MessageFieldPresence::Optional}},
        {"protectedZoneRadius", {MessageValueType::Integer, 1, 255, false, 0, MessageFieldPresence::Optional}},
        {"protectedZoneId", {MessageValueType::Integer, 0, 134217727, false, 0, MessageFieldPresence::Optional}},
        {"vehicleRole", {MessageValueType::Integer, 0, 15, false, 0, MessageFieldPresence::Mandatory, CamFieldContainer::BasicVehicleLowFrequency}},
        {"lowBeamHeadlightsOn", {MessageValueType::Boolean, 0, 0, false, 0, MessageFieldPresence::Mandatory, CamFieldContainer::BasicVehicleLowFrequency}},
        {"highBeamHeadlightsOn", {MessageValueType::Boolean, 0, 0, false, 0, MessageFieldPresence::Mandatory, CamFieldContainer::BasicVehicleLowFrequency}},
        {"leftTurnSignalOn", {MessageValueType::Boolean, 0, 0, false, 0, MessageFieldPresence::Mandatory, CamFieldContainer::BasicVehicleLowFrequency}},
        {"rightTurnSignalOn", {MessageValueType::Boolean, 0, 0, false, 0, MessageFieldPresence::Mandatory, CamFieldContainer::BasicVehicleLowFrequency}},
        {"daytimeRunningLightsOn", {MessageValueType::Boolean, 0, 0, false, 0, MessageFieldPresence::Mandatory, CamFieldContainer::BasicVehicleLowFrequency}},
        {"reverseLightOn", {MessageValueType::Boolean, 0, 0, false, 0, MessageFieldPresence::Mandatory, CamFieldContainer::BasicVehicleLowFrequency}},
        {"fogLightOn", {MessageValueType::Boolean, 0, 0, false, 0, MessageFieldPresence::Mandatory, CamFieldContainer::BasicVehicleLowFrequency}},
        {"parkingLightsOn", {MessageValueType::Boolean, 0, 0, false, 0, MessageFieldPresence::Mandatory, CamFieldContainer::BasicVehicleLowFrequency}},
        {"embarkationStatus", {MessageValueType::Boolean, 0, 0, false, 0, MessageFieldPresence::Mandatory, CamFieldContainer::SpecialVehicle}},
        {"ptActivation", {MessageValueType::Integer, 0, 0, false, 0, MessageFieldPresence::Optional, CamFieldContainer::SpecialVehicle}},
        {"ptActivationType", {MessageValueType::Integer, 1, 2, false, 0, MessageFieldPresence::Optional}},
        {"ptActivationData", {MessageValueType::Integer, 0, 255, false, 0, MessageFieldPresence::Optional}},
        {"heavyLoad", {MessageValueType::Boolean, 0, 0, false, 0, MessageFieldPresence::Mandatory, CamFieldContainer::SpecialVehicle}},
        {"excessWidth", {MessageValueType::Boolean, 0, 0, false, 0, MessageFieldPresence::Mandatory, CamFieldContainer::SpecialVehicle}},
        {"excessLength", {MessageValueType::Boolean, 0, 0, false, 0, MessageFieldPresence::Mandatory, CamFieldContainer::SpecialVehicle}},
        {"excessHeight", {MessageValueType::Boolean, 0, 0, false, 0, MessageFieldPresence::Mandatory, CamFieldContainer::SpecialVehicle}},
        {"lightBarActivated", {MessageValueType::Boolean, 0, 0, false, 0, MessageFieldPresence::Mandatory, CamFieldContainer::SpecialVehicle}},
        {"sirenActivated", {MessageValueType::Boolean, 0, 0, false, 0, MessageFieldPresence::Mandatory, CamFieldContainer::SpecialVehicle}},
        {"dangerousGoodsBasic", {MessageValueType::Integer, 0, 19, false, 0, MessageFieldPresence::Mandatory, CamFieldContainer::SpecialVehicle}},
        {"roadworksSubCauseCode", {MessageValueType::Integer, 1, 255, true, 0, MessageFieldPresence::Optional, CamFieldContainer::SpecialVehicle}},
        {"closedLanes", {MessageValueType::Integer, 0, 0, false, 0, MessageFieldPresence::Optional, CamFieldContainer::SpecialVehicle}},
        {"innerhardShoulderStatus", {MessageValueType::Integer, 0, 2, false, 0, MessageFieldPresence::Optional}},
        {"outerhardShoulderStatus", {MessageValueType::Integer, 0, 2, false, 0, MessageFieldPresence::Optional}},
        {"drivingLaneStatus", {MessageValueType::Integer, 0, 8191, false, 0, MessageFieldPresence::Optional}},
        {"ccAndScc", {MessageValueType::Integer, 0, 255, false, 0, MessageFieldPresence::Optional, CamFieldContainer::SpecialVehicle}},
        {"emergencyPriority", {MessageValueType::Integer, 0, 0, false, 0, MessageFieldPresence::Optional, CamFieldContainer::SpecialVehicle}},
        {"requestForRightOfWay", {MessageValueType::Boolean, 0, 0, false, 0, MessageFieldPresence::Optional}},
        {"requestForFreeCrossingAtATrafficLight", {MessageValueType::Boolean, 0, 0, false, 0, MessageFieldPresence::Optional}},
        {"trafficRule", {MessageValueType::Integer, 0, 4, false, 0, MessageFieldPresence::Optional, CamFieldContainer::SpecialVehicle}},
        {"speedLimit", {MessageValueType::Integer, 1, 255, false, 0, MessageFieldPresence::Optional, CamFieldContainer::SpecialVehicle}},
    };

    /**
     * @brief Valid DENM-style cause-code field names supported in CAM special vehicle incident indications.
     */
    inline static const std::unordered_set<std::string> valid_cause_codes_ = {
        "trafficCondition1",
        "accident2",
        "roadworks3",
        "detectedRoadworks4",
        "impassability5",
        "adhesion6",
        "aquaplaning7",
        "hazardousLocation-SurfaceCondition9",
        "hazardousLocation-ObstacleOnTheRoad10",
        "hazardousLocation-AnimalOnTheRoad11",
        "humanPresenceOnTheRoad12",
        "wrongWayDriving14",
        "rescueRecoveryAndMaintenanceWorkInProgress15",
        "adverseWeatherCondition-Wind17",
        "adverseWeatherCondition-Visibility18",
        "adverseWeatherCondition-Precipitation19",
        "violence20",
        "slowVehicle26",
        "dangerousEndOfQueue27",
        "publicTransportVehicleApproaching28",
        "dontPanic42",
        "vehicleBreakdown91",
        "postCrash92",
        "humanProblem93",
        "stationaryVehicle94",
        "emergencyVehicleApproaching95",
        "hazardousLocation-DangerousCurve96",
        "collisionRisk97",
        "signalViolation98",
        "dangerousSituation99",
        "railwayLevelCrossing100"
    };

};

#endif // CAMDATARECEIVER_H

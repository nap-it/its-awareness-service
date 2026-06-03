#ifndef VAMDATARECEIVER_H
#define VAMDATARECEIVER_H

#include <thread>
#include <chrono>
#include <atomic>
#include <mutex>
#include <unordered_map>
#include <array>
#include <sstream>
#include <rapidjson/document.h>
#include "rapidjson/stringbuffer.h"
#include "rapidjson/writer.h"
#include "spdlog/spdlog.h"
#include "spdlog/sinks/basic_file_sink.h"
#include "mqttwrapper.h"
#include "dataStructures.h"
#include "dataReceiverCommon.h"
#include <memory>
#include <signal.h>
#include <atomic>


#define UPDATE_VALUE_TIMEOUT_MS 1500

class VamDataReceiver: public dataReceiverCommon{
public:
    VamDataReceiver(std::shared_ptr<SharedMessageData> vam_shared_data,
                    std::shared_ptr<std::mutex> data_mutex,
                    data_mqtt_server mqtt_data,
                    StationInfo station_info,
                    VruCharacteristics vru_characteristics,
                    bool performanceLogs,
                    std::atomic<bool> *shutdown_flag);

    void run();
    void checkUpdateParameters();

    void create_basic_vam_struct();
    void update_Vam_Struct(const std::string &msg);

private:
    
      /**
       * @brief Top-level VRU profile.
       * Maps to the CHOICE selector of VruProfileAndSubprofile (ETSI TS 103 300-3 CDD V2.1.1).
       */
      enum class VruProfile : uint8_t {
          pedestrian   = 0,
          bicyclist      = 1,
          motorcylist = 2,
          animal       = 3
      };

    /**
     * @brief Logical VAM container location for a tracked VAM field.
     */
    enum class VamFieldContainer {
        None,
        VruHighFrequency,
        VruLowFrequency
    };

    /**
     * @brief Validation, unavailable-value, presence, and container metadata for one VAM field.
     */
    struct VamFieldSpec {
        MessageValueType type;
        double min;
        double max;
        bool has_unavailable;
        double unavailable;
        MessageFieldPresence presence;
        VamFieldContainer container = VamFieldContainer::None;
    };


    /**
     * Function called every time a new message arrive on the subscribed topic(s)
     * @param topic Topic in each the message was received
     * @param msg Message payload
     */
    void onMessage(const std::string &topic, const std::string &msg);

    
    // *** Create Functions + containers***

    // Create the BasicContainer CAM structure
    void create_basic_container();
    rapidjson::Document basic_container_;

    // Create the HighFrequencyContainer CAM structure
    void create_high_frequency_container();
    rapidjson::Document high_frequency_container_;

    //Create the RSUContainer CAM structure
    void create_rsu_container();

    // Create the LowFrequencyContainer CAM structure
    void updatePathHistory();                                   // Helper function to update the path history
    void create_low_frequency_container();
    rapidjson::Document low_frequency_container_;
    std::array<std::array<float,4>,40> path_values_history_;    // Circular array with 40 points storing the real values of latitude, longitude,altitude and time.
    // Create the SpecialVehicleContainer CAM structure
    void create_special_vehicle_container();
    void create_publicTransportContainer();
    void create_specialTransportContainer();
    void create_dangerousGoodsContainer();
    void create_roadWorksContainer();
    void create_rescueContainer();
    void create_emergencyContainer();
    void create_safetyCarContainer();
    rapidjson::Document special_vehicle_container_;


    // *** Update type *** 

    // Update the BasicContainer CAM structure based on the received JSON
    void update_basic_container(rapidjson::Document *receivedJson, unsigned int timestamp);
    // Update the HighFrequencyContainer CAM structure based on the received JSON
    void update_high_frequency_container(rapidjson::Document *receivedJson, unsigned int timestamp);
    // Update the RSUContainer CAM structure based on the received JSON
    void update_rsu_container(rapidjson::Document *receivedJson, unsigned int timestamp);
    // Update the LowFrequencyContainer CAM structure based on the received JSON
    void update_low_frequency_container(rapidjson::Document *receivedJson, unsigned int timestamp);
    // Update the SpecialVehicleContainer CAM structure based on the received JSON
    void update_special_vehicle_container(rapidjson::Document *receivedJson, unsigned int timestamp);
    void update_publicTransportContainer(rapidjson::Document *receivedJson, unsigned int timestamp);
    void update_specialTransportContainer(rapidjson::Document *receivedJson, unsigned int timestamp);
    void update_dangerousGoodsContainer(rapidjson::Document *receivedJson, unsigned int timestamp);
    void update_roadWorksContainer(rapidjson::Document *receivedJson, unsigned int timestamp);
    void update_rescueContainer(rapidjson::Document *receivedJson, unsigned int timestamp);
    void update_emergencyContainer(rapidjson::Document *receivedJson, unsigned int timestamp);
    void update_safetyCarContainer(rapidjson::Document *receivedJson, unsigned int timestamp);

    /**
     * @brief Removes a stale optional VAM field/group from its container.
     * @param field Tracked field/group key.
     * @param container Logical VAM container where the field lives.
     */
    void removeVamFieldGroup(const std::string &field, VamFieldContainer container);

    /**
     * @brief Sets a stale mandatory VAM field/group to its ETSI unavailable value.
     * @param field Tracked field/group key.
     * @param spec Field metadata from vam_field_specs_.
     */
    void setMandatoryVamFieldUnavailable(const std::string &field, const VamFieldSpec &spec);

    /**
     * @brief Validates a received VAM field against vam_field_specs_.
     * @param container JSON object containing the field.
     * @param field JSON member name to validate.
     * @param spec_key Key used to find validation metadata in vam_field_specs_.
     * @return true if the field exists, has the expected type, and is inside range or unavailable.
     */
    bool validateVamField(rapidjson::Value &container, const std::string &field, const std::string &spec_key);

    /**
     * @brief Checks whether a named member is not an unavailable VAM value.
     * @param container JSON object containing the field.
     * @param field JSON member name to inspect.
     * @param spec_key Key used to find unavailable metadata in vam_field_specs_.
     * @return true when the member exists and is usable.
     */
    bool isVamFieldValueAvailable(const rapidjson::Value &container, const std::string &field, const std::string &spec_key) const;

    /**
     * @brief Checks whether a JSON value is not an unavailable VAM value.
     * @param value JSON value to inspect.
     * @param spec_key Key used to find unavailable metadata in vam_field_specs_.
     * @return true when the value is usable.
     */
    bool isVamFieldValueAvailable(const rapidjson::Value &value, const std::string &spec_key) const;

    /**
     * @brief Updates freshness tracking for a VAM field or optional group.
     * @param field Tracked field/group key.
     * @param timestamp ETSI generation delta time.
     * @param value_available Whether the just-received value/group content is usable.
     */
    void markVamFieldUpdated(const std::string &field, unsigned int timestamp, bool value_available = true);

    /**
     * @brief Recomputes shared VAM container availability flags from current freshness tracking.
     */
    void updateVamContainerAvailabilityStatuses();
    
    std::unordered_map<std::string, double> powerOf{{"1e-1",0.1},{"1e-2", 0.01},{"1e-7",0.0000001}}; // Helper function to convert the received values to the correct unit format

    // std::shared_ptr<int> vamInfo_shared_;
    std::shared_ptr<rapidjson::Document> vamInfo_shared_;
    std::shared_ptr<std::mutex> vamInfo_mutex_;
    MqttWrapper mqtt_server_;    ///< MQTT object for communication.
    data_mqtt_server mqtt_data_; ///< Data for the configuration for the MQTT connection.
    VruCharacteristics vru_characteristics_; 
    
    //Shared data
    std::shared_ptr<SharedMessageData> vam_shared_data_;

    // File logger
    std::shared_ptr<spdlog::logger> receiver_file_logger_;
    bool performanceLogs_;                   ///< Flag to enable performance logging.
    std::atomic<bool> *shutdown_flag_;        ///< Shared shutdown flag used to stop the receiver loop.


    // Array used to change the values added to the base CAM message, removing optional unused values
    OptionalValues optional_values_;
    
    // Map with the value of changed values and the ts that was changed:
    std::unordered_map<std::string, unsigned int> changed_values_ts_;
    
    /**
     * @brief Field metadata used for VAM validation, freshness handling, and stale-value cleanup.
     */
    const std::unordered_map<std::string, VamFieldSpec> vam_field_specs_{
      {"headingValue", {MessageValueType::Number, 0, 360, true, 3601, MessageFieldPresence::Mandatory, VamFieldContainer::VruHighFrequency}},
      {"headingConfidence", {MessageValueType::Number, 0.1, 12.5, true, 127, MessageFieldPresence::Mandatory, VamFieldContainer::VruHighFrequency}},
      {"speedValue", {MessageValueType::Number, 0, 163.82, true, 16383, MessageFieldPresence::Mandatory, VamFieldContainer::VruHighFrequency}},
      {"speedConfidence", {MessageValueType::Number, 0.01, 12.5, true, 127, MessageFieldPresence::Mandatory, VamFieldContainer::VruHighFrequency}},
      {"longitudinalAcceleration", {MessageValueType::Number, 0, 0, false, 0, MessageFieldPresence::Mandatory, VamFieldContainer::VruHighFrequency}},
      {"longitudinalAcceleration.value", {MessageValueType::Number, -16.0, 16.0, true, 161, MessageFieldPresence::Mandatory}},
      {"longitudinalAcceleration.confidence", {MessageValueType::Number, 0.1, 10.1, true, 102, MessageFieldPresence::Mandatory}},
      {"curvature", {MessageValueType::Number, 0, 0, false, 0, MessageFieldPresence::Optional, VamFieldContainer::VruHighFrequency}},
      {"curvature.value", {MessageValueType::Integer, -1023, 1022, true, 1023, MessageFieldPresence::Optional}},
      {"curvature.confidence", {MessageValueType::Integer, 0, 6, true, 0, MessageFieldPresence::Optional}},
      {"curvatureCalculationMode", {MessageValueType::Integer, 0, 1, false, 0, MessageFieldPresence::Optional, VamFieldContainer::VruHighFrequency}},
      {"yawRate", {MessageValueType::Number, 0, 0, false, 0, MessageFieldPresence::Optional, VamFieldContainer::VruHighFrequency}},
      {"yawRate.value", {MessageValueType::Number, -327.66, 327.66, true, 32767, MessageFieldPresence::Optional}},
      {"yawRate.confidence", {MessageValueType::Integer, 0, 7, true, 8, MessageFieldPresence::Optional}},
      {"lateralAcceleration", {MessageValueType::Number, 0, 0, false, 0, MessageFieldPresence::Optional, VamFieldContainer::VruHighFrequency}},
      {"lateralAcceleration.value", {MessageValueType::Number, -16.0, 16.0, true, 161, MessageFieldPresence::Optional}},
      {"lateralAcceleration.confidence", {MessageValueType::Number, 0.1, 10.1, true, 102, MessageFieldPresence::Optional}},
      {"verticalAcceleration", {MessageValueType::Number, 0, 0, false, 0, MessageFieldPresence::Optional, VamFieldContainer::VruHighFrequency}},
      {"verticalAcceleration.value", {MessageValueType::Number, -16.0, 16.0, true, 161, MessageFieldPresence::Optional}},
      {"verticalAcceleration.confidence", {MessageValueType::Number, 0.1, 10.1, true, 102, MessageFieldPresence::Optional}},
      {"vruLanePosition", {MessageValueType::Integer, -1, 14, false, 0, MessageFieldPresence::Optional, VamFieldContainer::VruHighFrequency}},
      {"environment", {MessageValueType::Integer, 0, 14, false, 0, MessageFieldPresence::Optional, VamFieldContainer::VruHighFrequency}},
      {"movementControl", {MessageValueType::Integer, 0, 7, false, 0, MessageFieldPresence::Optional, VamFieldContainer::VruHighFrequency}},
      {"orientation", {MessageValueType::Number, 0, 0, false, 0, MessageFieldPresence::Optional, VamFieldContainer::VruHighFrequency}},
      {"orientation.value", {MessageValueType::Number, 0, 360.0, true, 3601, MessageFieldPresence::Optional}},
      {"orientation.confidence", {MessageValueType::Integer, 1, 126, true, 127, MessageFieldPresence::Optional}},
      {"rollAngle", {MessageValueType::Number, 0, 0, false, 0, MessageFieldPresence::Optional, VamFieldContainer::VruHighFrequency}},
      {"rollAngle.value", {MessageValueType::Number, 0, 360.0, true, 3601, MessageFieldPresence::Optional}},
      {"rollAngle.confidence", {MessageValueType::Number, 0.1, 12.7, true, 127, MessageFieldPresence::Optional}},
      {"deviceUsage", {MessageValueType::Integer, 0, 15, false, 0, MessageFieldPresence::Optional, VamFieldContainer::VruHighFrequency}},
      {"profileAndSubprofile.vruProfile", {MessageValueType::Integer, 0, 3, false, 0, MessageFieldPresence::Mandatory, VamFieldContainer::VruLowFrequency}},
      {"profileAndSubprofile.subprofile", {MessageValueType::Integer, 0, 4, false, 0, MessageFieldPresence::Mandatory, VamFieldContainer::VruLowFrequency}},
      {"sizeClass", {MessageValueType::Integer, 0, 7, false, 0, MessageFieldPresence::Optional, VamFieldContainer::VruLowFrequency}},
      {"exteriorLights", {MessageValueType::Integer, 0, 0, false, 0, MessageFieldPresence::Optional, VamFieldContainer::VruLowFrequency}},
      {"lowBeamHeadlightsOn", {MessageValueType::Boolean, 0, 0, false, 0, MessageFieldPresence::Optional}},
      {"highBeamHeadlightsOn", {MessageValueType::Boolean, 0, 0, false, 0, MessageFieldPresence::Optional}},
      {"leftTurnSignalOn", {MessageValueType::Boolean, 0, 0, false, 0, MessageFieldPresence::Optional}},
      {"rightTurnSignalOn", {MessageValueType::Boolean, 0, 0, false, 0, MessageFieldPresence::Optional}},
      {"daytimeRunningLightsOn", {MessageValueType::Boolean, 0, 0, false, 0, MessageFieldPresence::Optional}},
      {"reverseLightOn", {MessageValueType::Boolean, 0, 0, false, 0, MessageFieldPresence::Optional}},
      {"fogLightOn", {MessageValueType::Boolean, 0, 0, false, 0, MessageFieldPresence::Optional}},
      {"parkingLightsOn", {MessageValueType::Boolean, 0, 0, false, 0, MessageFieldPresence::Optional}},
    };
};

#endif // VAMDATARECEIVER_H

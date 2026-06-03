#ifndef DATASTRUCTURES_H
#define DATASTRUCTURES_H
#include <cmath>
#include <rapidjson/document.h>
#include <chrono>
#include <unordered_map>

#define LATITUDE_UNAVAILABLE 900000001                  ///< Value defined by the ETSI to identify unavailability of the Latitude Value
#define LONGITUDE_UNAVAILABLE 1800000001                ///< Value defined by the ETSI to identify unavailability of the Longitude Value
#define SPEED_UNAVAILABLE 16383                         ///< Value defined by the ETSI to identify unavailability of the Speed Value
#define HEADING_UNAVAILABLE 3601                        ///< Value defined by the ETSI to identify unavailability of the Heading Value
#define YAW_RATE_UNAVAILABLE 32767                      ///< Value defined by the ETSI to identify unavailability of the Yaw Rate Value
#define ALTITUDE_UNAVAILABLE 800001                     ///< Value defined by the ETSI to identify unavailability of the Altitude Value
#define CURVATURE_UNAVAILABLE 1023                      ///< Value defined by the ETSI to identify unavailability of the Curvature Value
#define LONG_ACCELERATION_UNAVAILABLE 161               ///< Value defined by the ETSI to identify unavailability of the Longitudinal Acceleration Value
#define VEHICLE_LENGTH_UNAVAILABLE 1023                 ///< Value defined by the ETSI to identify unavailability of the vehicle length Value
#define VEHICLE_WIDTH_UNAVAILABLE 62                    ///< Value defined by the ETSI to identify unavailability of the vehicle width Value
#define STEERING_WHEEL_ANGLE_VALUE_UNAVAILABLE 512      ///< Value defined by the ETSI to identify unavailability of the Steering Wheel Angle Value
#define STEERING_WHEEL_ANGLE_CONFIDENCE_UNAVAILABLE 127 ///< Value defined by the ETSI to identify unavailability of the Steering Wheel Angle Confidence
#define LAT_ACCELERATION_VALUE_UNAVAILABLE 161          ///< Value defined by the ETSI to identify unavailability of the Lateral Acceleration Value
#define LAT_ACCELERATION_CONFIDENCE_UNAVAILABLE 102     ///< Value defined by the ETSI to identify unavailability of the Lateral Acceleration Confidence
#define VERT_ACCELERATION_VALUE_UNAVAILABLE 161         ///< Value defined by the ETSI to identify unavailability of the Vertical Acceleration Value
#define VERT_ACCELERATION_CONFIDENCE_UNAVAILABLE 102    ///< Value defined by the ETSI to identify unavailability of the Vertical Acceleration Confidence

/**
 * @brief Logical message containers whose current data availability is tracked.
 */
enum class MessageContainer {
    Basic,
    HighFrequency,
    LowFrequency,
    Special
};

/**
 * @brief Shared message container exchanged between receiver and sender threads.
 *
 * The container stores parsed JSON documents for each message type and tracks
 * whether each container currently holds valid data.
 */
struct SharedMessageData
{
    std::unordered_map<std::string, rapidjson::Document> containers; ///< Parsed JSON containers keyed by message type.
    std::unordered_map<MessageContainer, bool> containers_available_status; ///< Availability status for each logical message container.
};

/**
 * @brief Runtime clustering state for VRU processing.
 */
enum class ClusterState {
    VRU_IDLE,                   ///< Not a VRU or clustering is inactive.
    VRU_ACTIVE_STANDALONE,      ///< VRU is active but not part of a cluster.
    VRU_ACTIVE_CLUSTER_LEADER,  ///< VRU is the cluster leader and emits cluster info.
    VRU_PASSIVE                 ///< VRU is part of a cluster and does not emit VAMs.
};

/**
 * @brief Pending VRU clustering action to be executed by the processor.
 */
enum class PendingAction { NONE, CREATE, JOIN, LEAVE, END_BREAKUP }; ///< Next action to emit.


/**
 * @brief Optional fields available in VRU-related containers.
 */
struct OptionalValuesVru
{
    bool curvature; ///< Include curvature in the high-frequency container.
    bool curvatureCalculationMode; ///< Include curvature calculation mode in the high-frequency container.
    bool yawRate; ///< Include yaw rate in the high-frequency container.
    bool longitudinalAcceleration; ///< Include longitudinal acceleration in the high-frequency container.
    bool verticalAcceleration; ///< Include vertical acceleration in the high-frequency container.
    bool lateralAcceleration; ///< Include lateral acceleration in the high-frequency container.
    bool vruLanePosition; ///< Include VRU lane position in the high-frequency container.
    bool environment; ///< Include environment information in the high-frequency container.
    bool movementControl; ///< Include movement control information in the high-frequency container.
    bool orientation; ///< Include orientation information in the high-frequency container.
    bool rollAngle; ///< Include roll angle in the high-frequency container.
    bool deviceUsage; ///< Include device usage in the high-frequency container.
    bool sizeClass; ///< Include size class in the low-frequency container.
    bool exteriorLights; ///< Include exterior lights in the low-frequency container.

};

/**
 * @brief Optional fields available in vehicle-related containers.
 */
struct OptionalValues
{
    bool accelerationControl; ///< Include acceleration control in the high-frequency container.
    bool lanePosition; ///< Include lane position in the high-frequency container.
    bool steeringWheelAngle; ///< Include steering wheel angle in the high-frequency container.
    bool lateralAcceleration; ///< Include lateral acceleration in the high-frequency container.
    bool verticalAcceleration; ///< Include vertical acceleration in the high-frequency container.
    bool performanceClass; ///< Include performance class in the high-frequency container.
    bool cenDsrcTollingZone; ///< Include CEN DSRC tolling zone information.
    bool cenDsrcTollingZoneId; ///< Include CEN DSRC tolling zone identifier.
    bool protectedCommunicationZonesRSU; ///< Include protected communication zones for RSU messages.
    bool ptActivation; ///< Include public transport activation data.
    bool roadworksSubCauseCode; ///< Include roadworks sub-cause information.
    bool closedLanes; ///< Include closed lanes information.
    bool emergencyPriority; ///< Include emergency priority information.
    bool incidentIndication; ///< Include incident indication for safety car messages.
    bool trafficRule; ///< Include traffic rule information for safety car messages.
    bool speedLimit; ///< Include speed limit information for safety car messages.
};

/**
 * @brief Station metadata used by the service.
 */
struct StationInfo
{
    int stationID; ///< Unique station identifier.
    unsigned int stationType; ///< ETSI station type, such as vehicle, VRU, or RSU.
};

/**
 * @brief Vehicle-specific characteristics loaded from configuration.
 */
struct VehicleCharacteristics
{
    double length; ///< Vehicle length in meters.
    double width; ///< Vehicle width in meters.
    int role; ///< ETSI vehicle role.
    OptionalValues optional; ///< Optional CAM-related values enabled for this vehicle.
};

/**
 * @brief VRU-specific characteristics loaded from configuration.
 */
struct VruCharacteristics
{
    unsigned int profile; ///< ETSI VRU profile.
    unsigned int subprofile;
    OptionalValuesVru optional; ///< Optional VAM-related values enabled for this VRU.
};

/**
 * @brief Message-level runtime configuration.
 */
struct MessageConfig
{
    std::string messageType; ///< Message type such as CAM, VAM, or DENM.
    bool ignoreRules; ///< Whether to ignore publish rules.
    int vruCluster; ///< Whether VRU clustering is active.
    int forceClusterOp; ///< Forces a specific cluster operation.
};


/**
 * @brief State tracked for the last message sent.
 */
typedef struct
{
    unsigned long int time = 0; ///< Timestamp of the last send operation.
    double latitude = 0; ///< Last transmitted latitude.
    double longitude = 0; ///< Last transmitted longitude.
    double speed = -100; ///< Last transmitted speed.
    double heading = -500; ///< Last transmitted heading.
    unsigned long int low_frequency_sent = 0; ///< Timestamp of the last low-frequency container transmission.
    unsigned long int special_frequency_sent = 0; ///< Timestamp of the last special-frequency container transmission.
    bool sent_last_unavailable_ = false; ///< Tracks whether the last transmission used unavailable values.
    unsigned int cluster_operationjoin_timer = 5; ///< Timer used by cluster join operations, in seconds.
    unsigned int cluster_operationleave_timer = 1; ///< Timer used by cluster leave operations, in seconds.
    unsigned int cluster_operationbreak_timer = 5; ///< Timer used by cluster breakup operations, in seconds.

}last_message_sent;


/**
 * @brief Flags that indicate which containers fields are enabled.
 */
struct optionalContainers{
    bool low_frequency; ///< Whether the low-frequency container is enabled.
    int path_size; ///< Size of the path container.
    bool special_vehicle; ///< Whether the special vehicle container is enabled.
    bool cluster_info; ///< Whether the cluster information container is enabled.
    bool cluster_operation; ///< Whether the cluster operation container is enabled.
    bool cluster_prediction; ///< Whether the cluster prediction container is enabled.

    /** @brief Resets all fields to their default disabled state. */
    void resetFields()
    {
        low_frequency = false;
        path_size = 0;
        special_vehicle = false;
        cluster_info = false;
        cluster_operation = false;
        cluster_prediction = false;
    }
};


/**
 * @brief Dynamic station state used when composing outgoing messages.
 */
struct stationDynamicsInfo{
    bool available; ///< Availability flag for the current values.
    float latitude; ///< Current latitude value.
    float longitude; ///< Current longitude value.
    float speed; ///< Current speed value.
    float heading; ///< Current heading value.

    /** @brief Resets all fields to their default disabled state. */
    void resetFields()
    {
        available = false;
        latitude = 0.0F;
        longitude = 0.0F;
        speed = 0.0F;
        heading = 0.0F;
    }
};

/**
 * @brief Supported primitive value types for message field validation.
 */
enum class MessageValueType {
    Boolean,
    Integer,
    Number
};

/**
 * @brief Whether a message field must always exist or can be removed when stale.
 */
enum class MessageFieldPresence {
    Mandatory,
    Optional
};



#endif // DATASTRUCTURES_H

#ifndef VRUCLUSTERPROCESSOR_H
#define VRUCLUSTERPROCESSOR_H

#include <thread>
#include <pthread.h>
#include <chrono>
#include <atomic>
#include <mutex>
#include <unordered_map>
#include <math.h>

#include <array>
#include <rapidjson/document.h>
#include "rapidjson/stringbuffer.h"
#include "rapidjson/writer.h"
#include "spdlog/spdlog.h"
#include "mqttwrapper.h"
#include "dataStructures.h"
#include "dataReceiverCommon.h"

#define MAX_LEADER_SILENCE_S 2 //time to consider the leader can be silent 
#define MAX_ALONE_TIME_S 50 //time to consider breaking up the cluster if alone 

struct VRUData
{
    int stationID;
    double latitude;
    double longitude;
    double altitude;
    float speed;
    float heading;
    int clusterID; //0 if not in a cluster
    int clusterLeader; //stationID of the leader
    int cardinality; //number of members in the cluster
    bool hasCluster=false; //true if in a cluster
    bool hasJOIN=false; //true if sending join container
    bool hasLEAVE=false; //true if sending leave container
    bool hasBREAKUP=false; //true if sending breakup container
    bool hasJoinProcessed = false;
    int timer=0; //timer for join/leave/breakup
    std::chrono::steady_clock::time_point timestamp; // To manage data freshness
};

struct ClusterParams { 
    int    minClusterSize = 3;          //3 Table 14 idea
    int    maxClusterSize = 20;
    double maxSpeedDiff   = 5.0;        // m/s
    double maxHeadingDiffDeg = 30.0;    // degrees
    double leaderSilenceTimeout_s = 20.0;
    double join_distance = 5.0; //meters
    int joinTimeoutS = 1;
    int    cooldownAfterBreakup_s   = 30;
};
struct ClusterInfo {
    int    cluster_id     = 0;
    int    cluster_leader = 0;
    uint32_t cardinality  = 1;
    std::vector<std::pair<int, double>> members_distance;
    std::string box_type   = "circular";
    int    semiLength      = 3;
    int    semiBreadth     = 3;
    float  radius          = 10.0f;
    std::chrono::steady_clock::time_point alone_timer;
    std::chrono::steady_clock::time_point cooldown_timer;
};

struct MyInfo {
    double speed     = 0.0;
    double heading   = 0.0;
    float  latitude  = 0.0f;
    float  longitude = 0.0f;
    int    cluster_id     = 0;
    int    cluster_leader = 0;
    int    cardinality    = 1;
    bool   joined         = false;
    int    join_timer     = 3;
    int    breakup_timer  = 3;
    std::chrono::steady_clock::time_point join_attempt_timer;
    std::chrono::steady_clock::time_point last_leader_msg;
};

/**
 * @brief Reason a VRU is leaving a cluster.
 * ClusterLeaveReason ::= ENUMERATED 
 */
enum class ClusterLeaveReason : uint8_t {
    NotProvided             = 0,
    ClusterLeaderLost       = 1,
    ClusterDisbandedByLeader = 2,
    OutOfClusterBoundingBox = 3,
    OutOfClusterSpeedRange  = 4,
    JoiningAnotherCluster   = 5,
    CancelledJoin           = 6,
    FailedJoin              = 7,
    SafetyCondition         = 8,
    Max                     = 15
};

/**
 * @brief Reason a cluster leader is breaking up the cluster.
 * ClusterBreakupReason ::= ENUMERATED
 */
enum class ClusterBreakupReason : uint8_t {
    NotProvided                        = 0,
    ClusteringPurposeCompleted         = 1,
    LeaderMovedOutOfClusterBoundingBox = 2,
    JoiningAnotherCluster              = 3,
    EnteringLowRiskAreaBasedOnMaps     = 4,
    ReceptionOfCpmContainingCluster    = 5,
    Max                                = 15
};


/**
 * @brief Top-level VRU profile (VruProfile in CDD V2.1.1).
 * Maps to the CHOICE selector of VruProfileAndSubprofile.
 */
enum class VruProfile : uint8_t {
    Pedestrian   = 0,
    Cyclist      = 1,
    Motorcyclist = 2,
    Animal       = 3
};

class VruClusterProcessor{
public:
    VruClusterProcessor(std::shared_ptr<SharedMessageData> vam_shared_data,
                    std::shared_ptr<std::mutex> data_mutex,
                    data_mqtt_server mqtt_data,
                    StationInfo station_info,
                    MessageConfig message_config,
                    std::shared_ptr<ClusterState> cluster_state,
                    std::shared_ptr<PendingAction> pending_action,
                    VruCharacteristics vru_characteristics,
                    bool performanceLogs,
                std::atomic<bool> *shutdown_flag);

    void processRcvVam(const rapidjson::Document& doc);
    void decidenextaction();
    void run(); //start it all
    
    
private:
    std::shared_ptr<ClusterState> cluster_state_;
    std::shared_ptr<PendingAction> pending_action_;
    std::shared_ptr<std::mutex> vamInfo_mutex_;
    VruCharacteristics vru_characteristics_; 
    MqttWrapper mqtt_server_;    
    data_mqtt_server mqtt_data_; 
    StationInfo station_info_;
    MessageConfig message_config_;
    std::shared_ptr<SharedMessageData> vam_shared_data_;
    std::atomic<bool> *shutdown_flag_; 
    std::shared_ptr<spdlog::logger> sender_file_logger_;
    bool performanceLogs_;

    // Average radius of Earth in meters
    const double EARTH_RADIUS_M = 6371000.0;

    void onMessage(const std::string &topic, const std::string &msg); 
    void create_cluster_operation_container(PendingAction pendingAction,ClusterLeaveReason reason,ClusterBreakupReason breakupReason); 
    void create_cluster_information_container(); 
    void update_cluster_information_container();
    void destroy_cluster_operation_container(); 
    void destroy_cluster_information_container(); 
    bool isSimilar(const VRUData& vru);
    double haversine(double lat1, double lon1, double lat2, double lon2);
    double toRadians(double degree);
    double variance(const std::vector<double>& vals);
    void update_bounding_box();
    

    ClusterInfo currentClusterInfo;
    std::unordered_map<int, VRUData> recentVRUs; //<stationID,data>
    ClusterParams clusterParams;
    MyInfo myInfo;
    rapidjson::Document vamParams;
    rapidjson::Document clusterinfo;
    rapidjson::Document clusteroperation;
};

#endif // VRUCLUSTERPROCESSOR_H
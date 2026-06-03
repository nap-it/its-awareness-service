#include "fileReader.h"

std::string toLowerCase(std::string input) {
    std::string result = input;
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    return result;
}

std::string toUpperCase(std::string input) {
    std::string result = input;
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char c) { return std::toupper(c); });
    return result;
}


bool readConfigFile(const std::string& path, 
    data_mqtt_server& data_server, 
    data_mqtt_server& receiver_server,
    data_mqtt_server& mqtt_data_cluster,
    StationInfo& station_info,
    VehicleCharacteristics& vehicle_characteristics,
    VruCharacteristics& vru_characteristics,
    MessageConfig& message_config,
    spdlog::level::level_enum& spdlog_level,
    bool& performanceLogsSender)
    {
   
     // .ini file reader
    INIReader reader (path);
    if (reader.ParseError() < 0) {
        spdlog::error("Could not load 'config.ini'. Existting with error.");
        return false;
    }

    // --- Message Configuration --- //
    std::string messageType = reader.Get("message-configuration", "messageType", "CAM");
    message_config.messageType = toUpperCase(messageType);
    message_config.ignoreRules = reader.GetBoolean("message-configuration", "ignore_rules", false);
    message_config.vruCluster = reader.GetInteger("message-configuration", "vamClustering", 0);
    message_config.forceClusterOp = reader.GetInteger("message-configuration", "force_cluster_operation", 0);
    
    spdlog::info("[main::readConfigFile] Message Configuration: messageType = {}\tignore_rules = {}\tvamClustering = {}", message_config.messageType, message_config.ignoreRules, message_config.vruCluster);
  
    // --- Station Info --- //   
    station_info.stationID = reader.GetInteger("station-info", "stationID", 1);
    station_info.stationType = reader.GetInteger("station-info", "stationType", 5);

    spdlog::info("[main::readConfigFile] Station Info: stationID = {}\tstationType = {}", station_info.stationID, station_info.stationType);

    // --- Vehicle Characteristics --- //       
    vehicle_characteristics.length = reader.GetFloat("vehicle-characteristics", "vehicleLength", 5);
    vehicle_characteristics.width = reader.GetFloat("vehicle-characteristics", "vehicleWidth", 2);
    vehicle_characteristics.role = reader.GetInteger("vehicle-characteristics", "vehicleRole", -1);

    spdlog::info("[main::readConfigFile] Vehicle Characteristics: vehicleLength = {}\tvehicleWidth = {}\tvehicleRole = {}", vehicle_characteristics.length, vehicle_characteristics.width, vehicle_characteristics.role);
    // --- VRU Characteristics --- //
    vru_characteristics.profile = reader.GetInteger("vru-characteristics", "vruProfile", 0);
    vru_characteristics.subprofile = reader.GetInteger("vru-characteristics", "vruSubProfile", 0);
    spdlog::info("[main::readConfigFile] VRU Characteristics: vruProfile = {}", vru_characteristics.profile);

    //Optional Values vru
    vru_characteristics.optional.curvature = reader.GetBoolean("optional-parameters-vru", "curvature", false);
    vru_characteristics.optional.curvatureCalculationMode = reader.GetBoolean("optional-parameters-vru", "curvatureCalculationMode", false);
    vru_characteristics.optional.yawRate = reader.GetBoolean("optional-parameters-vru", "yawRate", false);
    vru_characteristics.optional.longitudinalAcceleration = reader.GetBoolean("optional-parameters-vru", "longitudinalAcceleration", false);
    vru_characteristics.optional.verticalAcceleration = reader.GetBoolean("optional-parameters-vru", "verticalAcceleration", false);
    vru_characteristics.optional.lateralAcceleration = reader.GetBoolean("optional-parameters-vru", "lateralAcceleration", false);
    vru_characteristics.optional.vruLanePosition = reader.GetBoolean("optional-parameters-vru", "vruLanePosition", false);
    vru_characteristics.optional.environment = reader.GetBoolean("optional-parameters-vru", "environment", false);
    vru_characteristics.optional.movementControl = reader.GetBoolean("optional-parameters-vru", "movementControl", false);
    vru_characteristics.optional.orientation = reader.GetBoolean("optional-parameters-vru", "orientation", false);
    vru_characteristics.optional.rollAngle = reader.GetBoolean("optional-parameters-vru", "rollAngle", false);
    vru_characteristics.optional.deviceUsage = reader.GetBoolean("optional-parameters-vru", "deviceUsage", false);
    vru_characteristics.optional.sizeClass = reader.GetBoolean("optional-parameters-vru", "sizeClass", false);
    vru_characteristics.optional.exteriorLights = reader.GetBoolean("optional-parameters-vru", "exteriorLights", false);

    // --- MessageSender --- //
    performanceLogsSender = reader.GetBoolean("messageSender", "performance_logs", false);

    // --- MQTT messageSender --- //
    
    std::string host = reader.Get("mqtt-messageSender", "host", "localhost");  // MQTT messageSender host name   
    long port = reader.GetInteger("mqtt-messageSender", "port", 1883); // MQTT messageSender port   
    data_server.address = "tcp://" + host + ":" + std::to_string(port); // Complete messageSender address (host name + port)
    spdlog::info("[main::readConfigFile] messageSender MQTT address {}", data_server.address);

    // MQTT messageSender topics to subscribe
    std::string topicsStr = reader.Get("mqtt-messageSender", "topic_subscribe", ""); // A single string is read
    // Split the string by comma to get individual topics
    std::string topic;
    std::istringstream iss(topicsStr);
    while (std::getline(iss, topic, ',')) {
        data_server.subscription_topic.push_back(topic);
        spdlog::info("[main::readConfigFile] messageSender Subscription topic {}", topic);
    }

    // MQTT Sender topic to publish
    data_server.publish_topic = reader.Get("mqtt-messageSender", "topic_publish", "hello");
    spdlog::info("[main::readConfigFile] messageSender Publish topic {}", data_server.publish_topic);

    data_server.client_id = reader.Get("mqtt-messageSender", "client_id", "clientCABasicServiceSender");


    // --- MQTT Receiver --- //

    std::string host_receiver = reader.Get("mqtt-dataReceiver", "host", "localhost");   // MQTT Receiver host name   
    long port_receiver = reader.GetInteger("mqtt-dataReceiver", "port", 1883);  // MQTT Receiver port   
    receiver_server.address = "tcp://" + host_receiver + ":" + std::to_string(port_receiver); // Complete Receiver address (host name + port)
    spdlog::info("[main::readConfigFile] dataReceiver MQTT address {}", receiver_server.address);
    
    std::string topicsStr_receiver = reader.Get("mqtt-dataReceiver", "topic_subscribe", ""); // MQTT Receiver topics to subscribe
    // Split the string by comma to get individual topics
    std::string topic_receiver;
    std::istringstream iss_receiver(topicsStr_receiver);
    while (std::getline(iss_receiver, topic_receiver, ',')) {
        receiver_server.subscription_topic.push_back(topic_receiver);
        spdlog::info("[main::readConfigFile] dataReceiver Subscription topic {}", topic_receiver);
    }
    
    receiver_server.publish_topic = reader.Get("mqtt-dataReceiver", "topic_publish", "hello"); // MQTT Receiver topic to publish
    spdlog::info("[main::readConfigFile] dataReceiver Publish topic {}", receiver_server.publish_topic);
    
    receiver_server.client_id = reader.Get("mqtt-dataReceiver", "client_id", "clientCABasicServiceReceiver");


    // --- MQTT VRUCluster --- //
    std::string host_cluster = reader.Get("mqtt-VRUcluster", "host", "localhost");
    long port_cluster = reader.GetInteger("mqtt-VRUcluster", "port", 1883);
    mqtt_data_cluster.address = "tcp://" + host_cluster + ":" + std::to_string(port_cluster);   // Complete Cluster address (host name + port)
    spdlog::info("[main::readConfigFile] VRU Cluster MQTT address {}", mqtt_data_cluster.address);

    std::string topicsStr_cluster = reader.Get("mqtt-VRUcluster", "topic_subscribe", ""); // MQTT Cluster topic to subscribe
    // Split the string by comma to get individual topics
    std::string topic_cluster;
    std::istringstream iss_cluster(topicsStr_cluster);
    while (std::getline(iss_cluster, topic_cluster, ',')) {
        mqtt_data_cluster.subscription_topic.push_back(topic_cluster);
        spdlog::info("[main::readConfigFile] Cluster Subscription topic {}", topic_cluster);
    }
    
    mqtt_data_cluster.publish_topic = reader.Get("mqtt-VRUcluster", "topic_publish", "hello"); // MQTT Cluster topic to publish
    spdlog::info("[main::readConfigFile] Cluster Publish topic {}", mqtt_data_cluster.publish_topic);

    mqtt_data_cluster.client_id = reader.Get("mqtt-VRUcluster", "client_id", "clientCABasicServiceCluster");

    // --- SPDLOG Configuration --- //

    std::string spdlog_level_str = reader.Get("spdlog", "level", "info");
    std::string spdlog_level_str_lower = toLowerCase(spdlog_level_str);

    spdlog_level = spdlog::level::from_str(spdlog_level_str_lower);

    if (spdlog_level == spdlog::level::info && spdlog_level_str_lower != "info") {
        spdlog::warn("Unknown log level '{}', defaulting to 'info'", spdlog_level_str_lower);
    }

    return true;
}

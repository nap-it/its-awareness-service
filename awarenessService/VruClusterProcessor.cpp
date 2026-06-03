#include "VruClusterProcessor.h"

#include <sstream>
#include <numeric>


VruClusterProcessor::VruClusterProcessor(std::shared_ptr<SharedMessageData> vam_shared_data,
                                 std::shared_ptr<std::mutex> data_mutex,
                                 data_mqtt_server mqtt_data,
                                 StationInfo station_info,
                                 MessageConfig message_config,
                                 std::shared_ptr<ClusterState> cluster_state,
                                 std::shared_ptr<PendingAction> pending_action,
                                 VruCharacteristics vru_characteristics,
                                 bool performanceLogs,
                                std::atomic<bool> *shutdown_flag)
    : vam_shared_data_(vam_shared_data),
      vamInfo_mutex_(data_mutex),
      station_info_(station_info),
      message_config_(message_config),
      cluster_state_(cluster_state),
      performanceLogs_(performanceLogs),
      pending_action_(pending_action),
      vru_characteristics_(vru_characteristics),
      shutdown_flag_(shutdown_flag),
      mqtt_server_(mqtt_data, [this](const std::string &topic, const std::string &msg)
                   { this->onMessage(topic, msg); })
{
 
    if (!std::filesystem::exists("/logs")) {
        std::filesystem::create_directory("/logs");
    } else if (std::filesystem::exists("/logs/VamClusterRcv.csv")) {
        std::filesystem::remove("/logs/VamClusterRcv.csv");
    }
    if(performanceLogs_) {
        sender_file_logger_ = spdlog::basic_logger_mt("sender_logger_vams_cluster", "/logs/VamClusterRcv.csv");
        sender_file_logger_->set_pattern("%v");
    }

    
    mqtt_data_ = mqtt_data;

    rapidjson::Document vamParams;
    rapidjson::Document clusterinfo;
    rapidjson::Document clusteroperation;
    *cluster_state_ = ClusterState::VRU_ACTIVE_STANDALONE;
    myInfo.joined = false;

}


void VruClusterProcessor::run() {
    spdlog::info("VruClusterProcessor run() started");

    while (!mqtt_server_.is_connected())
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    spdlog::info("[VruClusterProcessor] Connected to MQTT broker at {}", mqtt_data_.address);

    std::thread updateThread(&VruClusterProcessor::decidenextaction, this);
    updateThread.detach();
}

void VruClusterProcessor::onMessage(const std::string &topic, const std::string &msg) {

    spdlog::info("[VruClusterProcessor] Message received on topic {}: {}", topic, msg);
    rapidjson::Document receivedJson;

    receivedJson.Parse(msg.c_str());
    if (receivedJson.HasParseError()) {
        spdlog::error("Error parsing JSON message: {}", msg);
        return;
    }
    if (topic == "vanetza/out/vam") {
        processRcvVam(receivedJson);
    }

    if (topic == "messenger/adapters"){
        if (receivedJson.HasMember("latitude")) {
            auto& v = receivedJson["latitude"];
            myInfo.latitude=v.GetDouble();          
        }

        
        if (receivedJson.HasMember("longitude")) {
            auto& v = receivedJson["longitude"];
            myInfo.longitude=v.GetDouble();
        }

        
        if (receivedJson.HasMember("speedValue")) {
            auto& v = receivedJson["speedValue"];
            myInfo.speed=v.GetDouble();
        }

        if (receivedJson.HasMember("headingValue")) {
            auto& v = receivedJson["headingValue"];
            myInfo.heading=v.GetDouble();
        }
        spdlog::info("[CLUSTERONMESSAGE] updating myInfo");
    }
    
}



void VruClusterProcessor::processRcvVam(const rapidjson::Document& receivedJson) {
    VRUData vruData;

    for (auto it = recentVRUs.begin(); it != recentVRUs.end(); ) {
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - it->second.timestamp).count();
        if (duration > 400) {
            spdlog::info("Removing stale VRU data for stationID {}: data age {} ms", it->first, duration);
            it = recentVRUs.erase(it);
        } else {
            ++it;
        }
    }

    try
    {
        if (receivedJson.HasMember("fields") && receivedJson["fields"].HasMember("vam") && receivedJson["fields"]["vam"].HasMember("vamParameters"))
        {
            vamParams.CopyFrom(receivedJson["fields"]["vam"]["vamParameters"], vamParams.GetAllocator());
            

            if (vamParams.IsObject())
            {
                spdlog::info("Extracted vamParameters object");
            }
            else
            {
                spdlog::warn("vamParameters is not an object");
            }
        }
        else
        {
            spdlog::warn("vamParameters not found in message");
            return;
        }
    }
    catch(const std::exception& e)
    {
        std::cerr << e.what() << '\n';
    }

    vruData.stationID = receivedJson["stationID"].GetInt();
    vruData.latitude = vamParams["basicContainer"]["referencePosition"]["latitude"].GetFloat();
    vruData.longitude = vamParams["basicContainer"]["referencePosition"]["longitude"].GetFloat();
    vruData.speed = vamParams["vruHighFrequencyContainer"]["speed"]["speedValue"].GetFloat();
    vruData.heading = vamParams["vruHighFrequencyContainer"]["heading"]["headingValue"].GetFloat();

    try
    {
        if(vamParams.HasMember("vruClusterInformationContainer"))
        {
            spdlog::info("Found vruClusterInformationContainer");

            clusterinfo.CopyFrom(vamParams["vruClusterInformationContainer"], clusterinfo.GetAllocator());

            vruData.clusterID = clusterinfo["clusterId"].GetInt();
            vruData.clusterLeader = vruData.stationID; 
            vruData.cardinality = clusterinfo["clusterCardinalitySize"].GetInt();
            vruData.hasCluster = true;
            spdlog::info("Extracted clusterID {} from vruClusterInformationContainer", vruData.clusterID);
        }
        else if(vamParams.HasMember("vruClusterOperationContainer"))
        {
            spdlog::info("Found vruClusterOperationContainer");

            clusteroperation.CopyFrom(vamParams["vruClusterOperationContainer"], clusteroperation.GetAllocator());

            if(clusteroperation.HasMember("clusterJoinInfo"))
            {
                vruData.hasJOIN = true;
                vruData.timer=clusteroperation["clusterJoinInfo"]["joinTime"].GetInt();
                vruData.clusterID = clusteroperation["clusterJoinInfo"]["clusterId"].GetInt();
                spdlog::info("VRU {} wants to JOIN cluster ID {}:{}.The leader of that cluster is vru {}", vruData.stationID, vruData.clusterID, vruData.hasJOIN,vruData.clusterLeader);
            }

            if(clusteroperation.HasMember("clusterLeaveInfo"))
            {
                vruData.hasLEAVE = true;
                vruData.clusterID = clusteroperation["clusterLeaveInfo"]["clusterId"].GetInt();
            }

            if(clusteroperation.HasMember("clusterBreakupInfo"))
            {
                vruData.hasBREAKUP = true;
                vruData.timer=clusteroperation["clusterBreakupInfo"]["breakupTime"].GetInt();
            }
        
        }
        else
        {
            spdlog::info("No clusters container received");
        }
    }
    catch(const std::exception& e)
    {
        std::cerr << e.what() << '\n';
    }
    
    vruData.timestamp = std::chrono::steady_clock::now();

    {
        std::lock_guard<std::mutex> lock(*vamInfo_mutex_);
        recentVRUs[vruData.stationID] = vruData; 
        spdlog::info("Stored VRUData for stationID {}. Total VRUs stored: {}", vruData.stationID, recentVRUs.size());
    }

}


bool VruClusterProcessor::isSimilar(const VRUData& vru) {
    double speed_diff   = std::abs(myInfo.speed   - vru.speed);
    double heading_diff = std::abs(myInfo.heading  - vru.heading);
    double distance     = haversine(myInfo.latitude, myInfo.longitude,
                                    vru.latitude,   vru.longitude);

    if (myInfo.latitude == 0.0 && myInfo.longitude == 0.0) {
        spdlog::warn("[isSimilar] myInfo position not yet initialized, skipping");
        return false;
    }

    if (vru.speed >= 16383 || vru.heading >= 3601) {
        spdlog::warn("[isSimilar] stationID={} has unavailable motion data, skipping",
                     vru.stationID);
        return false;
    }

    if (myInfo.speed >= 16383 || myInfo.heading >= 3601) {
        spdlog::warn("[isSimilar] myInfo has unavailable motion data, skipping");
        return false;
    }

    spdlog::info("[isSimilar] stationID={} dist={:.1f}m speed_diff={:.2f} heading_diff={:.2f}",
                 vru.stationID, distance, speed_diff, heading_diff);

    return distance     <= clusterParams.join_distance   &&
           speed_diff   <= clusterParams.maxSpeedDiff    &&
           heading_diff <= clusterParams.maxHeadingDiffDeg;
}

double VruClusterProcessor::haversine(double lat1, double lon1, double lat2, double lon2) {

    lat1 = toRadians(lat1);
    lon1 = toRadians(lon1);
    lat2 = toRadians(lat2);
    lon2 = toRadians(lon2);

    double dLat = lat2 - lat1;
    double dLon = lon2 - lon1;


    double a = pow(sin(dLat / 2), 2) +
               cos(lat1) * cos(lat2) * pow(sin(dLon / 2), 2);

    double c = 2 * atan2(sqrt(a), sqrt(1 - a));

    return EARTH_RADIUS_M * c;
}


double VruClusterProcessor::toRadians(double degree) {
    return degree * M_PI / 180.0;
}

void VruClusterProcessor::decidenextaction() {
    while (true){  

        spdlog::info("Deciding next action based on current cluster state and configuration");
        spdlog::info("Current Cluster State: {}, Pending Action: {}", static_cast<int>(*cluster_state_), static_cast<int>(*pending_action_));
        //if force 1, create cluster
        if (message_config_.forceClusterOp == 1){
            spdlog::info("Forcing CREATE cluster operation due to configuration");
            *pending_action_ = PendingAction::CREATE;
            create_cluster_information_container();
            break;
        }

        if (*pending_action_ == PendingAction::NONE) {
            spdlog::debug("No pending action, evaluating next steps based on cluster state");
            destroy_cluster_operation_container(); 
            
            if (*cluster_state_ == ClusterState::VRU_ACTIVE_STANDALONE) {
                spdlog::info("Currently in VRU_ACTIVE_STANDALONE state, checking for nearby clusters to join");
                auto similars = 0;
                std::lock_guard<std::mutex> lock(*vamInfo_mutex_);
                for (const auto& [stationID, vru] : recentVRUs) {
                    if (stationID > 0 && isSimilar(vru)) { 
                        //join the cluster
                        similars++;
                        if (vru.hasCluster) {
                            myInfo.cluster_id = vru.clusterID;
                            myInfo.cluster_leader = vru.clusterLeader;
                            *cluster_state_ = ClusterState::VRU_ACTIVE_STANDALONE;
                            myInfo.cardinality = vru.cardinality; // to know how many members are in the cluster before joining
                            *pending_action_ = PendingAction::JOIN;
                            spdlog::info("Decided to JOIN cluster ID {} led by stationID {}", myInfo.cluster_id, myInfo.cluster_leader);
                            create_cluster_operation_container(*pending_action_,ClusterLeaveReason::NotProvided,ClusterBreakupReason::NotProvided);
                            myInfo.join_attempt_timer = std::chrono::steady_clock::now();
                            break;
                        }

                        spdlog::info("Found similar VRU with stationID {} but not in a cluster", stationID);
                        spdlog::info("Total similar VRUs found: {}", similars);
                        
                        if (similars >= clusterParams.minClusterSize && std::chrono::steady_clock::now() > currentClusterInfo.cooldown_timer + std::chrono::seconds(clusterParams.cooldownAfterBreakup_s) ){
                            //create a cluster
                            spdlog::info("Decided to CREATE a new cluster as no nearby clusters found and similars: {}", similars);
                            currentClusterInfo.cluster_leader = station_info_.stationID; 
                            *cluster_state_ = ClusterState::VRU_ACTIVE_CLUSTER_LEADER;
                            currentClusterInfo.cluster_id = rand() % 255 + 1; 
                            currentClusterInfo.cardinality = 1; 
                            *pending_action_ = PendingAction::CREATE;
                            spdlog::info("Decided to CREATE a new cluster ID {} as leader", currentClusterInfo.cluster_id);
                            create_cluster_information_container();
                            break;
    
                        }
                    }
                    
                }
            } else if (*cluster_state_ == ClusterState::VRU_ACTIVE_CLUSTER_LEADER){
                //monitor if im alone in the cluster to breakup or if someone wants to join
                for (const auto& [stationID, vru] : recentVRUs) {
                    if (vru.hasJOIN && vru.clusterID == currentClusterInfo.cluster_id && vru.timer <=1 && stationID>0){
                        if (currentClusterInfo.cardinality >= clusterParams.maxClusterSize) {
                            spdlog::warn("[handle_leader] Cluster full, rejecting JOIN from stationID={}", stationID);
                        }
                        if (!recentVRUs[stationID].hasJoinProcessed) {
                            spdlog::info("Processing JOIN from stationID {}", stationID);
                            currentClusterInfo.cardinality++;
                            recentVRUs[stationID].hasJoinProcessed = true;
                            double distance = haversine(myInfo.latitude, myInfo.longitude,
                                                        vru.latitude, vru.longitude);
                            currentClusterInfo.members_distance.push_back({stationID, distance});
                            update_bounding_box();
                            currentClusterInfo.alone_timer = std::chrono::steady_clock::now();
                        }
                        spdlog::info("A VRU with stationID {} is joining the cluster. New cardinality: {}", stationID, currentClusterInfo.cardinality);
                        update_cluster_information_container();
                        *pending_action_ = PendingAction::NONE; // reset pending action
                        currentClusterInfo.alone_timer = std::chrono::steady_clock::now();
                    }

                    if (vru.hasLEAVE && vru.clusterID == currentClusterInfo.cluster_id && vru.timer <=1 && stationID>0){
                        //someone wants to leave
                        if(recentVRUs[stationID].clusterID == currentClusterInfo.cluster_id){
                            spdlog::warn("Received LEAVE request from stationID {} which is in my cluster, processing leave", stationID);
                            currentClusterInfo.cardinality--;
                            recentVRUs[stationID].clusterID = 0;
                            recentVRUs[stationID].hasJoinProcessed = false;  
                        }
                        spdlog::info("A VRU with stationID {} is leaving the cluster. New cardinality: {}", stationID, currentClusterInfo.cardinality);
                        update_cluster_information_container();
                        *pending_action_ = PendingAction::NONE; // reset pending action
                        recentVRUs.erase(stationID);
                    }
                }
                if (currentClusterInfo.cardinality <=1){
                    auto now = std::chrono::steady_clock::now();
                    auto duration_alone = std::chrono::duration_cast<std::chrono::seconds>(now - currentClusterInfo.alone_timer).count();
                    spdlog::debug("Time alone in cluster: {} seconds", duration_alone);
                    if(duration_alone >= MAX_ALONE_TIME_S){
                        spdlog::warn("Alone breakup timeout exceeded, breaking up the cluster");
                        *pending_action_ = PendingAction::END_BREAKUP;
                        create_cluster_operation_container(*pending_action_,ClusterLeaveReason::NotProvided,ClusterBreakupReason::ClusteringPurposeCompleted);
                        currentClusterInfo.cooldown_timer = std::chrono::steady_clock::now();
                    }
                }
            }else if (*cluster_state_ == ClusterState::VRU_PASSIVE){
                if(myInfo.joined == false)
                {
                    std::lock_guard<std::mutex> lock(*vamInfo_mutex_);
                    auto it = recentVRUs.find(myInfo.cluster_leader);
                    spdlog::debug("[VruClusterProcessor]Looking for leader stationID {} in recent VRUs", myInfo.cluster_leader);
                    if (it != recentVRUs.end()) {
                        spdlog::debug("Found leader VRU data, checking for cardinality update");
                        spdlog::debug("[VruClusterProcessor]Leader cardinality: {}, my cardinality: {}", it->second.cardinality, myInfo.cardinality);
                        bool leader_updated = myInfo.cardinality - it->second.cardinality < 0; 
                        if (leader_updated){
                            myInfo.cardinality = it->second.cardinality;
                            spdlog::warn("[VruClusterProcessor]Leader acknowledged my join. New cardinality: {}", myInfo.cardinality);
                            myInfo.joined = true;
                            myInfo.last_leader_msg = it->second.timestamp;
                            *pending_action_= PendingAction::NONE;
                        }else{
                            // check join timeout
                            auto now = std::chrono::steady_clock::now();
                            auto join_elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - myInfo.join_attempt_timer).count();
                            if (join_elapsed >= clusterParams.joinTimeoutS) {
                                spdlog::warn("[VruClusterProcessor] Join timeout, leader {} never acknowledged, leaving",myInfo.cluster_leader);
                                *pending_action_ = PendingAction::LEAVE;
                                create_cluster_operation_container(*pending_action_,ClusterLeaveReason::FailedJoin,ClusterBreakupReason::NotProvided);
                                
                            }
                        }
                    }else {
                        spdlog::warn("[VruClusterProcessor]Leader VRU data not found, cannot update cardinality wait a bit longer else leave the cluster");
                    }
                } else {
                    // already joined, monitor leader
                    auto it = recentVRUs.find(myInfo.cluster_leader);
                    if (it != recentVRUs.end()) { 
                        myInfo.last_leader_msg = it->second.timestamp;
                        // check leader silence
                        auto now = std::chrono::steady_clock::now();
                        auto duration_since_last_leader = std::chrono::duration_cast<std::chrono::seconds>(now - myInfo.last_leader_msg).count();

                        if (duration_since_last_leader >= MAX_LEADER_SILENCE_S) {
                            spdlog::warn("[VruClusterProcessor] Leader silence timeout, leaving");
                            *pending_action_ = PendingAction::LEAVE;
                            create_cluster_operation_container( *pending_action_, ClusterLeaveReason::ClusterLeaderLost,ClusterBreakupReason::NotProvided);
                            return;
                        }

                        // check leader still similar
                        if (!isSimilar(it->second)) {
                            spdlog::warn("[VruClusterProcessor] Leader no longer similar, leaving");
                            *pending_action_ = PendingAction::LEAVE;
                            create_cluster_operation_container( *pending_action_ ,ClusterLeaveReason::OutOfClusterSpeedRange,ClusterBreakupReason::NotProvided);
                            return;
                        }
                    } else {
                        spdlog::warn("[VruClusterProcessor] Leader not found in recent VRUs");
                    }
                }
            }

            spdlog::debug("Decided next action: {:?}", static_cast<int>(*pending_action_));
        }
        auto end =  std::chrono::steady_clock::now();

        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
}

void VruClusterProcessor::create_cluster_operation_container(PendingAction pending_action,ClusterLeaveReason reason,ClusterBreakupReason breakreason) {
    auto start = std::chrono::steady_clock::now();
    spdlog::debug("Creating cluster operation container");
 
    rapidjson::MemoryPoolAllocator<>& allocator = vam_shared_data_->containers["vruClusterOperationContainer"].GetAllocator();
    rapidjson::Value doc(rapidjson::kObjectType);


    switch (*pending_action_)
    {
        case PendingAction::JOIN: {
            if (*cluster_state_ != ClusterState::VRU_ACTIVE_STANDALONE || myInfo.joined) {
                spdlog::warn("Cannot join cluster: either not in standalone state or already joined");
                break;
            }
            if (!myInfo.cluster_id) {
                spdlog::error("No cluster ID available to join");
                break;
            }

            if(vam_shared_data_->containers["vruClusterOperationContainer"].HasMember("clusterJoinInfo")){
                spdlog::warn("clusterJoinInfo already exists in operation container, not creating again, means operations in course already :)");
                break;
            }

            doc.SetObject();
            doc.AddMember("clusterId", myInfo.cluster_id, allocator);
            doc.AddMember("joinTime",myInfo.join_timer , allocator); 
            spdlog::info("Adding clusterJoinInfo to operation container");
            vam_shared_data_->containers["vruClusterOperationContainer"].AddMember("clusterJoinInfo", doc, allocator);
            break;
        }
    
        case PendingAction::LEAVE: {
            spdlog::info("Leaving cluster ID {}", myInfo.cluster_id);
            doc.SetObject();
            doc.AddMember("clusterId",myInfo.cluster_id, allocator);
            doc.AddMember("clusterLeaveReason",static_cast<int>(reason), allocator);
            vam_shared_data_->containers["vruClusterOperationContainer"].AddMember("clusterLeaveInfo", doc, allocator);

            spdlog::info("clusterLeaveInfo container built, waiting for sender");

            recentVRUs.erase(myInfo.cluster_leader);
            myInfo.joined         = false;
            myInfo.cluster_id     = 0;
            myInfo.cluster_leader = 0;
            myInfo.cardinality    = 1;
            *cluster_state_       = ClusterState::VRU_ACTIVE_STANDALONE;
            *pending_action_      = PendingAction::NONE;
            spdlog::info("[VruClusterProcessor] Left cluster, back to STANDALONE");

            break;
        }

        case PendingAction::END_BREAKUP: {
            spdlog::info("Breaking up cluster ID {}", currentClusterInfo.cluster_id);
            doc.SetObject();
            doc.AddMember("clusterBreakupReason", static_cast<int>(breakreason), allocator);
            doc.AddMember("breakupTime", myInfo.breakup_timer, allocator); 
            vam_shared_data_->containers["vruClusterOperationContainer"].AddMember("clusterBreakupInfo", doc, allocator);
            currentClusterInfo.cooldown_timer = std::chrono::steady_clock::now(); 
            break;
        }
        default:
            break;
    }

    auto end =  std::chrono::steady_clock::now();
    if(performanceLogs_) {
        double duration = std::chrono::duration<double, std::milli>(end - start).count();
        sender_file_logger_->info("{}", "VruClusterProcessorcreateclusteroperationcontainer", duration);
    }
}

void VruClusterProcessor::destroy_cluster_operation_container(){
    spdlog::debug("Destroying cluster operation container");
    vam_shared_data_->containers["vruClusterOperationContainer"].SetObject(); //reset the container
}

void VruClusterProcessor::destroy_cluster_information_container(){
    spdlog::debug("Destroying cluster information container");
    vam_shared_data_->containers["vruClusterInformationContainer"].SetObject(); //reset the container
}

double VruClusterProcessor::variance(const std::vector<double>& vals) {
    if (vals.size() < 2) return 0.0;
    double mean = std::accumulate(vals.begin(), vals.end(), 0.0) / vals.size();
    double var  = 0.0;
    for (auto v : vals) var += (v - mean) * (v - mean);
    return var / vals.size();
}


void VruClusterProcessor::update_bounding_box() {
    if (currentClusterInfo.members_distance.empty()) {
        currentClusterInfo.box_type = "circular";
        currentClusterInfo.radius   = 1.0;
        update_cluster_information_container();
        return;
    }

    double radius = 0;
    for (auto& [id, dist] : currentClusterInfo.members_distance) {
        radius = std::max(radius, dist);
    }
    currentClusterInfo.radius = radius * 1.1;

    if (currentClusterInfo.members_distance.size() >= 3) {
        std::vector<double> dists;
        for (auto& [id, dist] : currentClusterInfo.members_distance)
            dists.push_back(dist);

        double var = variance(dists);
        double mean = std::accumulate(dists.begin(), dists.end(), 0.0) / dists.size();

        if (var / (mean * mean + 1e-9) > 0.3) {
            currentClusterInfo.box_type  = "rectangular";
            currentClusterInfo.semiLength = radius * 1.1;
            currentClusterInfo.semiBreadth = radius * 0.5;
        } else {
            currentClusterInfo.box_type = "circular";
        }
    } else {
        currentClusterInfo.box_type = "circular";
    }

    spdlog::info("[UPDATEBOUNDINGBOX]Updated bounding box: type={}, radius={:.2f}", currentClusterInfo.box_type, currentClusterInfo.radius);

    update_cluster_information_container();
}

void VruClusterProcessor::create_cluster_information_container() {
    auto start = std::chrono::steady_clock::now();
    spdlog::debug("Creating cluster information container");
    vam_shared_data_->containers["vruClusterInformationContainer"].SetObject();
    rapidjson::MemoryPoolAllocator<>& allocator = vam_shared_data_->containers["vruClusterInformationContainer"].GetAllocator();


    vam_shared_data_->containers["vruClusterInformationContainer"]
    .AddMember("clusterId", currentClusterInfo.cluster_id, allocator);
    spdlog::info("Cluster ID set to {}", currentClusterInfo.cluster_id);


    rapidjson::Value clusterBoundingBoxShape(rapidjson::kObjectType);
    if(currentClusterInfo.box_type == "rectangular")
    {
        rapidjson::Value clusterRectangle(rapidjson::kObjectType);
        clusterRectangle.AddMember("semiMajorRangeLength", currentClusterInfo.semiBreadth, allocator); 
        clusterRectangle.AddMember("semiMinorRangeLength", currentClusterInfo.semiLength ,allocator);
        clusterRectangle.AddMember("semiMajorRangeOrientation", 0, allocator);
        clusterBoundingBoxShape.AddMember("clusterRectangle", clusterRectangle, allocator);
    }
    else if(currentClusterInfo.box_type == "circular")
    {
        rapidjson::Value clusterCircle(rapidjson::kObjectType);
        clusterCircle.AddMember("radius", currentClusterInfo.radius, allocator);
        clusterBoundingBoxShape.AddMember("clusterCircle", clusterCircle, allocator);
    }
    else
    {
        spdlog::warn("Unknown box type: {}", currentClusterInfo.box_type);
    }

    vam_shared_data_->containers["vruClusterInformationContainer"]
    .AddMember("clusterBoundingBoxShape", clusterBoundingBoxShape, allocator);
    vam_shared_data_->containers["vruClusterInformationContainer"]
    .AddMember("clusterCardinalitySize", 1, allocator);

    rapidjson::Value clusterProfiles(rapidjson::kObjectType);
    clusterProfiles.AddMember("pedestrian",   
    static_cast<VruProfile>( vru_characteristics_.profile) == VruProfile::Pedestrian,   allocator);
    clusterProfiles.AddMember("cyclist",      
    static_cast<VruProfile>(vru_characteristics_.profile) == VruProfile::Cyclist,      allocator);
    clusterProfiles.AddMember("motorcyclist", 
    static_cast<VruProfile>(vru_characteristics_.profile) == VruProfile::Motorcyclist, allocator);
    clusterProfiles.AddMember("animal",       
    static_cast<VruProfile>(vru_characteristics_.profile) == VruProfile::Animal,       allocator);

    vam_shared_data_->containers["vruClusterInformationContainer"]
    .AddMember("clusterProfiles", clusterProfiles, allocator);

    *pending_action_ = PendingAction::NONE;
    currentClusterInfo.alone_timer = std::chrono::steady_clock::now();
    
}

void VruClusterProcessor::update_cluster_information_container() {
    rapidjson::MemoryPoolAllocator<>& allocator = vam_shared_data_->containers["vruClusterInformationContainer"].GetAllocator();

    auto& clusterInfo = vam_shared_data_->containers["vruClusterInformationContainer"];

    clusterInfo["clusterId"].SetInt(currentClusterInfo.cluster_id);
    clusterInfo["clusterCardinalitySize"].SetInt(currentClusterInfo.cardinality);

    if (clusterInfo.HasMember("clusterBoundingBoxShape"))
        clusterInfo.RemoveMember("clusterBoundingBoxShape");

    rapidjson::Value boundingBox(rapidjson::kObjectType);

    if (currentClusterInfo.box_type == "rectangular") {

        int semiLengthVal  = std::clamp(static_cast<int>(currentClusterInfo.semiLength),  1, 255);
        int semiBreadthVal = std::clamp(static_cast<int>(currentClusterInfo.semiBreadth), 1, 255);

        rapidjson::Value rect(rapidjson::kObjectType);
        rect.AddMember("semiMajorRangeLength",  semiLengthVal,  allocator);
        rect.AddMember("semiMinorRangeLength", semiBreadthVal, allocator);
        rect.AddMember("semiMajorRangeOrientation", 0, allocator);
        boundingBox.AddMember("clusterRectangle", rect, allocator);
    } else {
        int radiusVal = std::clamp(static_cast<int>(currentClusterInfo.radius), 1, 255);

        rapidjson::Value circle(rapidjson::kObjectType);
        circle.AddMember("radius", radiusVal, allocator);
        boundingBox.AddMember("clusterCircle", circle, allocator);
    }

    clusterInfo.AddMember("clusterBoundingBoxShape", boundingBox, allocator);

    spdlog::debug("[update_cluster_information_container] clusterId={}, cardinality={}, "
                  "box={}, radius={:.1f}m",
                  currentClusterInfo.cluster_id, currentClusterInfo.cardinality,
                  currentClusterInfo.box_type,   currentClusterInfo.radius);
}

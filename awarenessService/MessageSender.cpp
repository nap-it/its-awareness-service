#include "MessageSender.h"

MessageSender::MessageSender(std::shared_ptr<SharedMessageData> msg_shared_data,
                     std::shared_ptr<std::mutex> msgInfo_mutex_,
                     data_mqtt_server mqtt_data,
                     MessageConfig message_config,
                     VehicleCharacteristics vehicle_characteristics,
                     StationInfo station_info,
                     std::shared_ptr<ClusterState> cluster_state,
                     std::shared_ptr<PendingAction> pending_action,
                    bool performanceLogs,
                    std::atomic<bool> *shutdown_flag)
    : msg_shared_data_(msg_shared_data),
      msgInfo_mutex_(msgInfo_mutex_),
      message_config_(message_config),
      vehicle_characteristics_(vehicle_characteristics),
      station_info_(station_info),
      cluster_state_(cluster_state),
      pending_action_(pending_action),
      performanceLogs_(performanceLogs),
      shutdown_flag_(shutdown_flag),
      mqtt_server_(mqtt_data) // only needs to publish, not subscribe
{
     // File logger
    if (!std::filesystem::exists("/logs")) {
        std::filesystem::create_directory("/logs");
    } else if (std::filesystem::exists("/logs/MessageSender.csv")) {
        std::filesystem::remove("/logs/MessageSender.csv");
    }
    if(performanceLogs_) {
        sender_file_logger_ = spdlog::basic_logger_mt("sender_logger", "/logs/MessageSender.csv");
        sender_file_logger_->set_pattern("%v");
    }

    mqtt_data_ = mqtt_data;
    last_message_sent_.low_frequency_sent = 0;
}

void MessageSender::run()
{
    spdlog::debug("[MessageSender::run] Starting");
    //Wait for MQTT connection
    while (!shutdown_flag_->load() && !mqtt_server_.is_connected())
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    unsigned int generationDeltaTime;

    while (!shutdown_flag_->load())
    {
        auto start = std::chrono::steady_clock::now();
        std::chrono::steady_clock::time_point end_publishing = start;

        // Time now in milliseconds since UNIX epoch
        unsigned long int time_now = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();

        generationDeltaTime = calculateGenerationDeltaTime(time_now);
        bool to_send = false;
        optionalContainers optional_containers_to_publish;
        optional_containers_to_publish.resetFields();
        rapidjson::Document messageInfo_full;

        std::unique_lock<std::mutex> lock(*msgInfo_mutex_);

        const bool basic_container_available = msg_shared_data_->containers_available_status[MessageContainer::Basic];
        const bool high_frequency_container_available = msg_shared_data_->containers_available_status[MessageContainer::HighFrequency];
        const bool required_containers_available =
            basic_container_available ||
            ((message_config_.messageType == "CAM" && (station_info_.stationType == 15 || high_frequency_container_available)) ||
             (message_config_.messageType == "VAM" && high_frequency_container_available));

        spdlog::debug("[MessageSender::run] Availability of the containers:");
        spdlog::debug("[MessageSender::run] BasicContainer: {}", basic_container_available);
        spdlog::debug("[MessageSender::run] HighFrequencyContainer: {}", high_frequency_container_available);

        // If the mandatory containers are unavailable, skip this cycle.
        if(required_containers_available)
        {
            // Get current station dynamics info
            stationDynamicsInfo current_station_info = getCurrentStationInfo();

            // Determine if a new message should be sent
            to_send = shouldSendMessage(time_now, last_message_sent_, current_station_info);

            if (to_send) {
                optional_containers_to_publish = containersToPublish(time_now, last_message_sent_.low_frequency_sent);

                if (message_config_.messageType == "CAM"){
                    copyMessage(generationDeltaTime, optional_containers_to_publish, messageInfo_full);
                }
                else{
                    if (message_config_.vruCluster == 0 ||
                        (message_config_.vruCluster == 1 && *cluster_state_ != ClusterState::VRU_PASSIVE)) {
                        copyMessage(generationDeltaTime, optional_containers_to_publish, messageInfo_full);
                    }
                }
            }
        }
        else {
            spdlog::debug("[MessageSender::run] Mandatory containers unavailable, skipping this cycle");
        }

        if (lock.owns_lock()) {
            lock.unlock();
        }

        if (messageInfo_full.IsObject()) {
            if (message_config_.messageType == "CAM"){
                publishCam(messageInfo_full, time_now);
            }
            else{
                publishVam(messageInfo_full, time_now);
            }
            end_publishing = std::chrono::steady_clock::now();
        }

        if (performanceLogs_) {
            auto end_computation = std::chrono::steady_clock::now();
            double publishing_latency = std::chrono::duration<double, std::nano>(end_publishing - start).count();
            double total_latency = std::chrono::duration<double, std::nano>(end_computation - start).count();

            sender_file_logger_->info("MessageSender,run,{},{},{},{},{},{},{}",time_now, publishing_latency, total_latency, to_send, optional_containers_to_publish.low_frequency, optional_containers_to_publish.path_size, optional_containers_to_publish.special_vehicle);
        }

        // Sleep for the current request rate - time taken to process this cycle.
        auto end = std::chrono::steady_clock::now();
        double elapsed_ms = std::chrono::duration<double, std::milli>(end - start).count();
        double sleep_time_ms = PERIOD_RUN_FUNCTION_MS - elapsed_ms;

         spdlog::debug("[MessageSender::run] Total latency: {}\tSleep time: {}",elapsed_ms, sleep_time_ms);

        if (sleep_time_ms > 0) {
            std::this_thread::sleep_for(std::chrono::duration<double, std::milli>(sleep_time_ms));
        }
    }
    spdlog::info("[MessageSender::run] Shutdown requested");
}


optionalContainers MessageSender::containersToPublish(unsigned long int time_now, unsigned long int low_frequency_sent){
    // Variable to check if optional containers are present.
    optionalContainers optional_containers_to_publish;
    optional_containers_to_publish.resetFields();

    if (station_info_.stationType == 15){
        return optional_containers_to_publish; // RSUs only send mandatory containers
    }

    if (message_config_.messageType == "CAM"){
        if (time_now - low_frequency_sent >= CAM_LOW_FREQUENCY_PERIOD)
        {
            optional_containers_to_publish.low_frequency = msg_shared_data_->containers_available_status[MessageContainer::LowFrequency];

            if (optional_containers_to_publish.low_frequency) {
                optional_containers_to_publish.path_size =
                    msg_shared_data_->containers["lowFrequencyContainer"]["basicVehicleContainerLowFrequency"]["pathHistory"].Size();
            }
            if (vehicle_characteristics_.role != 0 &&
                msg_shared_data_->containers_available_status[MessageContainer::Special]) {
                optional_containers_to_publish.special_vehicle = true;
            }
            spdlog::debug("[MessageSender::containersToPublish] PathHistory size: {}", optional_containers_to_publish.path_size);
        }
    }
    else{
        if (time_now - low_frequency_sent >= VAM_LOW_FREQUENCY_PERIOD)
        {
            optional_containers_to_publish.low_frequency = msg_shared_data_->containers_available_status[MessageContainer::LowFrequency];
        }

        if (message_config_.vruCluster != 0) {
            optional_containers_to_publish.cluster_info =
                msg_shared_data_->containers["vruClusterInformationContainer"].IsObject() &&
                !msg_shared_data_->containers["vruClusterInformationContainer"].ObjectEmpty();

            optional_containers_to_publish.cluster_operation =
                msg_shared_data_->containers["vruClusterOperationContainer"].IsObject() &&
                !msg_shared_data_->containers["vruClusterOperationContainer"].ObjectEmpty();
        }
    }

    return optional_containers_to_publish;

}

void MessageSender::copyMessage(unsigned int generationDeltaTime, optionalContainers optional_containers_to_publish, rapidjson::Document &message)
{
    message.SetObject();
    rapidjson::MemoryPoolAllocator<>& allocator = message.GetAllocator();
    rapidjson::Value msgParameters(rapidjson::kObjectType);

    rapidjson::Value basicContainer(rapidjson::kObjectType);
    basicContainer.CopyFrom(msg_shared_data_->containers["basicContainer"], allocator);

    msgParameters.AddMember("basicContainer", basicContainer, allocator);

    if (message_config_.messageType == "CAM"){
        rapidjson::Value highFrequencyContainer(rapidjson::kObjectType);
        highFrequencyContainer.CopyFrom(msg_shared_data_->containers["highFrequencyContainer"], allocator);

        msgParameters.AddMember("highFrequencyContainer", highFrequencyContainer, allocator);

        if (optional_containers_to_publish.low_frequency){
            rapidjson::Value lowFrequencyContainer(rapidjson::kObjectType);
            lowFrequencyContainer.CopyFrom(msg_shared_data_->containers["lowFrequencyContainer"], allocator);
            msgParameters.AddMember("lowFrequencyContainer", lowFrequencyContainer, allocator);
        }

        if(optional_containers_to_publish.special_vehicle){
            rapidjson::Value specialVehicleContainer(rapidjson::kObjectType);
            specialVehicleContainer.CopyFrom(msg_shared_data_->containers["specialVehicleContainer"], allocator);
            msgParameters.AddMember("specialVehicleContainer", specialVehicleContainer, allocator);
        }

        message.AddMember("camParameters", msgParameters, allocator);

    }
    else{
        rapidjson::Value highFrequencyContainer(rapidjson::kObjectType);
        highFrequencyContainer.CopyFrom(msg_shared_data_->containers["vruHighFrequencyContainer"], allocator);

        msgParameters.AddMember("vruHighFrequencyContainer", highFrequencyContainer, allocator);

        if (optional_containers_to_publish.low_frequency) {
            rapidjson::Value lowFrequencyContainer(rapidjson::kObjectType);
            lowFrequencyContainer.CopyFrom(msg_shared_data_->containers["vruLowFrequencyContainer"], allocator);
            msgParameters.AddMember("vruLowFrequencyContainer", lowFrequencyContainer, allocator);
        }

        if(optional_containers_to_publish.cluster_info){
            rapidjson::Value vruClusterinfoContainer(rapidjson::kObjectType);
            vruClusterinfoContainer.CopyFrom(msg_shared_data_->containers["vruClusterInformationContainer"], allocator);
            msgParameters.AddMember("vruClusterInformationContainer", vruClusterinfoContainer, allocator);
        }

        if(optional_containers_to_publish.cluster_operation){
            updateVruClusterOperationContainer();

            rapidjson::Value vruClusteroperationContainer(rapidjson::kObjectType);
            vruClusteroperationContainer.CopyFrom(msg_shared_data_->containers["vruClusterOperationContainer"], allocator);
            clearCompletedVruClusterOperationContainer();
            msgParameters.AddMember("vruClusterOperationContainer", vruClusteroperationContainer, allocator);
        }

        message.AddMember("vamParameters", msgParameters, allocator);
    }

    message.AddMember("generationDeltaTime", generationDeltaTime, allocator);
}

void MessageSender::updateVruClusterOperationContainer()
{
    rapidjson::Document &operation_container = msg_shared_data_->containers["vruClusterOperationContainer"];

    if(operation_container.HasMember("clusterJoinInfo")){

        if (!join_timer_started_) {
            join_deadline_ = std::chrono::steady_clock::now() + std::chrono::milliseconds(3000);
            join_timer_started_ = true;
        }

        auto remaining_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            join_deadline_ - std::chrono::steady_clock::now()).count();

        int joinTime_value = std::max(1, static_cast<int>(std::ceil(remaining_ms / 256.0)));
        
        msg_shared_data_->containers["vruClusterOperationContainer"]
            ["clusterJoinInfo"]["joinTime"].SetInt(joinTime_value);
        spdlog::debug("[MessageSender::publishVam] Current joinTime: {}", joinTime_value);
        last_message_sent_.cluster_operationjoin_timer = remaining_ms;
        if (remaining_ms <= 0) {
            *cluster_state_ = ClusterState::VRU_PASSIVE;
            *pending_action_ = PendingAction::NONE;
            last_message_sent_.cluster_operationjoin_timer = 0;
            operation_container.SetObject();
            join_timer_started_ = false;

            
        }

    }

    if(operation_container.HasMember("clusterBreakupInfo")){
        
        if (!breakup_timer_started_) {
            breakup_deadline_ = std::chrono::steady_clock::now() + std::chrono::milliseconds(3000);
            breakup_timer_started_ = true;
        }

        auto remaining_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            breakup_deadline_ - std::chrono::steady_clock::now()).count();

        int breakupTime_value = std::max(1, static_cast<int>(std::ceil(remaining_ms / 256.0)));

        msg_shared_data_->containers["vruClusterOperationContainer"]
            ["clusterBreakupInfo"]["breakupTime"].SetInt(breakupTime_value);
        last_message_sent_.cluster_operationbreak_timer = remaining_ms;

        if (remaining_ms <= 0) {
            *cluster_state_ = ClusterState::VRU_ACTIVE_STANDALONE;
            *pending_action_ = PendingAction::NONE;
            breakup_timer_started_ = false; // reset for next breakup
            last_message_sent_.cluster_operationbreak_timer = 0;
            spdlog::info("[MessageSender::publishVam] Cluster broken up");
        }
    }


    if(operation_container.HasMember("clusterLeaveInfo")){
        spdlog::info("[MessageSender::publishVam] LEAVING cluster, back to standalone");

        if (!leave_timer_started_) {
            leave_deadline_ = std::chrono::steady_clock::now() + std::chrono::milliseconds(1000);
            leave_timer_started_ = true;
        }

        auto remaining_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            leave_deadline_ - std::chrono::steady_clock::now()).count();

        last_message_sent_.cluster_operationleave_timer = remaining_ms;


        if (remaining_ms <= 0) {
            *cluster_state_ = ClusterState::VRU_ACTIVE_STANDALONE;
            *pending_action_ = PendingAction::NONE;
            msg_shared_data_->containers["vruClusterOperationContainer"].SetObject();
            leave_timer_started_ = false;
            spdlog::info("[MessageSender::publishVam] Left cluster, back to standalone");
        }
    }
}

void MessageSender::clearCompletedVruClusterOperationContainer()
{
    rapidjson::Document &operation_container = msg_shared_data_->containers["vruClusterOperationContainer"];

    if(operation_container.HasMember("clusterJoinInfo") &&
       last_message_sent_.cluster_operationjoin_timer == 0){
        operation_container.SetObject();
        join_timer_started_ = false;
    }

    if(operation_container.HasMember("clusterBreakupInfo") &&
       last_message_sent_.cluster_operationbreak_timer == 0){
        operation_container.SetObject();
        msg_shared_data_->containers["vruClusterInformationContainer"].SetObject();
        breakup_timer_started_ = false; 
    }

    if(operation_container.HasMember("clusterLeaveInfo") &&
       last_message_sent_.cluster_operationleave_timer == 0){
        operation_container.SetObject();
        leave_timer_started_ = false; 
    }
}

void MessageSender::publishCam(rapidjson::Document &message, unsigned long int time_now)
{
    bool published = mqttPublish(message);

    spdlog::debug("[MessageSender::publishCam] Published CAM");

    if (published){
        rapidjson::Value &camParameters = message["camParameters"];
        rapidjson::Value &basicContainer = camParameters["basicContainer"];

        // Update the last message sent
        last_message_sent_.time = time_now;
        last_message_sent_.latitude = basicContainer["referencePosition"]["latitude"].GetDouble();
        last_message_sent_.longitude = basicContainer["referencePosition"]["longitude"].GetDouble();
        if(station_info_.stationType != 15){ // if not RSU
            rapidjson::Value &highFrequencyContainer = camParameters["highFrequencyContainer"]["basicVehicleContainerHighFrequency"];
            last_message_sent_.heading = highFrequencyContainer["heading"]["headingValue"].GetDouble();
            last_message_sent_.speed = highFrequencyContainer["speed"]["speedValue"].GetDouble();
        }
        if (camParameters.HasMember("lowFrequencyContainer")) {
            last_message_sent_.low_frequency_sent = time_now;
        }
    }
}

void MessageSender::publishVam(rapidjson::Document &message, unsigned long int time_now)
{
    auto start = std::chrono::steady_clock::now();
    rapidjson::Value &vamParameters = message["vamParameters"];

    if (message_config_.vruCluster == 1){
        spdlog::info("[MessageSender::publishVam] publishing VAM Cluster");

        auto end_computation = std::chrono::steady_clock::now();
        bool published = mqttPublish(message);
        auto end_publishing = std::chrono::steady_clock::now();

        if (published){
            // Update the last message sent
            last_message_sent_.time = time_now;
            last_message_sent_.latitude = vamParameters["basicContainer"]["referencePosition"]["latitude"].GetDouble();
            last_message_sent_.longitude = vamParameters["basicContainer"]["referencePosition"]["longitude"].GetDouble();
            last_message_sent_.heading = vamParameters["vruHighFrequencyContainer"]["heading"]["headingValue"].GetDouble();
            last_message_sent_.speed = vamParameters["vruHighFrequencyContainer"]["speed"]["speedValue"].GetDouble();
            if (vamParameters.HasMember("vruLowFrequencyContainer")) {
                last_message_sent_.low_frequency_sent = time_now;
            }

            if (performanceLogs_) {
            double computation_latency = std::chrono::duration<double, std::nano>(end_computation - start).count();
            double publish_latency = std::chrono::duration<double, std::nano>(end_publishing - end_computation).count();

            sender_file_logger_->info("MessageSender,VAMCluster,{},{}", vamParameters.HasMember("vruClusterInformationContainer"), vamParameters.HasMember("vruClusterOperationContainer"));
            }
        }

    }else if (message_config_.vruCluster == 0){

        auto end_computation = std::chrono::steady_clock::now();
        bool published = mqttPublish(message);
        auto end_publishing = std::chrono::steady_clock::now();


        if (published){
            // Update the last message sent
            last_message_sent_.time = time_now;
            last_message_sent_.latitude = vamParameters["basicContainer"]["referencePosition"]["latitude"].GetDouble();
            last_message_sent_.longitude = vamParameters["basicContainer"]["referencePosition"]["longitude"].GetDouble();
            last_message_sent_.heading = vamParameters["vruHighFrequencyContainer"]["heading"]["headingValue"].GetDouble();
            last_message_sent_.speed = vamParameters["vruHighFrequencyContainer"]["speed"]["speedValue"].GetDouble();
            if (vamParameters.HasMember("vruLowFrequencyContainer")) {
                last_message_sent_.low_frequency_sent = time_now;
            }

        }
    }
}

bool MessageSender::mqttPublish(rapidjson::Document & message){
    auto start = std::chrono::steady_clock::now();

    // Convert Document to string
    rapidjson::StringBuffer buffer;
    rapidjson::Writer<rapidjson::StringBuffer> writer(buffer);

    message.Accept(writer);
    std::string msg_str = buffer.GetString();

    auto end_computation = std::chrono::steady_clock::now();

    mqtt_server_.publish(mqtt_data_.publish_topic, msg_str);

    auto end_publishing = std::chrono::steady_clock::now();
    bool published = true;

    return published;
}



stationDynamicsInfo MessageSender::getCurrentStationInfo(){
    stationDynamicsInfo info;
    info.resetFields();

    try{
        info.available = true;
        info.latitude = msg_shared_data_->containers["basicContainer"]["referencePosition"]["latitude"].GetFloat();
        info.longitude = msg_shared_data_->containers["basicContainer"]["referencePosition"]["longitude"].GetFloat();
        if(message_config_.messageType == "CAM" && station_info_.stationType != 15){ // if not RSU
            info.speed = msg_shared_data_->containers["highFrequencyContainer"]["basicVehicleContainerHighFrequency"]["speed"]["speedValue"].GetDouble();
            info.heading = msg_shared_data_->containers["highFrequencyContainer"]["basicVehicleContainerHighFrequency"]["heading"]["headingValue"].GetDouble();
        }
        else if (message_config_.messageType == "VAM"){
            info.speed = msg_shared_data_->containers["vruHighFrequencyContainer"]["speed"]["speedValue"].GetDouble();
            info.heading = msg_shared_data_->containers["vruHighFrequencyContainer"]["heading"]["headingValue"].GetDouble();
        }

    }catch (const std::exception &e){
        spdlog::error("[MessageSender::getCurrentStationInfo] Error getting station dynamics info: {}", e.what());
        info.available = false;
    }

    return info;
}

bool MessageSender::shouldSendMessage(unsigned long int time_now, last_message_sent last_message, stationDynamicsInfo current_station_info){

    spdlog::debug("[MessageSender::shouldSendMessage] Checking if message should be sent");

    bool triggered = false;

    // If ignore_rules is set, always allow the message to be sent.
    if (message_config_.ignoreRules){
        triggered = true;
        spdlog::debug("[MessageSender::shouldSendMessage] ignoreRules is set");
    }
    else{
        if (current_station_info.available && station_info_.stationType != 15){
            const double distance = haversine(current_station_info.latitude, current_station_info.longitude, last_message.latitude, last_message.longitude);
            const double heading_diff = std::abs(current_station_info.heading - last_message.heading);
            const double speed_diff = std::abs(current_station_info.speed - last_message.speed);

            spdlog::debug("[MessageSender::shouldSendMessage] Last coordinates: {}, {}", last_message.latitude, last_message.longitude);
            spdlog::debug("[MessageSender::shouldSendMessage] Now coordinates: {}, {}", current_station_info.latitude, current_station_info.longitude);
            spdlog::debug("[MessageSender::shouldSendMessage] Distance: {}, Heading diff: {}, Speed diff: {}", distance, heading_diff, speed_diff);
            if ((time_now - last_message.time > MAX_TIME_PERIOD_MS) || (distance > MIN_DISTANCE_M) || (heading_diff > MIN_HEADING_CHANGE_DEG) || (speed_diff > MIN_SPEED_CHANGE_MPS)){
                spdlog::debug("[MessageSender::shouldSendMessage] Message triggering criteria met");
                // If at least of the message triggering criteria have been met (i.e., significant change
                // in time, distance, heading, or speed), triggered is set to true
                triggered = true;
            }
            else{
                spdlog::debug("[MessageSender::shouldSendMessage] No message triggering criteria met");
            }


        }else{
            // Probably received a RSU message, only check time difference
            if (time_now - last_message.time >= 500)
            {
                triggered = true;
                spdlog::debug("[MessageSender::shouldSendMessage] Station dynamics info not available or is RSU, sending message based on time only");}
        }
    }

    return triggered;
}

unsigned int MessageSender::calculateGenerationDeltaTime(unsigned long int time_now)
{
    // Define the epoch for 2004-01-01T00:00:00.000Z in milliseconds since UNIX epoch
    unsigned long int epoch_2004_ms = 1072915200000;

    // Calculate now timestamp since 2004-01-01T00:00:00:000Z
    unsigned long int timestamp_its = time_now - epoch_2004_ms;

    // Calculate generationDeltaTime
    unsigned int generationDeltaTime = static_cast<unsigned int>(timestamp_its % 65536);

    return generationDeltaTime;
}

double MessageSender::toRadians(double degree) {
    return degree * M_PI / 180.0;
}


double MessageSender::haversine(double lat1, double lon1, double lat2, double lon2) {
    // Convert coordinates to radians
    lat1 = toRadians(lat1);
    lon1 = toRadians(lon1);
    lat2 = toRadians(lat2);
    lon2 = toRadians(lon2);

    // Differences
    double dLat = lat2 - lat1;
    double dLon = lon2 - lon1;

    // Haversine formula
    double a = pow(sin(dLat / 2), 2) +
               cos(lat1) * cos(lat2) * pow(sin(dLon / 2), 2);

    double c = 2 * atan2(sqrt(a), sqrt(1 - a));

    // Distance in meters
    return EARTH_RADIUS_M * c;
}

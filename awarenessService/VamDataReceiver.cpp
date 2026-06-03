#include "VamDataReceiver.h"


VamDataReceiver::VamDataReceiver(std::shared_ptr<SharedMessageData> vam_shared_data,
                                 std::shared_ptr<std::mutex> data_mutex,
                                 data_mqtt_server mqtt_data,
                                 StationInfo station_info,
                                 VruCharacteristics vru_characteristics,
                                 bool performanceLogs,
                                 std::atomic<bool> *shutdown_flag)
    : dataReceiverCommon(vam_shared_data, data_mutex, station_info, "VAM"),
      vam_shared_data_(vam_shared_data),
      mqtt_data_(mqtt_data),
      vamInfo_mutex_(data_mutex),
      vru_characteristics_(vru_characteristics),
      performanceLogs_(performanceLogs),
      shutdown_flag_(shutdown_flag),
      mqtt_server_(mqtt_data, [this](const std::string &topic, const std::string &msg)
                   { this->onMessage(topic, msg); }) // only needs to subscribe
{
     // File logger
    if (!std::filesystem::exists("/logs")) {
        std::filesystem::create_directory("/logs");
    } else if (std::filesystem::exists("/logs/VamRcv.csv")) {
        std::filesystem::remove("/logs/VamRcv.csv");
    }
    if(performanceLogs_) {
        receiver_file_logger_ = spdlog::basic_logger_mt("sender_logger_vams", "/logs/VamRcv.csv");
        receiver_file_logger_->set_pattern("%v");
    }

    create_basic_vam_struct(); // Initialize the pre-filled CAM
}

void VamDataReceiver::run()
{
    
    spdlog::info("[VamDataReceiver] VAM Data Receiver is running");
    while (!shutdown_flag_->load() && !mqtt_server_.is_connected())
    {
        // spdlog::debug("Waiting for MQTT connection...");
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    while (!shutdown_flag_->load())
    {
        checkUpdateParameters();
        std::this_thread::sleep_for(std::chrono::milliseconds(UPDATE_VALUE_TIMEOUT_MS));
    }
    spdlog::info("[VamDataReceiver] Shutting down VAM Data Receiver");
}

void VamDataReceiver::onMessage(const std::string &topic, const std::string &msg)
{
    auto start = std::chrono::steady_clock::now();

    spdlog::debug("[VamDataReceiver::onMessage] Received message on topic: {}, Message: {}", topic, msg);

    update_Vam_Struct(msg);

    if (performanceLogs_) {
        auto end = std::chrono::steady_clock::now();
        double duration = std::chrono::duration<double, std::nano>(end - start).count();
        receiver_file_logger_->info("VamOnMessage (ns),{}", duration);
    }
}

void VamDataReceiver::checkUpdateParameters()
{
    auto start = std::chrono::steady_clock::now();

    unsigned int time_now = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count() - 1072915200000;
    std::unique_lock<std::mutex> lock(*vamInfo_mutex_);

    // Basic container
    expireStaleBasicContainerValues(time_now);

    for (auto entry = changed_values_ts_.begin(); entry != changed_values_ts_.end();)
    {
        spdlog::debug("[VamDataReceiver::checkUpdateParameters] {} updated at timestamp {}, current time is {}", entry->first, entry->second, time_now);
        if (time_now - entry->second <= UPDATE_VALUE_TIMEOUT_MS) {
            ++entry;
            continue;
        }

        const std::string expired_field = entry->first;
        const auto spec = vam_field_specs_.find(expired_field);
        entry = changed_values_ts_.erase(entry);

        if (spec == vam_field_specs_.end()) {
            continue;
        }

        if (spec->second.presence == MessageFieldPresence::Optional) {
            removeVamFieldGroup(expired_field, spec->second.container);
            spdlog::debug("[VamDataReceiver::checkUpdateParameters] {} will be removed", expired_field);
        } else {
            setMandatoryVamFieldUnavailable(expired_field, spec->second);
            spdlog::debug("[VamDataReceiver::checkUpdateParameters] {} will be set as unavailable", expired_field);
        }
    }

    updateVamContainerAvailabilityStatuses();

    lock.unlock();
    spdlog::debug("[VamDataReceiver::checkUpdateParameters] Updated the unavailable values");
    spdlog::debug("[VamDataReceiver::checkUpdateParameters] Released shared data lock");
    auto end = std::chrono::steady_clock::now();
    if (performanceLogs_) {
        double duration = std::chrono::duration<double, std::nano>(end - start).count();
        receiver_file_logger_->info("VamCheckUpdate (ns),{}", duration);
    }
}

// ########## Container Creation Methods ##########
void VamDataReceiver::create_basic_vam_struct()
{
    auto start = std::chrono::steady_clock::now();

    // Basic Container
    dataReceiverCommon::create_basic_container();

    // High Frequency Container
    create_high_frequency_container();

    // Low Frequency Container
    create_low_frequency_container();

    auto end = std::chrono::steady_clock::now();
    if (performanceLogs_) {
        double duration = std::chrono::duration<double, std::nano>(end - start).count();
        receiver_file_logger_->info("BaseVamCreation (ns),{}", duration);
    }
}

void VamDataReceiver::create_high_frequency_container()
{
    spdlog::info("[VamDataReceiver::create_high_frequency_container] Creating VAM high frequency container");

    vam_shared_data_->containers["vruHighFrequencyContainer"].SetObject();
    rapidjson::MemoryPoolAllocator<>& allocator = vam_shared_data_->containers["vruHighFrequencyContainer"].GetAllocator();

    // *** Basic Vehicle Container High Frequency ***

    // Heading
    rapidjson::Value headingVal(rapidjson::kObjectType);
    headingVal.AddMember("headingValue", vam_field_specs_.at("headingValue").unavailable, allocator);
    headingVal.AddMember("headingConfidence", vam_field_specs_.at("headingConfidence").unavailable, allocator);

    vam_shared_data_->containers["vruHighFrequencyContainer"].AddMember("heading", headingVal, allocator);


    // Speed
    rapidjson::Value speedVal(rapidjson::kObjectType);
    speedVal.AddMember("speedValue", vam_field_specs_.at("speedValue").unavailable, allocator);
    speedVal.AddMember("speedConfidence", vam_field_specs_.at("speedConfidence").unavailable, allocator);
    vam_shared_data_->containers["vruHighFrequencyContainer"].AddMember("speed", speedVal, allocator);

    // Longitudinal Acceleration
    rapidjson::Value longitudinalAcceleration(rapidjson::kObjectType);
    longitudinalAcceleration.AddMember("longitudinalAccelerationValue", vam_field_specs_.at("longitudinalAcceleration.value").unavailable, allocator);
    longitudinalAcceleration.AddMember("longitudinalAccelerationConfidence", vam_field_specs_.at("longitudinalAcceleration.confidence").unavailable, allocator);
    vam_shared_data_->containers["vruHighFrequencyContainer"].AddMember("longitudinalAcceleration", longitudinalAcceleration, allocator);

}
    
// Create the LowFrequencyContainer VAM Container
void VamDataReceiver::create_low_frequency_container()
{
    spdlog::info("[VamDataReceiver::create_low_frequency_container] Creating VAM low frequency container");

    vam_shared_data_->containers["vruLowFrequencyContainer"].SetObject();
    rapidjson::MemoryPoolAllocator<>& allocator = vam_shared_data_->containers["vruLowFrequencyContainer"].GetAllocator();

    //  Low Frequency
    rapidjson::Value profileAndSubprofile(rapidjson::kObjectType);
    const char* profile_key;
    switch (static_cast<VruProfile>(vru_characteristics_.profile)) {
        case VruProfile::pedestrian:     profile_key = "pedestrian";   break;
        case VruProfile::bicyclist:      profile_key = "bicyclist";      break;
        case VruProfile::motorcylist:    profile_key = "motorcylist"; break;
        case VruProfile::animal:         profile_key = "animal";       break;
        default:                         profile_key = "pedestrian";   break;
    }

    profileAndSubprofile.AddMember(
        rapidjson::StringRef(profile_key),
        vru_characteristics_.subprofile,
        allocator);
    // Add basicVehicleContainerLowFrequency to vruLowFrequencyContainer
    vam_shared_data_->containers["vruLowFrequencyContainer"].AddMember("profileAndSubprofile", profileAndSubprofile, allocator);

}

// ########## Update Methods ##########

void VamDataReceiver::update_Vam_Struct(const std::string &msg)
{
    auto start = std::chrono::steady_clock::now();
    spdlog::debug("[VamDataReceiver::update_Vam_Struct] Updating CAM structure");

    // * Parse Received JSON : {value1: sadasd, value2:asdasda}
    rapidjson::Document receivedJson;
    receivedJson.Parse(msg.c_str());

    if (receivedJson.HasParseError())
    {
        spdlog::error("[VamDataReceiver::update_Vam_Struct] Error parsing JSON: {}", msg);
        return;
    }

    unsigned int time_now = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count() - 1072915200000;

    std::unique_lock<std::mutex> lock(*vamInfo_mutex_);

    // * Update the VAM structure based on the received JSON
    dataReceiverCommon::update_basic_container(&receivedJson, time_now);

    if (receivedJson.MemberCount() > 0){
        update_high_frequency_container(&receivedJson, time_now);

        if (receivedJson.MemberCount() > 0){
            update_low_frequency_container(&receivedJson, time_now);
        }
    }

    updateVamContainerAvailabilityStatuses();

    lock.unlock();
    auto end = std::chrono::steady_clock::now();
    if (performanceLogs_) {
        auto duration = std::chrono::duration<double, std::nano>(end -start).count();
        receiver_file_logger_->info("VamUpdate (ns),{}", duration);
    }
}



void VamDataReceiver::update_high_frequency_container(rapidjson::Document *receivedJson, unsigned int timestamp)
{
    spdlog::debug("[VamDataReceiver::update_high_frequency_container] Updating High Frequency Container");

    auto& high_frequency_container = vam_shared_data_->containers["vruHighFrequencyContainer"];
    auto& allocator = high_frequency_container.GetAllocator();

    // Update the high frequency container based on the received JSON
    // * Heading
    if (receivedJson->HasMember("headingValue") && validateVamField(*receivedJson, "headingValue", "headingValue"))
    {
        const bool value_available = isVamFieldValueAvailable(*receivedJson, "headingValue", "headingValue");
        high_frequency_container["heading"]["headingValue"].SetFloat((*receivedJson)["headingValue"].GetFloat());
        markVamFieldUpdated("headingValue", timestamp, value_available);
        receivedJson->RemoveMember("headingValue");
    }
    if (receivedJson->HasMember("headingConfidence") && validateVamField(*receivedJson, "headingConfidence", "headingConfidence"))
    {
        const bool value_available = isVamFieldValueAvailable(*receivedJson, "headingConfidence", "headingConfidence");
        high_frequency_container["heading"]["headingConfidence"].SetFloat((*receivedJson)["headingConfidence"].GetFloat());
        markVamFieldUpdated("headingConfidence", timestamp, value_available);
        receivedJson->RemoveMember("headingConfidence");
    }

    // * Speed
    if (receivedJson->HasMember("speedValue") && validateVamField(*receivedJson, "speedValue", "speedValue"))
    {
        const bool value_available = isVamFieldValueAvailable(*receivedJson, "speedValue", "speedValue");
        high_frequency_container["speed"]["speedValue"].SetFloat((*receivedJson)["speedValue"].GetFloat());
        markVamFieldUpdated("speedValue", timestamp, value_available);
        receivedJson->RemoveMember("speedValue");
    }
    if (receivedJson->HasMember("speedConfidence") && validateVamField(*receivedJson, "speedConfidence", "speedConfidence"))
    {
        const bool value_available = isVamFieldValueAvailable(*receivedJson, "speedConfidence", "speedConfidence");
        high_frequency_container["speed"]["speedConfidence"].SetFloat((*receivedJson)["speedConfidence"].GetFloat());
        markVamFieldUpdated("speedConfidence", timestamp, value_available);
        receivedJson->RemoveMember("speedConfidence");
    }

    // Longitudinal Acceleration
    if (receivedJson->HasMember("longitudinalAcceleration"))
    {
        if (!(*receivedJson)["longitudinalAcceleration"].IsObject()) {
            spdlog::warn("[VamDataReceiver::update_high_frequency_container] Ignoring 'longitudinalAcceleration': expected object value");
            receivedJson->RemoveMember("longitudinalAcceleration");
        }
        else {
            auto& acceleration = (*receivedJson)["longitudinalAcceleration"];
            bool value_available = false;
            bool confidence_available = false;
            bool has_valid_member = false;

            if (acceleration.HasMember("value") && validateVamField(acceleration, "value", "longitudinalAcceleration.value")) {
                value_available = isVamFieldValueAvailable(acceleration, "value", "longitudinalAcceleration.value");
                high_frequency_container["longitudinalAcceleration"]["longitudinalAccelerationValue"].SetFloat(acceleration["value"].GetFloat());
                has_valid_member = true;
            }
            if (acceleration.HasMember("confidence") && validateVamField(acceleration, "confidence", "longitudinalAcceleration.confidence")) {
                confidence_available = isVamFieldValueAvailable(acceleration, "confidence", "longitudinalAcceleration.confidence");
                high_frequency_container["longitudinalAcceleration"]["longitudinalAccelerationConfidence"].SetFloat(acceleration["confidence"].GetFloat());
                has_valid_member = true;
            }

            if (has_valid_member) {
                markVamFieldUpdated("longitudinalAcceleration", timestamp, value_available || confidence_available);
            }
            receivedJson->RemoveMember("longitudinalAcceleration");
        }
    }

    // * Curvature
    if (receivedJson->HasMember("curvature") && (*receivedJson)["curvature"].IsObject())
    {
        auto& curvature_json = (*receivedJson)["curvature"];
        bool value_available = false;
        bool confidence_available = false;
        bool has_valid_member = false;

        if (curvature_json.HasMember("value") && validateVamField(curvature_json, "value", "curvature.value")) {
            value_available = isVamFieldValueAvailable(curvature_json, "value", "curvature.value");
            has_valid_member = true;
        }
        if (curvature_json.HasMember("confidence") && validateVamField(curvature_json, "confidence", "curvature.confidence")) {
            confidence_available = isVamFieldValueAvailable(curvature_json, "confidence", "curvature.confidence");
            has_valid_member = true;
        }
        if (has_valid_member) {
            if (!high_frequency_container.HasMember("curvature")) {
                rapidjson::Value curvature(rapidjson::kObjectType);
                curvature.AddMember("curvatureValue", vam_field_specs_.at("curvature.value").unavailable, allocator);
                curvature.AddMember("curvatureConfidence", static_cast<int>(vam_field_specs_.at("curvature.confidence").min), allocator);
                high_frequency_container.AddMember("curvature", curvature, allocator);
            }
            if (curvature_json.HasMember("value")) {
                high_frequency_container["curvature"]["curvatureValue"].SetFloat(curvature_json["value"].GetFloat());
            }
            if (curvature_json.HasMember("confidence")) {
                high_frequency_container["curvature"]["curvatureConfidence"].SetInt(curvature_json["confidence"].GetInt());
            }
            markVamFieldUpdated("curvature", timestamp, value_available || confidence_available);
        }
        receivedJson->RemoveMember("curvature");
    }

    if (receivedJson->HasMember("curvatureCalculationMode") && validateVamField(*receivedJson, "curvatureCalculationMode", "curvatureCalculationMode"))
    {
        if (high_frequency_container.HasMember("curvatureCalculationMode")) {
            high_frequency_container["curvatureCalculationMode"].SetInt((*receivedJson)["curvatureCalculationMode"].GetInt());
        } else {
            high_frequency_container.AddMember("curvatureCalculationMode", (*receivedJson)["curvatureCalculationMode"].GetInt(), allocator);
        }
        markVamFieldUpdated("curvatureCalculationMode", timestamp);
        receivedJson->RemoveMember("curvatureCalculationMode");
    }

    if (receivedJson->HasMember("orientation") && (*receivedJson)["orientation"].IsObject())
    {
        auto& orientation_json = (*receivedJson)["orientation"];
        bool value_available = false;
        bool confidence_available = false;
        bool has_valid_member = false;

        if (orientation_json.HasMember("value") && validateVamField(orientation_json, "value", "orientation.value")) {
            value_available = isVamFieldValueAvailable(orientation_json, "value", "orientation.value");
            has_valid_member = true;
        }
        if (orientation_json.HasMember("confidence") && validateVamField(orientation_json, "confidence", "orientation.confidence")) {
            confidence_available = isVamFieldValueAvailable(orientation_json, "confidence", "orientation.confidence");
            has_valid_member = true;
        }
        if (has_valid_member) {
            if (!high_frequency_container.HasMember("orientation")) {
                rapidjson::Value orientation(rapidjson::kObjectType);
                orientation.AddMember("headingValue", vam_field_specs_.at("orientation.value").unavailable, allocator);
                orientation.AddMember("headingConfidence", vam_field_specs_.at("orientation.confidence").unavailable, allocator);
                high_frequency_container.AddMember("orientation", orientation, allocator);
            }
            if (orientation_json.HasMember("value")) {
                high_frequency_container["orientation"]["headingValue"].SetFloat(orientation_json["value"].GetFloat());
            }
            if (orientation_json.HasMember("confidence")) {
                high_frequency_container["orientation"]["headingConfidence"].SetFloat(orientation_json["confidence"].GetFloat());
            }
            markVamFieldUpdated("orientation", timestamp, value_available || confidence_available);
        }
        receivedJson->RemoveMember("orientation");
    }

    if (receivedJson->HasMember("yawRate") && (*receivedJson)["yawRate"].IsObject())
    {
        auto& yaw_rate_json = (*receivedJson)["yawRate"];
        bool value_available = false;
        bool confidence_available = false;
        bool has_valid_member = false;

        if (yaw_rate_json.HasMember("value") && validateVamField(yaw_rate_json, "value", "yawRate.value")) {
            value_available = isVamFieldValueAvailable(yaw_rate_json, "value", "yawRate.value");
            has_valid_member = true;
        }
        if (yaw_rate_json.HasMember("confidence") && validateVamField(yaw_rate_json, "confidence", "yawRate.confidence")) {
            confidence_available = isVamFieldValueAvailable(yaw_rate_json, "confidence", "yawRate.confidence");
            has_valid_member = true;
        }
        if (has_valid_member) {
            if (!high_frequency_container.HasMember("yawRate")) {
                rapidjson::Value yawRate(rapidjson::kObjectType);
                yawRate.AddMember("yawRateValue", vam_field_specs_.at("yawRate.value").unavailable, allocator);
                yawRate.AddMember("yawRateConfidence", static_cast<int>(vam_field_specs_.at("yawRate.confidence").min), allocator);
                high_frequency_container.AddMember("yawRate", yawRate, allocator);
            }
            if (yaw_rate_json.HasMember("value")) {
                high_frequency_container["yawRate"]["yawRateValue"].SetFloat(yaw_rate_json["value"].GetFloat());
            }
            if (yaw_rate_json.HasMember("confidence")) {
                high_frequency_container["yawRate"]["yawRateConfidence"].SetInt(yaw_rate_json["confidence"].GetInt());
            }
            markVamFieldUpdated("yawRate", timestamp, value_available || confidence_available);
        }
        receivedJson->RemoveMember("yawRate");
    }

    if (receivedJson->HasMember("lateralAcceleration") && (*receivedJson)["lateralAcceleration"].IsObject())
    {
        auto& acceleration_json = (*receivedJson)["lateralAcceleration"];
        bool value_available = false;
        bool confidence_available = false;
        bool has_valid_member = false;

        if (acceleration_json.HasMember("value") && validateVamField(acceleration_json, "value", "lateralAcceleration.value")) {
            value_available = isVamFieldValueAvailable(acceleration_json, "value", "lateralAcceleration.value");
            has_valid_member = true;
        }
        if (acceleration_json.HasMember("confidence") && validateVamField(acceleration_json, "confidence", "lateralAcceleration.confidence")) {
            confidence_available = isVamFieldValueAvailable(acceleration_json, "confidence", "lateralAcceleration.confidence");
            has_valid_member = true;
        }
        if (has_valid_member) {
            if (!high_frequency_container.HasMember("lateralAcceleration")) {
                rapidjson::Value lateralAcceleration(rapidjson::kObjectType);
                lateralAcceleration.AddMember("lateralAccelerationValue", vam_field_specs_.at("lateralAcceleration.value").unavailable, allocator);
                lateralAcceleration.AddMember("lateralAccelerationConfidence", vam_field_specs_.at("lateralAcceleration.confidence").unavailable, allocator);
                high_frequency_container.AddMember("lateralAcceleration", lateralAcceleration, allocator);
            }
            if (acceleration_json.HasMember("value")) {
                high_frequency_container["lateralAcceleration"]["lateralAccelerationValue"].SetFloat(acceleration_json["value"].GetFloat());
            }
            if (acceleration_json.HasMember("confidence")) {
                high_frequency_container["lateralAcceleration"]["lateralAccelerationConfidence"].SetFloat(acceleration_json["confidence"].GetFloat());
            }
            markVamFieldUpdated("lateralAcceleration", timestamp, value_available || confidence_available);
        }
        receivedJson->RemoveMember("lateralAcceleration");
    }

    if (receivedJson->HasMember("verticalAcceleration") && (*receivedJson)["verticalAcceleration"].IsObject())
    {
        auto& acceleration_json = (*receivedJson)["verticalAcceleration"];
        bool value_available = false;
        bool confidence_available = false;
        bool has_valid_member = false;

        if (acceleration_json.HasMember("value") && validateVamField(acceleration_json, "value", "verticalAcceleration.value")) {
            value_available = isVamFieldValueAvailable(acceleration_json, "value", "verticalAcceleration.value");
            has_valid_member = true;
        }
        if (acceleration_json.HasMember("confidence") && validateVamField(acceleration_json, "confidence", "verticalAcceleration.confidence")) {
            confidence_available = isVamFieldValueAvailable(acceleration_json, "confidence", "verticalAcceleration.confidence");
            has_valid_member = true;
        }
        if (has_valid_member) {
            if (!high_frequency_container.HasMember("verticalAcceleration")) {
                rapidjson::Value verticalAcceleration(rapidjson::kObjectType);
                verticalAcceleration.AddMember("verticalAccelerationValue", vam_field_specs_.at("verticalAcceleration.value").unavailable, allocator);
                verticalAcceleration.AddMember("verticalAccelerationConfidence", vam_field_specs_.at("verticalAcceleration.confidence").unavailable, allocator);
                high_frequency_container.AddMember("verticalAcceleration", verticalAcceleration, allocator);
            }
            if (acceleration_json.HasMember("value")) {
                high_frequency_container["verticalAcceleration"]["verticalAccelerationValue"].SetFloat(acceleration_json["value"].GetFloat());
            }
            if (acceleration_json.HasMember("confidence")) {
                high_frequency_container["verticalAcceleration"]["verticalAccelerationConfidence"].SetFloat(acceleration_json["confidence"].GetFloat());
            }
            markVamFieldUpdated("verticalAcceleration", timestamp, value_available || confidence_available);
        }
        receivedJson->RemoveMember("verticalAcceleration");
    }

    const char *lane_position_key = receivedJson->HasMember("vruLanePosition") ? "vruLanePosition" : "lanePosition";
    if (receivedJson->HasMember(lane_position_key) && validateVamField(*receivedJson, lane_position_key, "vruLanePosition"))
    {
        if (!high_frequency_container.HasMember("vruLanePosition")) {
            rapidjson::Value vruLanePosition(rapidjson::kObjectType);
            high_frequency_container.AddMember("vruLanePosition", vruLanePosition, allocator);
        }
        if (high_frequency_container["vruLanePosition"].HasMember("trafficLanePosition")) {
            high_frequency_container["vruLanePosition"]["trafficLanePosition"].SetInt((*receivedJson)[lane_position_key].GetInt());
        } else {
            high_frequency_container["vruLanePosition"].AddMember("trafficLanePosition", (*receivedJson)[lane_position_key].GetInt(), allocator);
        }
        markVamFieldUpdated("vruLanePosition", timestamp);
        receivedJson->RemoveMember(lane_position_key);
    }

    if (receivedJson->HasMember("rollAngle") && (*receivedJson)["rollAngle"].IsObject())
    {
        auto& roll_angle_json = (*receivedJson)["rollAngle"];
        bool value_available = false;
        bool confidence_available = false;
        bool has_valid_member = false;

        if (roll_angle_json.HasMember("value") && validateVamField(roll_angle_json, "value", "rollAngle.value")) {
            value_available = isVamFieldValueAvailable(roll_angle_json, "value", "rollAngle.value");
            has_valid_member = true;
        }
        if (roll_angle_json.HasMember("confidence") && validateVamField(roll_angle_json, "confidence", "rollAngle.confidence")) {
            confidence_available = isVamFieldValueAvailable(roll_angle_json, "confidence", "rollAngle.confidence");
            has_valid_member = true;
        }
        if (has_valid_member) {
            if (!high_frequency_container.HasMember("rollAngle")) {
                rapidjson::Value rollAngle(rapidjson::kObjectType);
                rollAngle.AddMember("CartesianAngleValue", vam_field_specs_.at("rollAngle.value").unavailable, allocator);
                rollAngle.AddMember("headingConfidence", vam_field_specs_.at("rollAngle.confidence").unavailable, allocator);
                high_frequency_container.AddMember("rollAngle", rollAngle, allocator);
            }
            if (roll_angle_json.HasMember("value")) {
                high_frequency_container["rollAngle"]["CartesianAngleValue"].SetFloat(roll_angle_json["value"].GetFloat());
            }
            if (roll_angle_json.HasMember("confidence")) {
                high_frequency_container["rollAngle"]["headingConfidence"].SetFloat(roll_angle_json["confidence"].GetFloat());
            }
            markVamFieldUpdated("rollAngle", timestamp, value_available || confidence_available);
        }
        receivedJson->RemoveMember("rollAngle");
    }

    if (receivedJson->HasMember("environment") && validateVamField(*receivedJson, "environment", "environment"))
    {
        if (high_frequency_container.HasMember("environment")) {
            high_frequency_container["environment"].SetInt((*receivedJson)["environment"].GetInt());
        } else {
            high_frequency_container.AddMember("environment", (*receivedJson)["environment"].GetInt(), allocator);
        }
        markVamFieldUpdated("environment", timestamp);
        receivedJson->RemoveMember("environment");
    }

    if (receivedJson->HasMember("movementControl") && validateVamField(*receivedJson, "movementControl", "movementControl"))
    {
        if (high_frequency_container.HasMember("movementControl")) {
            high_frequency_container["movementControl"].SetInt((*receivedJson)["movementControl"].GetInt());
        } else {
            high_frequency_container.AddMember("movementControl", (*receivedJson)["movementControl"].GetInt(), allocator);
        }
        markVamFieldUpdated("movementControl", timestamp);
        receivedJson->RemoveMember("movementControl");
    }

    if (receivedJson->HasMember("deviceUsage") && validateVamField(*receivedJson, "deviceUsage", "deviceUsage"))
    {
        if (high_frequency_container.HasMember("deviceUsage")) {
            high_frequency_container["deviceUsage"].SetInt((*receivedJson)["deviceUsage"].GetInt());
        } else {
            high_frequency_container.AddMember("deviceUsage", (*receivedJson)["deviceUsage"].GetInt(), allocator);
        }
        markVamFieldUpdated("deviceUsage", timestamp);
        receivedJson->RemoveMember("deviceUsage");
    }
}

void VamDataReceiver::update_low_frequency_container(rapidjson::Document *receivedJson, unsigned int timestamp)
{

    spdlog::debug("[VamDataReceiver::update_low_frequency_container] Updating low frequency container for VAM");
    auto& low_frequency_container = vam_shared_data_->containers["vruLowFrequencyContainer"];
    auto& allocator = low_frequency_container.GetAllocator();

    if(receivedJson->HasMember("sizeClass") && validateVamField(*receivedJson, "sizeClass", "sizeClass"))
    {
        if(low_frequency_container.HasMember("sizeClass")) {
            low_frequency_container["sizeClass"].SetInt((*receivedJson)["sizeClass"].GetInt());
        } else {
            low_frequency_container.AddMember("sizeClass", (*receivedJson)["sizeClass"].GetInt(), allocator);
        }
        markVamFieldUpdated("sizeClass", timestamp);
        receivedJson->RemoveMember("sizeClass");
    }

    if(receivedJson->HasMember("exteriorLights"))
    {
        auto& exterior_lights_json = (*receivedJson)["exteriorLights"];
        if (!exterior_lights_json.IsObject() ||
            !exterior_lights_json.HasMember("vehicular") ||
            !exterior_lights_json["vehicular"].IsObject() ||
            !exterior_lights_json.HasMember("vruSpecific") ||
            !exterior_lights_json["vruSpecific"].IsObject()) {
            receivedJson->RemoveMember("exteriorLights");
            return;
        }

        auto& vehicular_json = exterior_lights_json["vehicular"];
        auto& vru_specific_json = exterior_lights_json["vruSpecific"];
        const char *vehicular_fields[] = {
            "lowBeamHeadlightsOn",
            "highBeamHeadlightsOn",
            "leftTurnSignalOn",
            "rightTurnSignalOn",
            "daytimeRunningLightsOn",
            "reverseLightOn",
            "fogLightOn",
            "parkingLightsOn"
        };
        const char *vru_specific_fields[] = {
            "unavailable",
            "backFlashLight",
            "helmetLight",
            "armLight",
            "legLight",
            "wheelLight"
        };

        bool complete_group = true;
        for (const char *field : vehicular_fields) {
            complete_group = complete_group &&
                             vehicular_json.HasMember(field) &&
                             validateVamField(vehicular_json, field, field);
        }
        for (const char *field : vru_specific_fields) {
            if (!vru_specific_json.HasMember(field)) {
                complete_group = false;
                break;
            }

            if (vru_specific_json[field].IsBool()) {
                continue;
            }

            if (vru_specific_json[field].IsInt() &&
                (vru_specific_json[field].GetInt() == 0 || vru_specific_json[field].GetInt() == 1)) {
                vru_specific_json[field].SetBool(vru_specific_json[field].GetInt() == 1);
                continue;
            }

            complete_group = false;
            break;
        }

        if (!complete_group) {
            receivedJson->RemoveMember("exteriorLights");
            return;
        }

        if(!low_frequency_container.HasMember("exteriorLights"))
        {
            rapidjson::Value exteriorLights(rapidjson::kObjectType);
            rapidjson::Value vehicular(rapidjson::kObjectType);
            rapidjson::Value vruSpecific(rapidjson::kObjectType);
            vehicular.AddMember("lowBeamHeadlightsOn", false, allocator);
            vehicular.AddMember("highBeamHeadlightsOn", false, allocator);
            vehicular.AddMember("leftTurnSignalOn", false, allocator);
            vehicular.AddMember("rightTurnSignalOn", false, allocator);
            vehicular.AddMember("daytimeRunningLightsOn", false, allocator);
            vehicular.AddMember("reverseLightOn", false, allocator);
            vehicular.AddMember("fogLightOn", false, allocator);
            vehicular.AddMember("parkingLightsOn", false, allocator);
            exteriorLights.AddMember("vehicular", vehicular, allocator);
            vruSpecific.AddMember("unavailable", true, allocator);
            vruSpecific.AddMember("backFlashLight", false, allocator);
            vruSpecific.AddMember("helmetLight", false, allocator);
            vruSpecific.AddMember("armLight", false, allocator);
            vruSpecific.AddMember("legLight", false, allocator);
            vruSpecific.AddMember("wheelLight", false, allocator);
            exteriorLights.AddMember("vruSpecific", vruSpecific, allocator);
            low_frequency_container.AddMember("exteriorLights", exteriorLights, allocator);
        }

        auto& vehicular_container = low_frequency_container["exteriorLights"]["vehicular"];
        auto& vru_specific_container = low_frequency_container["exteriorLights"]["vruSpecific"];
        for (const char *field : vehicular_fields) {
            vehicular_container[field].SetBool(vehicular_json[field].GetBool());
        }
        for (const char *field : vru_specific_fields) {
            vru_specific_container[field].SetBool(vru_specific_json[field].GetBool());
        }

        markVamFieldUpdated("exteriorLights", timestamp);
        receivedJson->RemoveMember("exteriorLights");
    }
}


void VamDataReceiver::removeVamFieldGroup(const std::string &field, VamFieldContainer container)
{
    rapidjson::Document *target_container = nullptr;

    switch (container) {
        case VamFieldContainer::VruHighFrequency:
            target_container = &vam_shared_data_->containers["vruHighFrequencyContainer"];
            break;

        case VamFieldContainer::VruLowFrequency:
            target_container = &vam_shared_data_->containers["vruLowFrequencyContainer"];
            break;

        default:
            return;
    }

    if (target_container->IsObject() && target_container->HasMember(field.c_str())) {
        target_container->RemoveMember(field.c_str());
    }
}

void VamDataReceiver::setMandatoryVamFieldUnavailable(const std::string &field, const VamFieldSpec &spec)
{
    if (spec.container != VamFieldContainer::VruHighFrequency) {
        return;
    }

    auto& high_frequency_container = vam_shared_data_->containers["vruHighFrequencyContainer"];

    if (field == "longitudinalAcceleration") {
        high_frequency_container["longitudinalAcceleration"]["longitudinalAccelerationValue"].SetFloat(
            vam_field_specs_.at("longitudinalAcceleration.value").unavailable);
        high_frequency_container["longitudinalAcceleration"]["longitudinalAccelerationConfidence"].SetFloat(
            vam_field_specs_.at("longitudinalAcceleration.confidence").unavailable);
    } else if (!spec.has_unavailable) {
        return;
    } else if (field == "headingValue") {
        high_frequency_container["heading"]["headingValue"].SetFloat(spec.unavailable);
    } else if (field == "headingConfidence") {
        high_frequency_container["heading"]["headingConfidence"].SetFloat(spec.unavailable);
    } else if (field == "speedValue") {
        high_frequency_container["speed"]["speedValue"].SetFloat(spec.unavailable);
    } else if (field == "speedConfidence") {
        high_frequency_container["speed"]["speedConfidence"].SetFloat(spec.unavailable);
    }
}

bool VamDataReceiver::validateVamField(rapidjson::Value &container, const std::string &field, const std::string &spec_key)
{
    if (!container.IsObject() || !container.HasMember(field.c_str())) {
        return false;
    }

    const auto spec_it = vam_field_specs_.find(spec_key);

    if (spec_it == vam_field_specs_.end()) {
        spdlog::warn("[VamDataReceiver::validateVamField] No validation spec for '{}'", spec_key);
        container.RemoveMember(field.c_str());
        return false;
    }

    const VamFieldSpec &spec = spec_it->second;
    auto& value = container[field.c_str()];

    if (spec.type == MessageValueType::Boolean) {
        if (!value.IsBool()) {
            if (!value.IsInt() || (value.GetInt() != 0 && value.GetInt() != 1)) {
                spdlog::warn("[VamDataReceiver::validateVamField] Ignoring '{}': expected boolean value", spec_key);
                container.RemoveMember(field.c_str());
                return false;
            }
            value.SetBool(value.GetInt() == 1);
        }
        return true;
    }

    if (spec.type == MessageValueType::Integer && !value.IsInt64() && !value.IsUint64()) {
        if (!value.IsNumber()) {
            spdlog::warn("[VamDataReceiver::validateVamField] Ignoring '{}': expected integer value", spec_key);
            container.RemoveMember(field.c_str());
            return false;
        }

        const double original_value = value.GetDouble();
        const auto integer_value = static_cast<int64_t>(original_value);
        spdlog::warn(
            "[VamDataReceiver::validateVamField] Converting '{}' from numeric value {} to integer value {}",
            spec_key, original_value, integer_value);
        value.SetInt64(integer_value);
    }

    if (spec.type == MessageValueType::Number && !value.IsNumber()) {
        spdlog::warn("[VamDataReceiver::validateVamField] Ignoring '{}': expected numeric value", spec_key);
        container.RemoveMember(field.c_str());
        return false;
    }

    const double numeric_value = value.GetDouble();

    if ((!spec.has_unavailable || numeric_value != spec.unavailable) &&
        (numeric_value < spec.min || numeric_value > spec.max)) {
        if (spec.has_unavailable) {
            spdlog::warn(
                "[VamDataReceiver::validateVamField] Ignoring '{}': value {} outside accepted range [{}, {}] and not unavailable value {}",
                spec_key, numeric_value, spec.min, spec.max, spec.unavailable);
        } else {
            spdlog::warn(
                "[VamDataReceiver::validateVamField] Ignoring '{}': value {} outside accepted range [{}, {}]",
                spec_key, numeric_value, spec.min, spec.max);
        }
        container.RemoveMember(field.c_str());
        return false;
    }

    return true;
}

bool VamDataReceiver::isVamFieldValueAvailable(const rapidjson::Value &container, const std::string &field, const std::string &spec_key) const
{
    if (!container.IsObject() || !container.HasMember(field.c_str())) {
        return false;
    }

    return isVamFieldValueAvailable(container[field.c_str()], spec_key);
}

bool VamDataReceiver::isVamFieldValueAvailable(const rapidjson::Value &value, const std::string &spec_key) const
{
    const auto spec = vam_field_specs_.find(spec_key);
    if (spec == vam_field_specs_.end()) {
        return true;
    }

    if (!value.IsNumber()) {
        return true;
    }

    return !(spec->second.has_unavailable && value.GetDouble() == spec->second.unavailable);
}

void VamDataReceiver::markVamFieldUpdated(const std::string &field, unsigned int timestamp, bool value_available)
{
    if (timestamp == 0) {
        changed_values_ts_.erase(field);
        return;
    }

    if (!value_available) {
        changed_values_ts_.erase(field);

        const auto spec = vam_field_specs_.find(field);
        if (spec != vam_field_specs_.end() && spec->second.presence == MessageFieldPresence::Optional) {
            removeVamFieldGroup(field, spec->second.container);
        }
        return;
    }

    auto [entry, inserted] = changed_values_ts_.try_emplace(field, timestamp);
    if (!inserted) {
        if (entry->second == timestamp) {
            return;
        }
        entry->second = timestamp;
    }
}

void VamDataReceiver::updateVamContainerAvailabilityStatuses()
{
    bool high_frequency_available = false;
    bool low_frequency_available = false;

    for (const auto &entry : changed_values_ts_) {
        const auto spec = vam_field_specs_.find(entry.first);
        if (spec == vam_field_specs_.end()) {
            continue;
        }

        switch (spec->second.container) {
            case VamFieldContainer::VruHighFrequency:
                high_frequency_available = true;
                break;

            case VamFieldContainer::VruLowFrequency:
                low_frequency_available = true;
                break;

            default:
                break;
        }

        if (high_frequency_available && low_frequency_available) {
            break;
        }
    }

    vam_shared_data_->containers_available_status[MessageContainer::HighFrequency] = high_frequency_available;
    vam_shared_data_->containers_available_status[MessageContainer::LowFrequency] = low_frequency_available;
    vam_shared_data_->containers_available_status[MessageContainer::Special] = false;
}

static unsigned int calculateGenerationDeltaTime()
{
    // Define the epoch for 2004-01-01T00:00:00.000Z in milliseconds since UNIX epoch
    unsigned long int epoch_2004_ms = 1072915200000;

    unsigned long int time_now = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();

    // Calculate now timestamp since 2004-01-01T00:00:00:000Z
    unsigned long int timestamp_its = time_now - epoch_2004_ms;

    // Calculate generationDeltaTime
    unsigned int generationDeltaTime = static_cast<unsigned int>(timestamp_its % 65536);

    return generationDeltaTime;
}

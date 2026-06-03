/**
 * @file CamDataReceiver.cpp
 * @brief Implementation of CAM data receiver for ETSI V2X Cooperative Awareness Messages.
 */

#include "CamDataReceiver.h"

CamDataReceiver::CamDataReceiver(std::shared_ptr<SharedMessageData> cam_shared_data,
                                 std::shared_ptr<std::mutex> data_mutex,
                                 data_mqtt_server mqtt_data,
                                 StationInfo station_info,
                                 VehicleCharacteristics vehicle_characteristics,
                                 bool performanceLogs,
                                std::atomic<bool> *shutdown_flag)
    : dataReceiverCommon(cam_shared_data, data_mutex, station_info, "CAM"),
      cam_shared_data_(cam_shared_data),
      camInfo_mutex_(data_mutex),
      mqtt_data_(mqtt_data),
      station_info_(station_info),
      performanceLogs_(performanceLogs),
      vehicle_characteristics_(vehicle_characteristics),
      mqtt_server_(mqtt_data, [this](const std::string &topic, const std::string &msg)
                   { this->onMessage(topic, msg); }), // only needs to subscribe
      shutdown_flag_(shutdown_flag)
{
    spdlog::info("[CamDataReceiver] Initializing CAM Data Receiver");
    // File logger
   if (!std::filesystem::exists("/logs")) {
       std::filesystem::create_directory("/logs");
   } else if (std::filesystem::exists("/logs/CamRcv.csv")) {
       std::filesystem::remove("/logs/CamRcv.csv");
   }
   if(performanceLogs_) {
       receiver_file_logger_ = spdlog::basic_logger_mt("sender_logger_cams", "/logs/CamRcv.csv");
       receiver_file_logger_->set_pattern("%v");
   }

   // Initialize the pre-filled CAM
   create_basic_cam_struct();
}

void CamDataReceiver::run()
{
    spdlog::info("[CamDataReceiver::run] CAM Data Receiver is running");
    while (!shutdown_flag_->load() && !mqtt_server_.is_connected())
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    spdlog::info("[CamDataReceiver::run] MQTT connection established");

    while (!shutdown_flag_->load())
    {
        checkUpdateParameters();
        std::this_thread::sleep_for(std::chrono::milliseconds(UPDATE_VALUE_TIMEOUT_MS));
    }
    spdlog::info("[CamDataReceiver::run] Shutting down CAM Data Receiver");
}

void CamDataReceiver::onMessage(const std::string &topic, const std::string &msg)
{
    auto start = std::chrono::steady_clock::now();

    spdlog::debug("[CamDataReceiver::onMessage] Received message on topic: {}, Message: {}", topic, msg);

    // Update the CAM structure
    update_Cam_Struct(msg);

    auto end = std::chrono::steady_clock::now();
    if (performanceLogs_) {
        auto duration = std::chrono::duration<double, std::nano>(end -start).count();
        receiver_file_logger_->info("CamUpdate (ns),{}", duration);
    }
}

void CamDataReceiver::checkUpdateParameters()
{
    auto start = std::chrono::steady_clock::now();
    unsigned int time_now = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count() - 1072915200000;

    std::unique_lock<std::mutex> lock(*camInfo_mutex_);
    spdlog::debug("[CamDataReceiver::checkUpdateParameters] Acquired shared data lock");

    // Basic container
    expireStaleBasicContainerValues(time_now);

    for (auto entry = changed_values_ts_.begin(); entry != changed_values_ts_.end();)
    {
        spdlog::debug("[CamDataReceiver::checkUpdateParameters] {} updated at timestamp {}, current time is {}", entry->first, entry->second, time_now);

        if (time_now - entry->second <= UPDATE_VALUE_TIMEOUT_MS) {
            ++entry;
            continue;
        }
        const std::string expired_field = entry->first;
        const auto spec = cam_field_specs_.find(expired_field);

        entry = changed_values_ts_.erase(entry);

        if (spec == cam_field_specs_.end()) {
            continue;
        }

        if (spec->second.presence == MessageFieldPresence::Optional) {
            removeCamFieldGroup(expired_field, spec->second.container);
            spdlog::debug("[CamDataReceiver::checkUpdateParameters] {} will be removed", expired_field);

        }
        else {
            setMandatoryCamFieldUnavailable(expired_field, spec->second);
            spdlog::debug("[CamDataReceiver::checkUpdateParameters] {} will be set as unavailable", expired_field);
        }
    }

    updateCamContainerAvailabilityStatuses();

    lock.unlock();
    spdlog::debug("[CamDataReceiver::checkUpdateParameters] Updated the unavailable values");
    spdlog::debug("[CamDataReceiver::checkUpdateParameters] Released shared data lock");

    auto end = std::chrono::steady_clock::now();
    if (performanceLogs_) {
        double duration = std::chrono::duration<double, std::nano>(end - start).count();
        receiver_file_logger_->info("CamCheckUpdate (ns),{}", duration);
    }
}

// ########## Container Creation Methods ##########
void CamDataReceiver::create_basic_cam_struct()
{
    auto start = std::chrono::steady_clock::now();

    // Basic Container
    dataReceiverCommon::create_basic_container();

    // High Frequency Container
    create_high_frequency_container();

    // Low Frequency Container
    create_low_frequency_container();

    // Special Vehicle Container
    create_special_vehicle_container();

    spdlog::info("[CamDataReceiver::create_basic_cam_struct] CAM structure created");

    auto end = std::chrono::steady_clock::now();
    if (performanceLogs_) {
        double duration = std::chrono::duration<double, std::nano>(end - start).count();
        receiver_file_logger_->info("BaseCamCreation (ns),{}", duration);
    }
}

void CamDataReceiver::create_high_frequency_container()
{

    if (station_info_.stationType == 15)
    {
        create_rsu_high_frequency_container();
    }
    else{
        create_basic_vehicle_high_frequency_container();
    }
}

void CamDataReceiver::create_low_frequency_container()
{
    // Only vehicle containers have low frequency data
    if (isVehicleStationType(station_info_.stationType)){
        create_basic_vehicle_low_frequency_container();
    }

}

void CamDataReceiver::create_special_vehicle_container()
{
    cam_shared_data_->containers["specialVehicleContainer"].SetObject();

    switch (vehicle_characteristics_.role)
    {
        case 1:
            create_publicTransportContainer();
            break;

        case 2:
            create_specialTransportContainer();
            break;

        case 3:
            create_dangerousGoodsContainer();
            break;

        case 4:
            create_roadWorksContainer();
            break;

        case 5:
            create_rescueContainer();
            break;

        case 6:
            create_emergencyContainer();
            break;

        case 7:
            create_safetyCarContainer();
            break;

        default:
            break;
    }
}

void CamDataReceiver::create_basic_vehicle_high_frequency_container()
{
    cam_shared_data_->containers["highFrequencyContainer"].SetObject();
    rapidjson::MemoryPoolAllocator<>& allocator = cam_shared_data_->containers["highFrequencyContainer"].GetAllocator();

    // *** Basic Vehicle Container High Frequency ***

    rapidjson::Value basicVehicleContainerHighFrequency(rapidjson::kObjectType);

    // Basic Vehicle Container High Frequency - heading
    rapidjson::Value headingVal(rapidjson::kObjectType);
    headingVal.AddMember("headingValue", unavailableCamInt("headingValue"), allocator);
    headingVal.AddMember("headingConfidence", unavailableCamInt("headingConfidence"), allocator);
    basicVehicleContainerHighFrequency.AddMember("heading", headingVal, allocator);

    // Basic Vehicle Container High Frequency - speed
    rapidjson::Value speed(rapidjson::kObjectType);
    speed.AddMember("speedValue", unavailableCamInt("speedValue"), allocator);
    speed.AddMember("speedConfidence", unavailableCamInt("speedConfidence"), allocator);
    basicVehicleContainerHighFrequency.AddMember("speed", speed, allocator);

    // Basic Vehicle Container High Frequency - drive Direction x
    basicVehicleContainerHighFrequency.AddMember("driveDirection", unavailableCamInt("driveDirection"), allocator);

    // Basic Vehicle Container High Frequency - vehicle Length
    rapidjson::Value vehicleLength(rapidjson::kObjectType);
    vehicleLength.AddMember("vehicleLengthValue", unavailableCamInt("vehicleLengthValue"), allocator);
    vehicleLength.AddMember("vehicleLengthConfidenceIndication", unavailableCamInt("vehicleLengthConfidenceIndication"), allocator);
    basicVehicleContainerHighFrequency.AddMember("vehicleLength", vehicleLength, allocator);

    // Basic Vehicle Container High Frequency - vehicle Width x
    basicVehicleContainerHighFrequency.AddMember("vehicleWidth", unavailableCamInt("vehicleWidth"), allocator);

    // Basic Vehicle Container High Frequency - longitudinal Acceleration
    // This was changed in Release 2
    rapidjson::Value longitudinalAcceleration(rapidjson::kObjectType);
    longitudinalAcceleration.AddMember("value", unavailableCamInt("longitudinalAcceleration.value"), allocator);
    longitudinalAcceleration.AddMember("confidence", unavailableCamInt("longitudinalAcceleration.confidence"), allocator);
    basicVehicleContainerHighFrequency.AddMember("longitudinalAcceleration", longitudinalAcceleration, allocator);

    // Basic Vehicle Container High Frequency - curvature
    rapidjson::Value curvature(rapidjson::kObjectType);
    curvature.AddMember("curvatureValue", unavailableCamInt("curvatureValue"), allocator);
    curvature.AddMember("curvatureConfidence", unavailableCamInt("curvatureConfidence"), allocator);
    basicVehicleContainerHighFrequency.AddMember("curvature", curvature, allocator);

    // Basic Vehicle Container High Frequency - curvature Calculation Mode x
    basicVehicleContainerHighFrequency.AddMember("curvatureCalculationMode", unavailableCamInt("curvatureCalculationMode"), allocator);

    // Basic Vehicle Container High Frequency - yawRate
    rapidjson::Value yawRate(rapidjson::kObjectType);
    yawRate.AddMember("yawRateValue", unavailableCamInt("yawRateValue"), allocator);
    yawRate.AddMember("yawRateConfidence", unavailableCamInt("yawRateConfidence"), allocator);
    basicVehicleContainerHighFrequency.AddMember("yawRate", yawRate, allocator);

    // // Add basicVehicleContainerHighFrequency to highFrequencyContainer
    cam_shared_data_->containers["highFrequencyContainer"].AddMember("basicVehicleContainerHighFrequency", basicVehicleContainerHighFrequency, allocator);


}
// Create the RSUContainerHighFrequency CAM Container
void CamDataReceiver::create_rsu_high_frequency_container()
{
    cam_shared_data_->containers["highFrequencyContainer"].SetObject();
    rapidjson::MemoryPoolAllocator<>& allocator = cam_shared_data_->containers["highFrequencyContainer"].GetAllocator();
    rapidjson::Value RSUContainerHighFrequency(rapidjson::kObjectType);

    cam_shared_data_->containers["highFrequencyContainer"].AddMember("rsuContainerHighFrequency", RSUContainerHighFrequency, allocator);
}

// Create the LowFrequencyContainer CAM Container
void CamDataReceiver::create_basic_vehicle_low_frequency_container()
{
    spdlog::info("[CamDataReceiver::create_basic_vehicle_low_frequency_container] Creating Low Frequency Container");
    cam_shared_data_->containers["lowFrequencyContainer"].SetObject();
    rapidjson::MemoryPoolAllocator<>& allocator = cam_shared_data_->containers["lowFrequencyContainer"].GetAllocator();

    // Basic Vehicle Container Low Frequency
    rapidjson::Value basicVehicleContainerLowFrequency(rapidjson::kObjectType);

    // Basic Vehicle Container Low Frequency - VehicleRole x
    basicVehicleContainerLowFrequency.AddMember("vehicleRole", 0, allocator);

    // Basic Vehicle Container Low Frequency - Exterior Lights x

    rapidjson::Value lights(rapidjson::kObjectType);
    lights.AddMember("lowBeamHeadlightsOn", unavailableCamBool("lowBeamHeadlightsOn"), allocator);
    lights.AddMember("highBeamHeadlightsOn", unavailableCamBool("highBeamHeadlightsOn"), allocator);
    lights.AddMember("leftTurnSignalOn", unavailableCamBool("leftTurnSignalOn"), allocator);
    lights.AddMember("rightTurnSignalOn", unavailableCamBool("rightTurnSignalOn"), allocator);
    lights.AddMember("daytimeRunningLightsOn", unavailableCamBool("daytimeRunningLightsOn"), allocator);
    lights.AddMember("reverseLightOn", unavailableCamBool("reverseLightOn"), allocator);
    lights.AddMember("fogLightOn", unavailableCamBool("fogLightOn"), allocator);
    lights.AddMember("parkingLightsOn", unavailableCamBool("parkingLightsOn"), allocator);
    basicVehicleContainerLowFrequency.AddMember("exteriorLights", lights, allocator);

    // Basic Vehicle Container Low Frequency - pathHistory x
    rapidjson::Value pathHistory(rapidjson::kArrayType);
    pathHistory.SetArray();
    basicVehicleContainerLowFrequency.AddMember("pathHistory", pathHistory, allocator);

    // Add basicVehicleContainerLowFrequency to LowFrequencyContainer
    cam_shared_data_->containers["lowFrequencyContainer"].AddMember("basicVehicleContainerLowFrequency", basicVehicleContainerLowFrequency, allocator);
}

// Create the Special containers
void CamDataReceiver::create_publicTransportContainer()
{
    // Create the Special Vehicle Container
    cam_shared_data_->containers["specialVehicleContainer"].SetObject();

    rapidjson::Value publicTransportContainer(rapidjson::kObjectType);
    rapidjson::MemoryPoolAllocator<>& allocator = cam_shared_data_->containers["specialVehicleContainer"].GetAllocator();

    // publicTransportContainer - embarkationStatus
    publicTransportContainer.AddMember("embarkationStatus", unavailableCamBool("embarkationStatus"), allocator);

    cam_shared_data_->containers["specialVehicleContainer"].AddMember("publicTransportContainer", publicTransportContainer, allocator);
}

void CamDataReceiver::create_specialTransportContainer()
{
    // Create the Special Vehicle Container
    cam_shared_data_->containers["specialVehicleContainer"].SetObject();

    rapidjson::Value specialTransportContainer(rapidjson::kObjectType);
    rapidjson::MemoryPoolAllocator<>& allocator = cam_shared_data_->containers["specialVehicleContainer"].GetAllocator();

    // specialTransportContainer - specialTransportType
    rapidjson::Value specialTransportType(rapidjson::kObjectType);
    specialTransportType.AddMember("heavyLoad", unavailableCamBool("heavyLoad"), allocator);
    specialTransportType.AddMember("excessWidth", unavailableCamBool("excessWidth"), allocator);
    specialTransportType.AddMember("excessLength", unavailableCamBool("excessLength"), allocator);
    specialTransportType.AddMember("excessHeight", unavailableCamBool("excessHeight"), allocator);
    specialTransportContainer.AddMember("specialTransportType", specialTransportType, allocator);

    // specialTransportContainer - lightBarSirenInUse
    rapidjson::Value lightBarSirenInUse(rapidjson::kObjectType);
    lightBarSirenInUse.AddMember("lightBarActivated", unavailableCamBool("lightBarActivated"), allocator);
    lightBarSirenInUse.AddMember("sirenActivated", unavailableCamBool("sirenActivated"), allocator);
    specialTransportContainer.AddMember("lightBarSirenInUse", lightBarSirenInUse, allocator);

    cam_shared_data_->containers["specialVehicleContainer"].AddMember("specialTransportContainer", specialTransportContainer, allocator);
}

void CamDataReceiver::create_dangerousGoodsContainer()
{
    // Create the Special Vehicle Container
    cam_shared_data_->containers["specialVehicleContainer"].SetObject();

    rapidjson::Value dangerousGoodsContainer(rapidjson::kObjectType);
    rapidjson::MemoryPoolAllocator<>& allocator = cam_shared_data_->containers["specialVehicleContainer"].GetAllocator();

    // dangerousGoodsContainer - dangerousGoodsBasic
    dangerousGoodsContainer.AddMember("dangerousGoodsBasic", unavailableCamInt("dangerousGoodsBasic"), allocator);

    cam_shared_data_->containers["specialVehicleContainer"].AddMember("dangerousGoodsContainer", dangerousGoodsContainer, allocator);
}

void CamDataReceiver::create_roadWorksContainer()
{
    // Create the Special Vehicle Container
    cam_shared_data_->containers["specialVehicleContainer"].SetObject();

    rapidjson::Value roadWorksContainer(rapidjson::kObjectType);
    rapidjson::MemoryPoolAllocator<>& allocator = cam_shared_data_->containers["specialVehicleContainer"].GetAllocator();

    // roadWorksContainer - lightBarSirenInUse
    rapidjson::Value lightBarSirenInUse(rapidjson::kObjectType);
    lightBarSirenInUse.AddMember("lightBarActivated", unavailableCamBool("lightBarActivated"), allocator);
    lightBarSirenInUse.AddMember("sirenActivated", unavailableCamBool("sirenActivated"), allocator);
    roadWorksContainer.AddMember("lightBarSirenInUse", lightBarSirenInUse, allocator);

    cam_shared_data_->containers["specialVehicleContainer"].AddMember("roadWorksContainerBasic", roadWorksContainer, allocator);
}

void CamDataReceiver::create_rescueContainer()
{

    // Create the Special Vehicle Container
    cam_shared_data_->containers["specialVehicleContainer"].SetObject();

    rapidjson::Value rescueContainer(rapidjson::kObjectType);
    rapidjson::MemoryPoolAllocator<>& allocator = cam_shared_data_->containers["specialVehicleContainer"].GetAllocator();

    // RescueContainer  - lightBarSirenInUse
    rapidjson::Value lightBarSirenInUse(rapidjson::kObjectType);
    lightBarSirenInUse.AddMember("lightBarActivated", unavailableCamBool("lightBarActivated"), allocator);
    lightBarSirenInUse.AddMember("sirenActivated", unavailableCamBool("sirenActivated"), allocator);

    rescueContainer.AddMember("lightBarSirenInUse", lightBarSirenInUse, allocator);

    cam_shared_data_->containers["specialVehicleContainer"].AddMember("rescueContainer", rescueContainer, allocator);
}

void CamDataReceiver::create_emergencyContainer()
{
    // Create the Special Vehicle Container
    cam_shared_data_->containers["specialVehicleContainer"].SetObject();

    rapidjson::Value emergencyContainer(rapidjson::kObjectType);
    rapidjson::MemoryPoolAllocator<>& allocator = cam_shared_data_->containers["specialVehicleContainer"].GetAllocator();

    // EmergencyContainer - lightBarSirenInUse x
    rapidjson::Value lightBarSirenInUse(rapidjson::kObjectType);
    lightBarSirenInUse.AddMember("lightBarActivated", unavailableCamBool("lightBarActivated"), allocator);
    lightBarSirenInUse.AddMember("sirenActivated", unavailableCamBool("sirenActivated"), allocator);

    emergencyContainer.AddMember("lightBarSirenInUse", lightBarSirenInUse, allocator);

    cam_shared_data_->containers["specialVehicleContainer"].AddMember("emergencyContainer", emergencyContainer, allocator);
}

void CamDataReceiver::create_safetyCarContainer()
{
    // Create the Special Vehicle Container
    cam_shared_data_->containers["specialVehicleContainer"].SetObject();

    rapidjson::Value safetyCarContainer(rapidjson::kObjectType);
    rapidjson::MemoryPoolAllocator<>& allocator = cam_shared_data_->containers["specialVehicleContainer"].GetAllocator();

    // SafetyCarContainer - lightBarSirenInUse x
    rapidjson::Value lightBarSirenInUse(rapidjson::kObjectType);
    lightBarSirenInUse.AddMember("lightBarActivated", unavailableCamBool("lightBarActivated"), allocator);
    lightBarSirenInUse.AddMember("sirenActivated", unavailableCamBool("sirenActivated"), allocator);

    safetyCarContainer.AddMember("lightBarSirenInUse", lightBarSirenInUse, allocator);

    cam_shared_data_->containers["specialVehicleContainer"].AddMember("safetyCarContainer", safetyCarContainer, allocator);
}

void CamDataReceiver:: create_protectedCommunicationZonesRSU()
{
    rapidjson::MemoryPoolAllocator<>& allocator = cam_shared_data_->containers["highFrequencyContainer"].GetAllocator();
    rapidjson::Value protectedCommunicationZonesRSU(rapidjson::kObjectType);

    protectedCommunicationZonesRSU.AddMember("protectedZoneLatitude", unavailableCamInt("protectedZoneLatitude") , allocator);
    protectedCommunicationZonesRSU.AddMember("protectedZoneLongitude", unavailableCamInt("protectedZoneLongitude") , allocator);


    cam_shared_data_->containers["highFrequencyContainer"]["rsuContainerHighFrequency"].AddMember("protectedCommunicationZonesRSU", protectedCommunicationZonesRSU, allocator);

}

void CamDataReceiver:: create_AccelerationControl()
{
    rapidjson::MemoryPoolAllocator<>& allocator = cam_shared_data_->containers["highFrequencyContainer"].GetAllocator();
    rapidjson::Value accelerationControl(rapidjson::kObjectType);

    accelerationControl.AddMember("brakePedalEngaged", false, allocator);
    accelerationControl.AddMember("gasPedalEngaged", false, allocator);
    accelerationControl.AddMember("emergencyBrakeEngaged", false, allocator);
    accelerationControl.AddMember("collisionWarningEngaged", false, allocator);
    accelerationControl.AddMember("accEngaged", false, allocator);
    accelerationControl.AddMember("cruiseControlEngaged", false, allocator);
    accelerationControl.AddMember("speedLimiterEngaged", false, allocator);

    cam_shared_data_->containers["highFrequencyContainer"]["basicVehicleContainerHighFrequency"].AddMember("accelerationControl", accelerationControl, allocator);

}

void CamDataReceiver::create_SteeringWheelAngle()
{
    rapidjson::MemoryPoolAllocator<>& allocator = cam_shared_data_->containers["highFrequencyContainer"].GetAllocator();
    rapidjson::Value steeringWheelAngle(rapidjson::kObjectType);
    steeringWheelAngle.AddMember("steeringWheelAngleValue", unavailableCamInt("steeringWheelAngleValue"), allocator);
    steeringWheelAngle.AddMember("steeringWheelAngleConfidence", unavailableCamInt("steeringWheelAngleConfidence"), allocator);
    cam_shared_data_->containers["highFrequencyContainer"]["basicVehicleContainerHighFrequency"].AddMember("steeringWheelAngle", steeringWheelAngle, allocator);
}

rapidjson::Value CamDataReceiver::create_AccelerationComponent()
{
    rapidjson::MemoryPoolAllocator<>& allocator = cam_shared_data_->containers["highFrequencyContainer"].GetAllocator();
    rapidjson::Value accelerationComponent(rapidjson::kObjectType);
    accelerationComponent.AddMember("value", unavailableCamInt("lateralAcceleration.value"), allocator);
    accelerationComponent.AddMember("confidence", unavailableCamInt("lateralAcceleration.confidence"), allocator);
    return accelerationComponent;
}

void CamDataReceiver::create_cenDsrcTollingZone(){
    rapidjson::MemoryPoolAllocator<>& allocator = cam_shared_data_->containers["highFrequencyContainer"].GetAllocator();
    rapidjson::Value cenDsrcTollingZone(rapidjson::kObjectType);
    cenDsrcTollingZone.AddMember("protectedZoneLatitude", unavailableCamInt("protectedZoneLatitude"), allocator);
    cenDsrcTollingZone.AddMember("protectedZoneLongitude", unavailableCamInt("protectedZoneLongitude"), allocator);
    cam_shared_data_->containers["highFrequencyContainer"]["basicVehicleContainerHighFrequency"].AddMember("cenDsrcTollingZone", cenDsrcTollingZone, allocator);
}



void CamDataReceiver::update_Cam_Struct(const std::string &msg)
{
    auto start = std::chrono::steady_clock::now();

    spdlog::debug("[CamDataReceiver::update_Cam_Struct] Updating CAM structure");

    // * Parse Received JSON : {value1: sadasd, value2:asdasda}
    rapidjson::Document receivedJson;
    receivedJson.Parse(msg.c_str());

    if (receivedJson.HasParseError()) {
        spdlog::error("[CamDataReceiver::update_Cam_Struct] Error parsing JSON: {}", msg);
        return;
    }

    unsigned int time_now = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count() - 1072915200000;

    bool update_path = false;

    if (receivedJson.HasMember("latitude") || receivedJson.HasMember("longitude") || receivedJson.HasMember("altitudeValue"))
        update_path = true;


    // * Update the CAM structure based on the received JSON
    std::unique_lock<std::mutex> lock(*camInfo_mutex_);

    dataReceiverCommon::update_basic_container(&receivedJson, time_now);

    if (update_path && isVehicleStationType(station_info_.stationType)) {
        updatePathHistory();
    }

    if (receivedJson.MemberCount() > 0)
    {
        update_high_frequency_container(&receivedJson, time_now);

        if (receivedJson.MemberCount() > 0)
        {
            update_low_frequency_container(&receivedJson, time_now);

            if (receivedJson.MemberCount() > 0)
            {
                update_special_vehicle_container(&receivedJson, time_now);
            }
        }
    }

    updateCamContainerAvailabilityStatuses();

    lock.unlock();
    spdlog::debug("[CamDataReceiver::update_Cam_Struct] Released the lock");
    auto end = std::chrono::steady_clock::now();
    if (performanceLogs_) {
        auto duration = std::chrono::duration<double, std::nano>(end - start).count();
        receiver_file_logger_->info("CamUpdate (ns),{}", duration);
    }

}

void CamDataReceiver::update_high_frequency_container(rapidjson::Document *receivedJson, unsigned int timestamp)
{

    if (station_info_.stationType == 15)
    {
        update_rsu_high_frequency_container(receivedJson, timestamp);
    }
    else{
        update_basic_vehicle_high_frequency_container(receivedJson, timestamp);
    }
}

void CamDataReceiver::update_low_frequency_container(rapidjson::Document *receivedJson, unsigned int timestamp)
{
    // Only vehicle containers have low frequency data
    if (isVehicleStationType(station_info_.stationType)){
        update_basic_vehicle_low_frequency_container(receivedJson, timestamp);
    }

}

void CamDataReceiver::update_special_vehicle_container(rapidjson::Document *receivedJson, unsigned int timestamp)
{
    switch (vehicle_characteristics_.role)
    {
    case 1:
        update_publicTransportContainer(receivedJson, timestamp);
        break;

    case 2:
        update_specialTransportContainer(receivedJson, timestamp);
        break;

    case 3:
        update_dangerousGoodsContainer(receivedJson, timestamp);
        break;

    case 4:
        update_roadWorksContainer(receivedJson, timestamp);
        break;

    case 5:
        update_rescueContainer(receivedJson, timestamp);
        break;

    case 6:
        update_emergencyContainer(receivedJson, timestamp);
        break;

    case 7:
        update_safetyCarContainer(receivedJson, timestamp);
        break;
    default:
        break;
    }
}

void CamDataReceiver::update_basic_vehicle_high_frequency_container(rapidjson::Document *receivedJson, unsigned int timestamp)
{

    spdlog::debug("[CamDataReceiver::update_basic_vehicle_high_frequency_container] Updating Vehicle High Frequency Container");

    auto& high_frequency_container = cam_shared_data_->containers["highFrequencyContainer"];
    auto& basic_vehicle_container = high_frequency_container["basicVehicleContainerHighFrequency"];

    auto& allocator = high_frequency_container.GetAllocator();

    // Update the high frequency container based on the received JSON
    // * Heading
    if (receivedJson->HasMember("headingValue") && validateCamField(*receivedJson, "headingValue", "headingValue"))
    {
        const bool value_available = isCamFieldValueAvailable(*receivedJson, "headingValue", "headingValue");
        basic_vehicle_container["heading"]["headingValue"].SetFloat((*receivedJson)["headingValue"].GetFloat());
        markCamFieldUpdated("headingValue", timestamp, value_available);
        receivedJson->RemoveMember("headingValue");
    }
    if (receivedJson->HasMember("headingConfidence") && validateCamField(*receivedJson, "headingConfidence", "headingConfidence"))
    {
        const bool value_available = isCamFieldValueAvailable(*receivedJson, "headingConfidence", "headingConfidence");
        basic_vehicle_container["heading"]["headingConfidence"].SetFloat((*receivedJson)["headingConfidence"].GetFloat());
        markCamFieldUpdated("headingConfidence", timestamp, value_available);
        receivedJson->RemoveMember("headingConfidence");
    }

    // * Speed
    if (receivedJson->HasMember("speedValue") && validateCamField(*receivedJson, "speedValue", "speedValue"))
    {
        const bool value_available = isCamFieldValueAvailable(*receivedJson, "speedValue", "speedValue");
        basic_vehicle_container["speed"]["speedValue"].SetFloat((*receivedJson)["speedValue"].GetFloat());
        markCamFieldUpdated("speedValue", timestamp, value_available);
        receivedJson->RemoveMember("speedValue");
    }
    if (receivedJson->HasMember("speedConfidence") && validateCamField(*receivedJson, "speedConfidence", "speedConfidence"))
    {
        const bool value_available = isCamFieldValueAvailable(*receivedJson, "speedConfidence", "speedConfidence");
        basic_vehicle_container["speed"]["speedConfidence"].SetFloat((*receivedJson)["speedConfidence"].GetFloat());
        markCamFieldUpdated("speedConfidence", timestamp, value_available);
        receivedJson->RemoveMember("speedConfidence");
    }

    // * Drive Direction
    if (receivedJson->HasMember("driveDirection") && validateCamField(*receivedJson, "driveDirection", "driveDirection"))
    {
        const bool value_available = isCamFieldValueAvailable(*receivedJson, "driveDirection", "driveDirection");
        basic_vehicle_container["driveDirection"].SetInt((*receivedJson)["driveDirection"].GetInt());
        markCamFieldUpdated("driveDirection", timestamp, value_available);
        receivedJson->RemoveMember("driveDirection");
    }

    // * Vehicle Length
    if (receivedJson->HasMember("vehicleLengthValue") && validateCamField(*receivedJson, "vehicleLengthValue", "vehicleLengthValue"))
    {
        const bool value_available = isCamFieldValueAvailable(*receivedJson, "vehicleLengthValue", "vehicleLengthValue");
        basic_vehicle_container["vehicleLength"]["vehicleLengthValue"].SetFloat((*receivedJson)["vehicleLengthValue"].GetFloat());
        markCamFieldUpdated("vehicleLengthValue", timestamp, value_available);
        receivedJson->RemoveMember("vehicleLengthValue");
    }
    if (receivedJson->HasMember("vehicleLengthConfidenceIndication") && validateCamField(*receivedJson, "vehicleLengthConfidenceIndication", "vehicleLengthConfidenceIndication"))
    {
        const bool value_available = isCamFieldValueAvailable(*receivedJson, "vehicleLengthConfidenceIndication", "vehicleLengthConfidenceIndication");
        basic_vehicle_container["vehicleLength"]["vehicleLengthConfidenceIndication"].SetInt((*receivedJson)["vehicleLengthConfidenceIndication"].GetInt());
        markCamFieldUpdated("vehicleLengthConfidenceIndication", timestamp, value_available);
        receivedJson->RemoveMember("vehicleLengthConfidenceIndication");
    }

    // * Vehicle Width
    if (receivedJson->HasMember("vehicleWidth") && validateCamField(*receivedJson, "vehicleWidth", "vehicleWidth"))
    {
        const bool value_available = isCamFieldValueAvailable(*receivedJson, "vehicleWidth", "vehicleWidth");
        basic_vehicle_container["vehicleWidth"].SetFloat((*receivedJson)["vehicleWidth"].GetFloat());
        markCamFieldUpdated("vehicleWidth", timestamp, value_available);
        receivedJson->RemoveMember("vehicleWidth");
    }

    // * Longitudinal Acceleration
    if(receivedJson->HasMember("longitudinalAcceleration")){

        if (!(*receivedJson)["longitudinalAcceleration"].IsObject()) {
            spdlog::warn("[CamDataReceiver::update_basic_vehicle_high_frequency_container] Ignoring 'longitudinalAcceleration': expected object value");
            receivedJson->RemoveMember("longitudinalAcceleration");
        }
        else {
            auto& longitudinal_acceleration = (*receivedJson)["longitudinalAcceleration"];
            bool value_available = false;
            bool confidence_available = false;
            bool has_valid_member = false;

            if (longitudinal_acceleration.HasMember("value") && validateCamField(longitudinal_acceleration, "value", "longitudinalAcceleration.value")) {
                value_available = isCamFieldValueAvailable(longitudinal_acceleration, "value", "longitudinalAcceleration.value");
                basic_vehicle_container["longitudinalAcceleration"]["value"].SetFloat(longitudinal_acceleration["value"].GetFloat());
                has_valid_member = true;
            }
            if (longitudinal_acceleration.HasMember("confidence") && validateCamField(longitudinal_acceleration, "confidence", "longitudinalAcceleration.confidence")) {
                confidence_available = isCamFieldValueAvailable(longitudinal_acceleration, "confidence", "longitudinalAcceleration.confidence");
                basic_vehicle_container["longitudinalAcceleration"]["confidence"].SetFloat(longitudinal_acceleration["confidence"].GetFloat());
                has_valid_member = true;
            }
            if (has_valid_member) {
                markCamFieldUpdated("longitudinalAcceleration", timestamp, value_available || confidence_available);
            }
            receivedJson->RemoveMember("longitudinalAcceleration");
        }
    }

    // * Curvature
    if (receivedJson->HasMember("curvatureValue") && validateCamField(*receivedJson, "curvatureValue", "curvatureValue"))
    {
        const bool value_available = isCamFieldValueAvailable(*receivedJson, "curvatureValue", "curvatureValue");
        basic_vehicle_container["curvature"]["curvatureValue"].SetFloat((*receivedJson)["curvatureValue"].GetFloat());
        markCamFieldUpdated("curvatureValue", timestamp, value_available);
        receivedJson->RemoveMember("curvatureValue");
    }
    if (receivedJson->HasMember("curvatureConfidence") && validateCamField(*receivedJson, "curvatureConfidence", "curvatureConfidence"))
    {
        const bool value_available = isCamFieldValueAvailable(*receivedJson, "curvatureConfidence", "curvatureConfidence");
        basic_vehicle_container["curvature"]["curvatureConfidence"].SetInt((*receivedJson)["curvatureConfidence"].GetInt());
        markCamFieldUpdated("curvatureConfidence", timestamp, value_available);
        receivedJson->RemoveMember("curvatureConfidence");
    }

    // * Curvature Calculation Mode
    if (receivedJson->HasMember("curvatureCalculationMode") && validateCamField(*receivedJson, "curvatureCalculationMode", "curvatureCalculationMode"))
    {
        const bool value_available = isCamFieldValueAvailable(*receivedJson, "curvatureCalculationMode", "curvatureCalculationMode");
        basic_vehicle_container["curvatureCalculationMode"].SetInt((*receivedJson)["curvatureCalculationMode"].GetInt());
        markCamFieldUpdated("curvatureCalculationMode", timestamp, value_available);
        receivedJson->RemoveMember("curvatureCalculationMode");
    }

    // * Yaw Rate
    if (receivedJson->HasMember("yawRateValue") && validateCamField(*receivedJson, "yawRateValue", "yawRateValue"))
    {
        const bool value_available = isCamFieldValueAvailable(*receivedJson, "yawRateValue", "yawRateValue");
        basic_vehicle_container["yawRate"]["yawRateValue"].SetFloat((*receivedJson)["yawRateValue"].GetFloat());
        markCamFieldUpdated("yawRateValue", timestamp, value_available);
        receivedJson->RemoveMember("yawRateValue");
    }
    if (receivedJson->HasMember("yawRateConfidence") && validateCamField(*receivedJson, "yawRateConfidence", "yawRateConfidence"))
    {
        const bool value_available = isCamFieldValueAvailable(*receivedJson, "yawRateConfidence", "yawRateConfidence");
        basic_vehicle_container["yawRate"]["yawRateConfidence"].SetInt((*receivedJson)["yawRateConfidence"].GetInt());
        markCamFieldUpdated("yawRateConfidence", timestamp, value_available);
        receivedJson->RemoveMember("yawRateConfidence");
    }

    // * Acceleration Control
    if (receivedJson->HasMember("brakePedalEngaged") && validateCamField(*receivedJson, "brakePedalEngaged", "brakePedalEngaged"))
    {
        //check if accelerationControl member exists in the cam structure
        if(!basic_vehicle_container.HasMember("accelerationControl")){
            create_AccelerationControl();
        }

        basic_vehicle_container["accelerationControl"]["brakePedalEngaged"].SetBool((*receivedJson)["brakePedalEngaged"].GetBool());
        markCamFieldUpdated("accelerationControl", timestamp);
        receivedJson->RemoveMember("brakePedalEngaged");
    }
    if (receivedJson->HasMember("gasPedalEngaged") && validateCamField(*receivedJson, "gasPedalEngaged", "gasPedalEngaged"))
    {
        //check if accelerationControl member exists in the cam structure
        if(!basic_vehicle_container.HasMember("accelerationControl")){
            create_AccelerationControl();
        }

        basic_vehicle_container["accelerationControl"]["gasPedalEngaged"].SetBool((*receivedJson)["gasPedalEngaged"].GetBool());
        markCamFieldUpdated("accelerationControl", timestamp);
        receivedJson->RemoveMember("gasPedalEngaged");
    }
    if (receivedJson->HasMember("emergencyBrakeEngaged") && validateCamField(*receivedJson, "emergencyBrakeEngaged", "emergencyBrakeEngaged"))
    {
        //check if accelerationControl member exists in the cam structure
        if(!basic_vehicle_container.HasMember("accelerationControl")){
            create_AccelerationControl();
        }

        basic_vehicle_container["accelerationControl"]["emergencyBrakeEngaged"].SetBool((*receivedJson)["emergencyBrakeEngaged"].GetBool());
        markCamFieldUpdated("accelerationControl", timestamp);
        receivedJson->RemoveMember("emergencyBrakeEngaged");
    }
    if (receivedJson->HasMember("collisionWarningEngaged") && validateCamField(*receivedJson, "collisionWarningEngaged", "collisionWarningEngaged"))
    {
        //check if accelerationControl member exists in the cam structure
        if(!basic_vehicle_container.HasMember("accelerationControl")){
            create_AccelerationControl();
        }

        basic_vehicle_container["accelerationControl"]["collisionWarningEngaged"].SetBool((*receivedJson)["collisionWarningEngaged"].GetBool());
        markCamFieldUpdated("accelerationControl", timestamp);
        receivedJson->RemoveMember("collisionWarningEngaged");
    }
    if (receivedJson->HasMember("accEngaged") && validateCamField(*receivedJson, "accEngaged", "accEngaged"))
    {
        //check if accelerationControl member exists in the cam structure
        if(!basic_vehicle_container.HasMember("accelerationControl")){
            create_AccelerationControl();
        }

        basic_vehicle_container["accelerationControl"]["accEngaged"].SetBool((*receivedJson)["accEngaged"].GetBool());
        markCamFieldUpdated("accelerationControl", timestamp);
        receivedJson->RemoveMember("accEngaged");
    }
    if (receivedJson->HasMember("cruiseControlEngaged") && validateCamField(*receivedJson, "cruiseControlEngaged", "cruiseControlEngaged"))
    {
        //check if accelerationControl member exists in the cam structure
        if(!basic_vehicle_container.HasMember("accelerationControl")){
            create_AccelerationControl();
        }

        basic_vehicle_container["accelerationControl"]["cruiseControlEngaged"].SetBool((*receivedJson)["cruiseControlEngaged"].GetBool());
        markCamFieldUpdated("accelerationControl", timestamp);
        receivedJson->RemoveMember("cruiseControlEngaged");
    }
    if (receivedJson->HasMember("speedLimiterEngaged") && validateCamField(*receivedJson, "speedLimiterEngaged", "speedLimiterEngaged"))
    {
        //check if accelerationControl member exists in the cam structure
        if(!basic_vehicle_container.HasMember("accelerationControl")){
            create_AccelerationControl();
        }

        basic_vehicle_container["accelerationControl"]["speedLimiterEngaged"].SetBool((*receivedJson)["speedLimiterEngaged"].GetBool());
        markCamFieldUpdated("accelerationControl", timestamp);
        receivedJson->RemoveMember("speedLimiterEngaged");
    }


    // Lane Position
    if (receivedJson->HasMember("lanePosition") && validateCamField(*receivedJson, "lanePosition", "lanePosition"))
    {
        if (!basic_vehicle_container.HasMember("lanePosition"))
        {
            basic_vehicle_container.AddMember("lanePosition", (*receivedJson)["lanePosition"].GetInt(), allocator);
        }
        else{
            basic_vehicle_container["lanePosition"].SetInt((*receivedJson)["lanePosition"].GetInt());
        }

        markCamFieldUpdated("lanePosition", timestamp);
        receivedJson->RemoveMember("lanePosition");
    }


    // * Steering Wheel Angle
    if(receivedJson->HasMember("steeringWheelAngleValue") && validateCamField(*receivedJson, "steeringWheelAngleValue", "steeringWheelAngleValue"))
    {
        const bool value_available = isCamFieldValueAvailable(*receivedJson, "steeringWheelAngleValue", "steeringWheelAngleValue");
        //check if steeringWheelAngle member exists in the cam structure
        if(!basic_vehicle_container.HasMember("steeringWheelAngle")){
            create_SteeringWheelAngle();
        }

        basic_vehicle_container["steeringWheelAngle"]["steeringWheelAngleValue"].SetFloat((*receivedJson)["steeringWheelAngleValue"].GetFloat());
        markCamFieldUpdated("steeringWheelAngle", timestamp, value_available);
        receivedJson->RemoveMember("steeringWheelAngleValue");
    }
    if(receivedJson->HasMember("steeringWheelAngleConfidence") && validateCamField(*receivedJson, "steeringWheelAngleConfidence", "steeringWheelAngleConfidence"))
    {
        const bool value_available = isCamFieldValueAvailable(*receivedJson, "steeringWheelAngleConfidence", "steeringWheelAngleConfidence");
        //check if steeringWheelAngle member exists in the cam structure
        if(!basic_vehicle_container.HasMember("steeringWheelAngle")){
            create_SteeringWheelAngle();
        }

        basic_vehicle_container["steeringWheelAngle"]["steeringWheelAngleConfidence"].SetInt((*receivedJson)["steeringWheelAngleConfidence"].GetInt());
        markCamFieldUpdated("steeringWheelAngle", timestamp, value_available);
        receivedJson->RemoveMember("steeringWheelAngleConfidence");
    }


    // * Lateral Acceleration
    if (receivedJson->HasMember("lateralAcceleration"))
    {
        if (!(*receivedJson)["lateralAcceleration"].IsObject()) {
            spdlog::warn("[CamDataReceiver::update_basic_vehicle_high_frequency_container] Ignoring 'lateralAcceleration': expected object value");
            receivedJson->RemoveMember("lateralAcceleration");
        }
        else if ((*receivedJson)["lateralAcceleration"].HasMember("value") && (*receivedJson)["lateralAcceleration"].HasMember("confidence") &&
            validateCamField((*receivedJson)["lateralAcceleration"], "value", "lateralAcceleration.value") &&
            validateCamField((*receivedJson)["lateralAcceleration"], "confidence", "lateralAcceleration.confidence"))
        {
            auto& lateral_acceleration = (*receivedJson)["lateralAcceleration"];
            const bool value_available =
                isCamFieldValueAvailable(lateral_acceleration, "value", "lateralAcceleration.value") ||
                isCamFieldValueAvailable(lateral_acceleration, "confidence", "lateralAcceleration.confidence");

            if (!basic_vehicle_container.HasMember("lateralAcceleration"))
            {
                rapidjson::Value lateralAcceleration = create_AccelerationComponent();
                basic_vehicle_container.AddMember("lateralAcceleration", lateralAcceleration, allocator);
            }

            basic_vehicle_container["lateralAcceleration"]["value"].SetFloat((*receivedJson)["lateralAcceleration"]["value"].GetFloat());
            basic_vehicle_container["lateralAcceleration"]["confidence"].SetFloat((*receivedJson)["lateralAcceleration"]["confidence"].GetFloat());

            markCamFieldUpdated("lateralAcceleration", timestamp, value_available);
            receivedJson->RemoveMember("lateralAcceleration");
        }
    }


    // * Vertical Acceleration
    if (receivedJson->HasMember("verticalAcceleration"))
    {
        if (!(*receivedJson)["verticalAcceleration"].IsObject()) {
            spdlog::warn("[CamDataReceiver::update_basic_vehicle_high_frequency_container] Ignoring 'verticalAcceleration': expected object value");
            receivedJson->RemoveMember("verticalAcceleration");
        }
        else if ((*receivedJson)["verticalAcceleration"].HasMember("value") &&
            (*receivedJson)["verticalAcceleration"].HasMember("confidence") &&
            validateCamField((*receivedJson)["verticalAcceleration"], "value", "verticalAcceleration.value") &&
            validateCamField((*receivedJson)["verticalAcceleration"], "confidence", "verticalAcceleration.confidence"))
        {
            auto& vertical_acceleration = (*receivedJson)["verticalAcceleration"];
            const bool value_available =
                isCamFieldValueAvailable(vertical_acceleration, "value", "verticalAcceleration.value") ||
                isCamFieldValueAvailable(vertical_acceleration, "confidence", "verticalAcceleration.confidence");

            if (!basic_vehicle_container.HasMember("verticalAcceleration"))
            {
                rapidjson::Value verticalAcceleration = create_AccelerationComponent();
                basic_vehicle_container.AddMember("verticalAcceleration", verticalAcceleration, allocator);
            }

            basic_vehicle_container["verticalAcceleration"]["value"].SetFloat((*receivedJson)["verticalAcceleration"]["value"].GetFloat());
            basic_vehicle_container["verticalAcceleration"]["confidence"].SetFloat((*receivedJson)["verticalAcceleration"]["confidence"].GetFloat());

            markCamFieldUpdated("verticalAcceleration", timestamp, value_available);
            receivedJson->RemoveMember("verticalAcceleration");
        }
    }

    // * Performance Class
    if (receivedJson->HasMember("performanceClass") && validateCamField(*receivedJson, "performanceClass", "performanceClass"))
    {
        const bool value_available = isCamFieldValueAvailable(*receivedJson, "performanceClass", "performanceClass");
        if (!basic_vehicle_container.HasMember("performanceClass"))
        {
            rapidjson::Value performanceClass(rapidjson::kObjectType);
            performanceClass.SetInt((*receivedJson)["performanceClass"].GetInt());
            basic_vehicle_container.AddMember("performanceClass", performanceClass, allocator);
        }
        else{
            basic_vehicle_container["performanceClass"].SetInt((*receivedJson)["performanceClass"].GetInt());
        }

        markCamFieldUpdated("performanceClass", timestamp, value_available);
        receivedJson->RemoveMember("performanceClass");
    }


    // * CenDsrcTollingZone
    if (receivedJson->HasMember("protectedZoneLatitude") && validateCamField(*receivedJson, "protectedZoneLatitude", "protectedZoneLatitude"))
    {
        const bool value_available = isCamFieldValueAvailable(*receivedJson, "protectedZoneLatitude", "protectedZoneLatitude");
        if (!basic_vehicle_container.HasMember("cenDsrcTollingZone")) {
            create_cenDsrcTollingZone();
        }

        basic_vehicle_container["cenDsrcTollingZone"]["protectedZoneLatitude"].SetFloat((*receivedJson)["protectedZoneLatitude"].GetFloat());
        markCamFieldUpdated("cenDsrcTollingZone", timestamp, value_available);
        receivedJson->RemoveMember("protectedZoneLatitude");
    }
    if (receivedJson->HasMember("protectedZoneLongitude") && validateCamField(*receivedJson, "protectedZoneLongitude", "protectedZoneLongitude"))
    {
        const bool value_available = isCamFieldValueAvailable(*receivedJson, "protectedZoneLongitude", "protectedZoneLongitude");
        if (!basic_vehicle_container.HasMember("cenDsrcTollingZone")) {
            create_cenDsrcTollingZone();
        }
        basic_vehicle_container["cenDsrcTollingZone"]["protectedZoneLongitude"].SetFloat((*receivedJson)["protectedZoneLongitude"].GetFloat());
        markCamFieldUpdated("cenDsrcTollingZone", timestamp, value_available);
        receivedJson->RemoveMember("protectedZoneLongitude");
    }
    if (receivedJson->HasMember("cenDsrcTollingZoneId") && validateCamField(*receivedJson, "cenDsrcTollingZoneId", "cenDsrcTollingZoneId"))
    {
        if (!basic_vehicle_container.HasMember("cenDsrcTollingZone")) {
            create_cenDsrcTollingZone();
        }

        if (!basic_vehicle_container["cenDsrcTollingZone"].HasMember("cenDsrcTollingZoneId")) {
            rapidjson::Value cenDsrcTollingZoneId;
            cenDsrcTollingZoneId.SetInt((*receivedJson)["cenDsrcTollingZoneId"].GetInt());
            basic_vehicle_container["cenDsrcTollingZone"].AddMember("cenDsrcTollingZoneId", cenDsrcTollingZoneId, allocator);
        }
        else{
            basic_vehicle_container["cenDsrcTollingZone"]["cenDsrcTollingZoneId"].SetInt((*receivedJson)["cenDsrcTollingZoneId"].GetInt());
        }
        markCamFieldUpdated("cenDsrcTollingZone", timestamp);
        receivedJson->RemoveMember("cenDsrcTollingZoneId");
    }


}

void CamDataReceiver::update_rsu_high_frequency_container(rapidjson::Document *receivedJson, unsigned int timestamp)
{
    auto& high_frequency_container = cam_shared_data_->containers["highFrequencyContainer"];
    auto& rsu_container = high_frequency_container["rsuContainerHighFrequency"];
    auto& allocator = high_frequency_container.GetAllocator();

    // Pritected Communication Zones RSU
    if (receivedJson->HasMember("protectedZoneType") && validateCamField(*receivedJson, "protectedZoneType", "protectedZoneType"))
    {
        if (!rsu_container.HasMember("protectedCommunicationZonesRSU")) {
            create_protectedCommunicationZonesRSU();
        }

        if (!rsu_container["protectedCommunicationZonesRSU"].HasMember("protectedZoneType")) {
            rapidjson::Value protectedZoneType;
            protectedZoneType.SetInt((*receivedJson)["protectedZoneType"].GetInt());
            rsu_container["protectedCommunicationZonesRSU"].AddMember("protectedZoneType", protectedZoneType, allocator);
        }
        else{
            rsu_container["protectedCommunicationZonesRSU"]["protectedZoneType"].SetInt((*receivedJson)["protectedZoneType"].GetInt());
        }

        markCamFieldUpdated("protectedCommunicationZonesRSU", timestamp);
        receivedJson->RemoveMember("protectedZoneType");
    }
    if (receivedJson->HasMember("expiryTime") && validateCamField(*receivedJson, "expiryTime", "expiryTime"))
    {
        if (!rsu_container.HasMember("protectedCommunicationZonesRSU")) {
            create_protectedCommunicationZonesRSU();
        }

        if (!rsu_container["protectedCommunicationZonesRSU"].HasMember("expiryTime")) {
            rapidjson::Value expiryTime;
            expiryTime.SetInt64((*receivedJson)["expiryTime"].GetInt64());
            rsu_container["protectedCommunicationZonesRSU"].AddMember("expiryTime", expiryTime, allocator);
        }
        else{
            rsu_container["protectedCommunicationZonesRSU"]["expiryTime"].SetInt64((*receivedJson)["expiryTime"].GetInt64());
        }

        markCamFieldUpdated("protectedCommunicationZonesRSU", timestamp);
        receivedJson->RemoveMember("expiryTime");
    }
    if (receivedJson->HasMember("protectedZoneLatitude") && validateCamField(*receivedJson, "protectedZoneLatitude", "protectedZoneLatitude"))
    {
        const bool value_available = isCamFieldValueAvailable(*receivedJson, "protectedZoneLatitude", "protectedZoneLatitude");
        if (!rsu_container.HasMember("protectedCommunicationZonesRSU")) {
            create_protectedCommunicationZonesRSU();
        }

        rsu_container["protectedCommunicationZonesRSU"]["protectedZoneLatitude"].SetFloat((*receivedJson)["protectedZoneLatitude"].GetFloat());
        markCamFieldUpdated("protectedCommunicationZonesRSU", timestamp, value_available);
        receivedJson->RemoveMember("protectedZoneLatitude");
    }
    if (receivedJson->HasMember("protectedZoneLongitude") && validateCamField(*receivedJson, "protectedZoneLongitude", "protectedZoneLongitude"))
    {
        const bool value_available = isCamFieldValueAvailable(*receivedJson, "protectedZoneLongitude", "protectedZoneLongitude");
        if (!rsu_container.HasMember("protectedCommunicationZonesRSU")) {
            create_protectedCommunicationZonesRSU();
        }

        rsu_container["protectedCommunicationZonesRSU"]["protectedZoneLongitude"].SetFloat((*receivedJson)["protectedZoneLongitude"].GetFloat());
        markCamFieldUpdated("protectedCommunicationZonesRSU", timestamp, value_available);
        receivedJson->RemoveMember("protectedZoneLongitude");
    }
    if (receivedJson->HasMember("protectedZoneRadius") && validateCamField(*receivedJson, "protectedZoneRadius", "protectedZoneRadius"))
    {
        if (!rsu_container.HasMember("protectedCommunicationZonesRSU")) {
            create_protectedCommunicationZonesRSU();
        }

        if (!rsu_container["protectedCommunicationZonesRSU"].HasMember("protectedZoneRadius")) {
            rapidjson::Value protectedZoneRadius;
            protectedZoneRadius.SetInt((*receivedJson)["protectedZoneRadius"].GetInt());
            rsu_container["protectedCommunicationZonesRSU"].AddMember("protectedZoneRadius", protectedZoneRadius, allocator);
        }
        else{
            rsu_container["protectedCommunicationZonesRSU"]["protectedZoneRadius"].SetInt((*receivedJson)["protectedZoneRadius"].GetInt());
        }

        markCamFieldUpdated("protectedCommunicationZonesRSU", timestamp);
        receivedJson->RemoveMember("protectedZoneRadius");
    }
    if (receivedJson->HasMember("protectedZoneId") && validateCamField(*receivedJson, "protectedZoneId", "protectedZoneId"))
    {
        if (!rsu_container.HasMember("protectedCommunicationZonesRSU")) {
            create_protectedCommunicationZonesRSU();
        }

        if (!rsu_container["protectedCommunicationZonesRSU"].HasMember("protectedZoneId")) {
            rapidjson::Value protectedZoneId;
            protectedZoneId.SetInt((*receivedJson)["protectedZoneId"].GetInt());
            rsu_container["protectedCommunicationZonesRSU"].AddMember("protectedZoneId", protectedZoneId, allocator);
        }
        else{
            rsu_container["protectedCommunicationZonesRSU"]["protectedZoneId"].SetInt((*receivedJson)["protectedZoneId"].GetInt());
        }

        markCamFieldUpdated("protectedCommunicationZonesRSU", timestamp);
        receivedJson->RemoveMember("protectedZoneId");
    }
}

void CamDataReceiver::update_basic_vehicle_low_frequency_container(rapidjson::Document *receivedJson, unsigned int timestamp)
{
    spdlog::debug("[CamDataReceiver::update_basic_vehicle_low_frequency_container] Updating lowFrequencyContainer");

    auto& low_frequency_container  = cam_shared_data_->containers["lowFrequencyContainer"];
    auto& basic_vehicle_container = low_frequency_container["basicVehicleContainerLowFrequency"];

    // * Vehicle Role
    if (receivedJson->HasMember("vehicleRole") && validateCamField(*receivedJson, "vehicleRole", "vehicleRole")) {
        basic_vehicle_container["vehicleRole"].SetInt((*receivedJson)["vehicleRole"].GetInt());
        receivedJson->RemoveMember("vehicleRole");
        markCamFieldUpdated("vehicleRole", timestamp);
    }

    // * Exterior Lights
    auto& lights = basic_vehicle_container["exteriorLights"];

    if (receivedJson->HasMember("lowBeamHeadlightsOn") && validateCamField(*receivedJson, "lowBeamHeadlightsOn", "lowBeamHeadlightsOn")) {
        lights["lowBeamHeadlightsOn"].SetBool((*receivedJson)["lowBeamHeadlightsOn"].GetBool());
        receivedJson->RemoveMember("lowBeamHeadlightsOn");
        markCamFieldUpdated("lowBeamHeadlightsOn", timestamp);
    }
    if (receivedJson->HasMember("highBeamHeadlightsOn") && validateCamField(*receivedJson, "highBeamHeadlightsOn", "highBeamHeadlightsOn")) {
        lights["highBeamHeadlightsOn"].SetBool((*receivedJson)["highBeamHeadlightsOn"].GetBool());
        receivedJson->RemoveMember("highBeamHeadlightsOn");
        markCamFieldUpdated("highBeamHeadlightsOn", timestamp);
    }
    if (receivedJson->HasMember("leftTurnSignalOn") && validateCamField(*receivedJson, "leftTurnSignalOn", "leftTurnSignalOn")) {
        lights["leftTurnSignalOn"].SetBool((*receivedJson)["leftTurnSignalOn"].GetBool());
        receivedJson->RemoveMember("leftTurnSignalOn");
        markCamFieldUpdated("leftTurnSignalOn", timestamp);
    }
    if (receivedJson->HasMember("rightTurnSignalOn") && validateCamField(*receivedJson, "rightTurnSignalOn", "rightTurnSignalOn")) {
        lights["rightTurnSignalOn"].SetBool((*receivedJson)["rightTurnSignalOn"].GetBool());
        receivedJson->RemoveMember("rightTurnSignalOn");
        markCamFieldUpdated("rightTurnSignalOn", timestamp);
    }
    if (receivedJson->HasMember("daytimeRunningLightsOn") && validateCamField(*receivedJson, "daytimeRunningLightsOn", "daytimeRunningLightsOn")) {
        lights["daytimeRunningLightsOn"].SetBool((*receivedJson)["daytimeRunningLightsOn"].GetBool());
        receivedJson->RemoveMember("daytimeRunningLightsOn");
        markCamFieldUpdated("daytimeRunningLightsOn", timestamp);
    }
    if (receivedJson->HasMember("reverseLightOn") && validateCamField(*receivedJson, "reverseLightOn", "reverseLightOn")) {
        lights["reverseLightOn"].SetBool((*receivedJson)["reverseLightOn"].GetBool());
        receivedJson->RemoveMember("reverseLightOn");
        markCamFieldUpdated("reverseLightOn", timestamp);
    }
    if (receivedJson->HasMember("fogLightOn") && validateCamField(*receivedJson, "fogLightOn", "fogLightOn")) {
        lights["fogLightOn"].SetBool((*receivedJson)["fogLightOn"].GetBool());
        receivedJson->RemoveMember("fogLightOn");
        markCamFieldUpdated("fogLightOn", timestamp);
    }
    if (receivedJson->HasMember("parkingLightsOn") && validateCamField(*receivedJson, "parkingLightsOn", "parkingLightsOn")) {
        lights["parkingLightsOn"].SetBool((*receivedJson)["parkingLightsOn"].GetBool());
        receivedJson->RemoveMember("parkingLightsOn");
        markCamFieldUpdated("parkingLightsOn", timestamp);
    }

}

void CamDataReceiver::updatePathHistory()
{
    // Circular array with max_path_history_size_ points - put in head the new point. The following points are deltas
    unsigned int deltaTime = calculateGenerationDeltaTime();

    auto& low_frequency_container = cam_shared_data_->containers["lowFrequencyContainer"];
    auto& basic_vehicle_container = low_frequency_container["basicVehicleContainerLowFrequency"];
    auto& allocator = low_frequency_container.GetAllocator();

    if (!isBasicReferencePositionAvailable()) {
        last_point_initialized_ = false;
        return;
    }

    auto& reference_position = cam_shared_data_->containers["basicContainer"]["referencePosition"];

    // Get the lat, lon, alt of the current point
    float lat = reference_position["latitude"].GetFloat();
    float lon = reference_position["longitude"].GetFloat();
    float alt = reference_position["altitude"]["altitudeValue"].GetFloat();

    // If first point, there is no way to compare, just store and return
    if(!last_point_initialized_)
    {
        last_point_[0] = lat;
        last_point_[1] = lon;
        last_point_[2] = alt;
        last_point_[3] = (float)deltaTime;
        last_point_initialized_ = true;
        return;
    }

    const bool same_position =
        std::fabs(last_point_[0] - lat) < path_history_position_threshold_ &&
        std::fabs(last_point_[1] - lon) < path_history_position_threshold_;

    // No meaningful movement, no need to update path history
    if(same_position) return;

    const float path_delta_time = deltaTime >= static_cast<unsigned int>(last_point_[3])
        ? static_cast<float>(deltaTime - static_cast<unsigned int>(last_point_[3]))
        : static_cast<float>((65536U - static_cast<unsigned int>(last_point_[3])) + deltaTime);

    // Put on head the new point
    path_values_history_.push_front({lat - last_point_[0], lon - last_point_[1], alt - last_point_[2], path_delta_time});

    // Pop the last point if the size is greater than max_path_history_size_
    if(path_values_history_.size() > max_path_history_size_){
        path_values_history_.pop_back();
    }

    // Update the last point
    last_point_[0] = lat;
    last_point_[1] = lon;
    last_point_[2] = alt;
    last_point_[3] = (float)deltaTime;

    rapidjson::Value pathHistory(rapidjson::kArrayType);
    pathHistory.SetArray();

    for(const auto &point : path_values_history_){
        // Create the overhead of the point
        rapidjson::Value pathPoint(rapidjson::kObjectType);
        pathPoint.SetObject();

        rapidjson::Value newPoint(rapidjson::kObjectType);
        newPoint.AddMember("deltaLatitude", point[0], allocator);
        newPoint.AddMember("deltaLongitude", point[1], allocator);
        newPoint.AddMember("deltaAltitude", point[2], allocator);

        pathPoint.AddMember("pathPosition", newPoint, allocator);
        pathPoint.AddMember("pathDeltaTime", (unsigned int)point[3], allocator);

        pathHistory.PushBack(pathPoint, allocator);
    }

    spdlog::debug("[CamDataReceiver::updatePathHistory] Updated Path History. Path Size: {}", pathHistory.Size());
    basic_vehicle_container["pathHistory"] = pathHistory;
}

// Special container
void CamDataReceiver::update_publicTransportContainer(rapidjson::Document *receivedJson, unsigned int timestamp)
{

    auto& specialVehicleContainer =  cam_shared_data_->containers["specialVehicleContainer"];
    auto& publicTransportContainer = specialVehicleContainer["publicTransportContainer"];

    auto& allocator = specialVehicleContainer.GetAllocator();
    auto set_int_member = [&](rapidjson::Value &container, const char *field, int value) {
        if (container.HasMember(field)) {
            container[field].SetInt(value);
        } else {
            container.AddMember(
                rapidjson::Value(field, static_cast<rapidjson::SizeType>(std::strlen(field)), allocator),
                rapidjson::Value().SetInt(value),
                allocator);
        }
    };

    // Update the public transport container based on the received JSON
    // * Embarkation Status
    if (receivedJson->HasMember("embarkationStatus") && validateCamField(*receivedJson, "embarkationStatus", "embarkationStatus")) {
        publicTransportContainer["embarkationStatus"].SetBool((*receivedJson)["embarkationStatus"].GetBool());
        receivedJson->RemoveMember("embarkationStatus");
        markCamFieldUpdated("embarkationStatus", timestamp);
    }

    // Type of public transport activation
    if (receivedJson->HasMember("ptActivationType") && validateCamField(*receivedJson, "ptActivationType", "ptActivationType")) {
        if (!publicTransportContainer.HasMember("ptActivation")) {
            rapidjson::Value ptActivation(rapidjson::kObjectType);
            publicTransportContainer.AddMember("ptActivation",ptActivation,allocator);
        } else if (!publicTransportContainer["ptActivation"].IsObject()) {
            publicTransportContainer["ptActivation"].SetObject();
        }

        set_int_member(publicTransportContainer["ptActivation"], "ptActivationType", (*receivedJson)["ptActivationType"].GetInt());

        receivedJson->RemoveMember("ptActivationType");
        markCamFieldUpdated("ptActivation", timestamp);
    }

    // Data for the public transport activation
    if (receivedJson->HasMember("ptActivationData") && validateCamField(*receivedJson, "ptActivationData", "ptActivationData")) {
        if (!publicTransportContainer.HasMember("ptActivation")) {
            rapidjson::Value ptActivation(rapidjson::kObjectType);
            publicTransportContainer.AddMember("ptActivation",ptActivation,allocator);
        } else if (!publicTransportContainer["ptActivation"].IsObject()) {
            publicTransportContainer["ptActivation"].SetObject();
        }

        set_int_member(publicTransportContainer["ptActivation"], "ptActivationData", (*receivedJson)["ptActivationData"].GetInt());

        receivedJson->RemoveMember("ptActivationData");
        markCamFieldUpdated("ptActivation", timestamp);
    }
}

void CamDataReceiver::update_specialTransportContainer(rapidjson::Document *receivedJson, unsigned int timestamp)
{

    auto& specialVehicleContainer = cam_shared_data_->containers["specialVehicleContainer"];

    auto& specialTransportContainer = specialVehicleContainer["specialTransportContainer"];

    auto& storedSpecialTransportType = specialTransportContainer["specialTransportType"];

    auto& storedLightBarSirenInUse = specialTransportContainer["lightBarSirenInUse"];

    // Type of special transport
    if (receivedJson->HasMember("heavyLoad") && validateCamField(*receivedJson, "heavyLoad", "heavyLoad")) {
        storedSpecialTransportType["heavyLoad"].SetBool((*receivedJson)["heavyLoad"].GetBool());

        receivedJson->RemoveMember("heavyLoad");
        markCamFieldUpdated("heavyLoad", timestamp);
    }

    if (receivedJson->HasMember("excessWidth") &&
        validateCamField(*receivedJson, "excessWidth", "excessWidth")) {
        storedSpecialTransportType["excessWidth"].SetBool((*receivedJson)["excessWidth"].GetBool());

        receivedJson->RemoveMember("excessWidth");
        markCamFieldUpdated("excessWidth", timestamp);
    }

    if (receivedJson->HasMember("excessLength") &&
        validateCamField(*receivedJson, "excessLength", "excessLength")) {
        storedSpecialTransportType["excessLength"].SetBool((*receivedJson)["excessLength"].GetBool());

        receivedJson->RemoveMember("excessLength");
        markCamFieldUpdated("excessLength", timestamp);
    }

    if (receivedJson->HasMember("excessHeight") &&
        validateCamField(*receivedJson, "excessHeight", "excessHeight")) {
        storedSpecialTransportType["excessHeight"].SetBool((*receivedJson)["excessHeight"].GetBool());

        receivedJson->RemoveMember("excessHeight");
        markCamFieldUpdated("excessHeight", timestamp);
    }


    // Light bar or siren in use
    if (receivedJson->HasMember("lightBarActivated") &&
        validateCamField(*receivedJson, "lightBarActivated", "lightBarActivated")) {
        storedLightBarSirenInUse["lightBarActivated"].SetBool((*receivedJson)["lightBarActivated"].GetBool());

        receivedJson->RemoveMember("lightBarActivated");
        markCamFieldUpdated("lightBarActivated", timestamp);
    }
    if (receivedJson->HasMember("sirenActivated") &&
        validateCamField(*receivedJson, "sirenActivated", "sirenActivated")) {
        storedLightBarSirenInUse["sirenActivated"].SetBool((*receivedJson)["sirenActivated"].GetBool());

        receivedJson->RemoveMember("sirenActivated");
        markCamFieldUpdated("sirenActivated", timestamp);
    }
}

void CamDataReceiver::update_dangerousGoodsContainer(rapidjson::Document *receivedJson, unsigned int timestamp)
{

    if (!receivedJson->HasMember("dangerousGoodsBasic") || !validateCamField(*receivedJson, "dangerousGoodsBasic", "dangerousGoodsBasic")) {
        return;
    }

    auto& specialVehicleContainer = cam_shared_data_->containers["specialVehicleContainer"];

    auto& allocator = specialVehicleContainer.GetAllocator();

    if (!specialVehicleContainer.HasMember("dangerousGoodsContainer") || !specialVehicleContainer["dangerousGoodsContainer"].IsObject()) {
        if (!specialVehicleContainer.HasMember("dangerousGoodsContainer")) {
            specialVehicleContainer.AddMember("dangerousGoodsContainer", rapidjson::Value(rapidjson::kObjectType), allocator);
        } else {
            specialVehicleContainer["dangerousGoodsContainer"].SetObject();
        }
    }

    auto& dangerousGoodsContainer = specialVehicleContainer["dangerousGoodsContainer"];

    const int dangerousGoodsBasic = (*receivedJson)["dangerousGoodsBasic"].GetInt();

    if (dangerousGoodsContainer.HasMember("dangerousGoodsBasic")) {
        dangerousGoodsContainer["dangerousGoodsBasic"].SetInt(dangerousGoodsBasic);
    } else {
        dangerousGoodsContainer.AddMember("dangerousGoodsBasic",dangerousGoodsBasic, allocator);
    }

    receivedJson->RemoveMember("dangerousGoodsBasic");
    markCamFieldUpdated("dangerousGoodsBasic", timestamp);
}

void CamDataReceiver::update_roadWorksContainer(rapidjson::Document *receivedJson, unsigned int timestamp)
{
    auto& specialVehicleContainer = cam_shared_data_->containers["specialVehicleContainer"];

    auto& roadWorksContainerBasic = specialVehicleContainer["roadWorksContainerBasic"];

    auto& allocator = specialVehicleContainer.GetAllocator();
    auto set_int_member = [&](rapidjson::Value &container, const char *field, int value) {
        if (container.HasMember(field)) {
            container[field].SetInt(value);
        } else {
            container.AddMember(
                rapidjson::Value(field, static_cast<rapidjson::SizeType>(std::strlen(field)), allocator),
                rapidjson::Value().SetInt(value),
                allocator);
        }
    };

    if (receivedJson->HasMember("roadworksSubCauseCode") &&
        validateCamField(*receivedJson, "roadworksSubCauseCode", "roadworksSubCauseCode")) {
        const bool value_available = isCamFieldValueAvailable(*receivedJson, "roadworksSubCauseCode", "roadworksSubCauseCode");
        if (roadWorksContainerBasic.HasMember("roadworksSubCauseCode")) {
            roadWorksContainerBasic["roadworksSubCauseCode"].SetInt((*receivedJson)["roadworksSubCauseCode"].GetInt());
        } else {
            roadWorksContainerBasic.AddMember(
                "roadworksSubCauseCode",
                (*receivedJson)["roadworksSubCauseCode"].GetInt(),
                allocator);
        }

        receivedJson->RemoveMember("roadworksSubCauseCode");
        markCamFieldUpdated("roadworksSubCauseCode", timestamp, value_available);
    }

    // Light bar or siren in use
    if (receivedJson->HasMember("lightBarActivated") && validateCamField(*receivedJson, "lightBarActivated", "lightBarActivated")) {
        roadWorksContainerBasic["lightBarSirenInUse"]["lightBarActivated"].SetBool((*receivedJson)["lightBarActivated"].GetBool());

        receivedJson->RemoveMember("lightBarActivated");
        markCamFieldUpdated("lightBarActivated", timestamp);
    }
    if (receivedJson->HasMember("sirenActivated") && validateCamField(*receivedJson, "sirenActivated", "sirenActivated")) {
        roadWorksContainerBasic["lightBarSirenInUse"]["sirenActivated"].SetBool((*receivedJson)["sirenActivated"].GetBool());

        receivedJson->RemoveMember("sirenActivated");
        markCamFieldUpdated("sirenActivated", timestamp);
    }

    // Closed lanes
    if (receivedJson->HasMember("innerhardShoulderStatus") && validateCamField(*receivedJson, "innerhardShoulderStatus", "innerhardShoulderStatus")) {
        if (!roadWorksContainerBasic.HasMember("closedLanes") || !roadWorksContainerBasic["closedLanes"].IsObject()) {
            if (!roadWorksContainerBasic.HasMember("closedLanes")) {
                rapidjson::Value closedLanes(rapidjson::kObjectType);
                roadWorksContainerBasic.AddMember("closedLanes",closedLanes,allocator);
            } else {
                roadWorksContainerBasic["closedLanes"].SetObject();
            }
        }

        set_int_member(roadWorksContainerBasic["closedLanes"], "innerhardShoulderStatus", (*receivedJson)["innerhardShoulderStatus"].GetInt());

        receivedJson->RemoveMember("innerhardShoulderStatus");
        markCamFieldUpdated("closedLanes", timestamp);
    }
    if (receivedJson->HasMember("outerhardShoulderStatus") && validateCamField(*receivedJson, "outerhardShoulderStatus", "outerhardShoulderStatus")) {
        if (!roadWorksContainerBasic.HasMember("closedLanes") || !roadWorksContainerBasic["closedLanes"].IsObject()) {
            if (!roadWorksContainerBasic.HasMember("closedLanes")) {
                rapidjson::Value closedLanes(rapidjson::kObjectType);
                roadWorksContainerBasic.AddMember("closedLanes",closedLanes,allocator);
            } else {
                roadWorksContainerBasic["closedLanes"].SetObject();
            }
        }

        set_int_member(roadWorksContainerBasic["closedLanes"], "outerhardShoulderStatus", (*receivedJson)["outerhardShoulderStatus"].GetInt());

        receivedJson->RemoveMember("outerhardShoulderStatus");
        markCamFieldUpdated("closedLanes", timestamp);
    }
    if (receivedJson->HasMember("drivingLaneStatus") && validateCamField(*receivedJson, "drivingLaneStatus", "drivingLaneStatus")) {
        if (!roadWorksContainerBasic.HasMember("closedLanes") || !roadWorksContainerBasic["closedLanes"].IsObject()) {
            if (!roadWorksContainerBasic.HasMember("closedLanes")) {
                rapidjson::Value closedLanes(rapidjson::kObjectType);
                roadWorksContainerBasic.AddMember("closedLanes",closedLanes,allocator);
            } else {
                roadWorksContainerBasic["closedLanes"].SetObject();
            }
        }

        set_int_member(roadWorksContainerBasic["closedLanes"], "drivingLaneStatus", (*receivedJson)["drivingLaneStatus"].GetInt());

        receivedJson->RemoveMember("drivingLaneStatus");
        markCamFieldUpdated("closedLanes", timestamp);
    }
}

void CamDataReceiver::update_rescueContainer(rapidjson::Document *receivedJson, unsigned int timestamp)
{

    auto& specialVehicleContainer = cam_shared_data_->containers["specialVehicleContainer"];

    auto& rescueContainer = specialVehicleContainer["rescueContainer"];

    auto& lightBarSirenInUse = rescueContainer["lightBarSirenInUse"];

    // Light bar or siren in use
    if (receivedJson->HasMember("lightBarActivated") && validateCamField(*receivedJson, "lightBarActivated", "lightBarActivated")) {
        lightBarSirenInUse["lightBarActivated"].SetBool((*receivedJson)["lightBarActivated"].GetBool());

        receivedJson->RemoveMember("lightBarActivated");
        markCamFieldUpdated("lightBarActivated", timestamp);
    }
    if (receivedJson->HasMember("sirenActivated") &&
        validateCamField(*receivedJson, "sirenActivated", "sirenActivated")) {
        lightBarSirenInUse["sirenActivated"].SetBool((*receivedJson)["sirenActivated"].GetBool());

        receivedJson->RemoveMember("sirenActivated");
        markCamFieldUpdated("sirenActivated", timestamp);
    }

}

void CamDataReceiver::update_emergencyContainer(rapidjson::Document *receivedJson, unsigned int timestamp)
{

    auto& specialVehicleContainer = cam_shared_data_->containers["specialVehicleContainer"];

    auto& emergencyContainer = specialVehicleContainer["emergencyContainer"];

    auto& allocator = specialVehicleContainer.GetAllocator();
    auto set_bool_member = [&](rapidjson::Value &container, const char *field, bool value) {
        if (container.HasMember(field)) {
            container[field].SetBool(value);
        } else {
            container.AddMember(
                rapidjson::Value(field, static_cast<rapidjson::SizeType>(std::strlen(field)), allocator),
                rapidjson::Value().SetBool(value),
                allocator);
        }
    };

    // Light bar or siren in use
    if (receivedJson->HasMember("lightBarActivated") &&
        validateCamField(*receivedJson, "lightBarActivated", "lightBarActivated")) {
        emergencyContainer["lightBarSirenInUse"]["lightBarActivated"].SetBool((*receivedJson)["lightBarActivated"].GetBool());

        receivedJson->RemoveMember("lightBarActivated");
        markCamFieldUpdated("lightBarActivated", timestamp);
    }
    if (receivedJson->HasMember("sirenActivated") &&
        validateCamField(*receivedJson, "sirenActivated", "sirenActivated")) {
       emergencyContainer["lightBarSirenInUse"]["sirenActivated"].SetBool((*receivedJson)["sirenActivated"].GetBool());

        receivedJson->RemoveMember("sirenActivated");
        markCamFieldUpdated("sirenActivated", timestamp);
    }

    // Emergency priority
    const bool hasRequestForRightOfWay =
        receivedJson->HasMember("requestForRightOfWay") &&
        validateCamField(*receivedJson, "requestForRightOfWay", "requestForRightOfWay");

    const bool hasRequestForFreeCrossing =
        receivedJson->HasMember("requestForFreeCrossingAtATrafficLight") &&
        validateCamField(*receivedJson, "requestForFreeCrossingAtATrafficLight", "requestForFreeCrossingAtATrafficLight");

    if (hasRequestForRightOfWay || hasRequestForFreeCrossing) {
        if (!emergencyContainer.HasMember("emergencyPriority") || !emergencyContainer["emergencyPriority"].IsObject()) {
            if (!emergencyContainer.HasMember("emergencyPriority")) {
                emergencyContainer.AddMember("emergencyPriority", rapidjson::Value(rapidjson::kObjectType), allocator);
            } else {
                emergencyContainer["emergencyPriority"].SetObject();
            }
        }

        if (hasRequestForRightOfWay) {
            set_bool_member(emergencyContainer["emergencyPriority"], "requestForRightOfWay", (*receivedJson)["requestForRightOfWay"].GetBool());

            receivedJson->RemoveMember("requestForRightOfWay");
            markCamFieldUpdated("emergencyPriority", timestamp);
        }

        if (hasRequestForFreeCrossing) {
            set_bool_member(emergencyContainer["emergencyPriority"], "requestForFreeCrossingAtATrafficLight", (*receivedJson)["requestForFreeCrossingAtATrafficLight"].GetBool());

            receivedJson->RemoveMember("requestForFreeCrossingAtATrafficLight");
            markCamFieldUpdated("emergencyPriority", timestamp);
        }
    }

    // Cause code
    std::string causeCodeName;
    int subCauseCode = 0;
    if (readCamCcAndScc(*receivedJson, causeCodeName, subCauseCode)) {
        if (!emergencyContainer.HasMember("incidentIndication") || !emergencyContainer["incidentIndication"].IsObject()) {
            if (!emergencyContainer.HasMember("incidentIndication")) {
                emergencyContainer.AddMember("incidentIndication", rapidjson::Value(rapidjson::kObjectType), allocator);
            } else {
                emergencyContainer["incidentIndication"].SetObject();
            }
        }

        auto& incidentIndication = emergencyContainer["incidentIndication"];

        if (!incidentIndication.HasMember("ccAndScc") || !incidentIndication["ccAndScc"].IsObject()) {
            if (!incidentIndication.HasMember("ccAndScc")) {
                incidentIndication.AddMember("ccAndScc", rapidjson::Value(rapidjson::kObjectType), allocator);
            } else {
                incidentIndication["ccAndScc"].SetObject();
            }
        }

        auto& ccAndScc = incidentIndication["ccAndScc"];

        ccAndScc.RemoveAllMembers();
        ccAndScc.AddMember(
            rapidjson::Value(causeCodeName.c_str(), static_cast<rapidjson::SizeType>(causeCodeName.length()), allocator),
            rapidjson::Value().SetInt(subCauseCode),
            allocator);

        receivedJson->RemoveMember(causeCodeName.c_str());
        markCamFieldUpdated("ccAndScc", timestamp);
    }
}

void CamDataReceiver::update_safetyCarContainer(rapidjson::Document *receivedJson, unsigned int timestamp)
{

    auto& specialVehicleContainer = cam_shared_data_->containers["specialVehicleContainer"];

    auto& safetyCarContainer = specialVehicleContainer["safetyCarContainer"];

    auto& allocator = specialVehicleContainer.GetAllocator();


    // Light bar or siren in use
    if (receivedJson->HasMember("lightBarActivated") && validateCamField(*receivedJson, "lightBarActivated", "lightBarActivated")) {
        safetyCarContainer["lightBarSirenInUse"]["lightBarActivated"].SetBool((*receivedJson)["lightBarActivated"].GetBool());

        receivedJson->RemoveMember("lightBarActivated");
        markCamFieldUpdated("lightBarActivated", timestamp);
    }
    if (receivedJson->HasMember("sirenActivated") && validateCamField(*receivedJson, "sirenActivated", "sirenActivated")) {
       safetyCarContainer["lightBarSirenInUse"]["sirenActivated"].SetBool((*receivedJson)["sirenActivated"].GetBool());

        receivedJson->RemoveMember("sirenActivated");
        markCamFieldUpdated("sirenActivated", timestamp);
    }

    // Traffic rule
    if (receivedJson->HasMember("trafficRule") &&
        validateCamField(*receivedJson, "trafficRule", "trafficRule")) {
        if (safetyCarContainer.HasMember("trafficRule")) {
            safetyCarContainer["trafficRule"].SetInt((*receivedJson)["trafficRule"].GetInt());
        } else {
            safetyCarContainer.AddMember("trafficRule",(*receivedJson)["trafficRule"].GetInt(), allocator);
        }

        receivedJson->RemoveMember("trafficRule");
        markCamFieldUpdated("trafficRule", timestamp);
    }

    // Speed Limit
    if (receivedJson->HasMember("speedLimit") &&
        validateCamField(*receivedJson, "speedLimit", "speedLimit")) {
        if (safetyCarContainer.HasMember("speedLimit")) {
            safetyCarContainer["speedLimit"].SetInt((*receivedJson)["speedLimit"].GetInt());
        } else {
            safetyCarContainer.AddMember("speedLimit",(*receivedJson)["speedLimit"].GetInt(),allocator);
        }

        receivedJson->RemoveMember("speedLimit");
        markCamFieldUpdated("speedLimit", timestamp);
    }

    // Cause code
    std::string causeCodeName;
    int subCauseCode = 0;
    if (readCamCcAndScc(*receivedJson, causeCodeName, subCauseCode)) {
        if (!safetyCarContainer.HasMember("incidentIndication") || !safetyCarContainer["incidentIndication"].IsObject()) {
            if (!safetyCarContainer.HasMember("incidentIndication")) {
                safetyCarContainer.AddMember( "incidentIndication", rapidjson::Value(rapidjson::kObjectType), allocator);
            } else {
                safetyCarContainer["incidentIndication"].SetObject();
            }
        }

        auto& incidentIndication = safetyCarContainer["incidentIndication"];

        if (!incidentIndication.HasMember("ccAndScc") || !incidentIndication["ccAndScc"].IsObject()) {
            if (!incidentIndication.HasMember("ccAndScc")) {
                incidentIndication.AddMember("ccAndScc", rapidjson::Value(rapidjson::kObjectType), allocator);
            } else {
                incidentIndication["ccAndScc"].SetObject();
            }
        }

        auto& ccAndScc = incidentIndication["ccAndScc"];

        ccAndScc.RemoveAllMembers();
        ccAndScc.AddMember(
            rapidjson::Value(causeCodeName.c_str(), static_cast<rapidjson::SizeType>(causeCodeName.length()), allocator),
            rapidjson::Value().SetInt(subCauseCode),
            allocator);

        receivedJson->RemoveMember(causeCodeName.c_str());
        markCamFieldUpdated("ccAndScc", timestamp);
    }
}


// ########## Remove/Set Unavalable  Methods ##########
void CamDataReceiver::removeCamFieldGroup(const std::string &field, CamFieldContainer container)
{
    switch (container) {
        case CamFieldContainer::BasicVehicleHighFrequency:
            removeBasicVehicleHighFrequencyField(field);
            return;

        case CamFieldContainer::RsuHighFrequency:
            removeRsuHighFrequencyField(field);
            return;

        case CamFieldContainer::SpecialVehicle:
            removeSpecialVehicleField(field);
            return;

        default:
            return;
    }
}

void CamDataReceiver::setMandatoryCamFieldUnavailable(const std::string &field, const CamFieldSpec &spec)
{
    switch (spec.container) {
        case CamFieldContainer::BasicVehicleHighFrequency:
            setMandatoryBasicVehicleHighFrequencyFieldUnavailable(field, spec);
            return;

        case CamFieldContainer::BasicVehicleLowFrequency:
            setMandatoryBasicVehicleLowFrequencyFieldUnavailable(field, spec);
            return;

        case CamFieldContainer::SpecialVehicle:
            setMandatorySpecialVehicleFieldUnavailable(field, spec);
            return;

        default:
            return;
    }
}

void CamDataReceiver::setMandatoryBasicVehicleHighFrequencyFieldUnavailable(const std::string &field, const CamFieldSpec &spec)
{
    auto& high_frequency_container = cam_shared_data_->containers["highFrequencyContainer"];
    auto& basic_vehicle_container = high_frequency_container["basicVehicleContainerHighFrequency"];

    auto set_value = [&](rapidjson::Value &target) {
        if (spec.type == MessageValueType::Boolean) {
            target.SetBool(spec.unavailable != 0);
        }
        else {
            target.SetInt(static_cast<int>(spec.unavailable));
        }
    };

    if (field == "headingValue") {
        set_value(basic_vehicle_container["heading"]["headingValue"]);
        return;
    }
    if (field == "headingConfidence") {
        set_value(basic_vehicle_container["heading"]["headingConfidence"]);
        return;
    }
    if (field == "speedValue") {
        set_value(basic_vehicle_container["speed"]["speedValue"]);
        return;
    }
    if (field == "speedConfidence") {
        set_value(basic_vehicle_container["speed"]["speedConfidence"]);
        return;
    }
    if (field == "driveDirection") {
        set_value(basic_vehicle_container["driveDirection"]);
        return;
    }
    if (field == "vehicleLengthValue") {
        set_value(basic_vehicle_container["vehicleLength"]["vehicleLengthValue"]);
        return;
    }
    if (field == "vehicleLengthConfidenceIndication") {
        set_value(basic_vehicle_container["vehicleLength"]["vehicleLengthConfidenceIndication"]);
        return;
    }
    if (field == "vehicleWidth") {
        set_value(basic_vehicle_container["vehicleWidth"]);
        return;
    }
    if (field == "longitudinalAcceleration") {
        basic_vehicle_container["longitudinalAcceleration"]["value"].SetInt(unavailableCamInt("longitudinalAcceleration.value"));
        basic_vehicle_container["longitudinalAcceleration"]["confidence"].SetInt(unavailableCamInt("longitudinalAcceleration.confidence"));
        return;
    }
    if (field == "curvatureValue") {
        set_value(basic_vehicle_container["curvature"]["curvatureValue"]);
        return;
    }
    if (field == "curvatureConfidence") {
        set_value(basic_vehicle_container["curvature"]["curvatureConfidence"]);
        return;
    }
    if (field == "curvatureCalculationMode") {
        set_value(basic_vehicle_container["curvatureCalculationMode"]);
        return;
    }
    if (field == "yawRateValue") {
        set_value(basic_vehicle_container["yawRate"]["yawRateValue"]);
        return;
    }
    if (field == "yawRateConfidence") {
        set_value(basic_vehicle_container["yawRate"]["yawRateConfidence"]);
        return;
    }
}

void CamDataReceiver::setMandatoryBasicVehicleLowFrequencyFieldUnavailable(const std::string &field, const CamFieldSpec &spec)
{
    auto& low_frequency_container = cam_shared_data_->containers["lowFrequencyContainer"];
    auto& basic_vehicle_container = low_frequency_container["basicVehicleContainerLowFrequency"];

    auto set_value = [&](rapidjson::Value &target) {
        if (spec.type == MessageValueType::Boolean) {
            target.SetBool(spec.unavailable != 0);
        }
        else {
            target.SetInt(static_cast<int>(spec.unavailable));
        }
    };

    if (field == "vehicleRole") {
        set_value(basic_vehicle_container["vehicleRole"]);
        return;
    }

    if (field == "lowBeamHeadlightsOn" ||
        field == "highBeamHeadlightsOn" ||
        field == "leftTurnSignalOn" ||
        field == "rightTurnSignalOn" ||
        field == "daytimeRunningLightsOn" ||
        field == "reverseLightOn" ||
        field == "fogLightOn" ||
        field == "parkingLightsOn") {
        set_value(basic_vehicle_container["exteriorLights"][field.c_str()]);
        return;
    }
}

void CamDataReceiver::setMandatorySpecialVehicleFieldUnavailable(const std::string &field, const CamFieldSpec &spec)
{
    auto& special_vehicle_container = cam_shared_data_->containers["specialVehicleContainer"];
    if (!special_vehicle_container.IsObject()) {
        return;
    }

    auto set_value = [&](rapidjson::Value &target) {
        if (spec.type == MessageValueType::Boolean) {
            target.SetBool(spec.unavailable != 0);
        }
        else {
            target.SetInt(static_cast<int>(spec.unavailable));
        }
    };

    switch (vehicle_characteristics_.role) {
        case 1:
            if (field == "embarkationStatus") {
                set_value(special_vehicle_container["publicTransportContainer"]["embarkationStatus"]);
                return;
            }
            return;

        case 2: {
            auto& special_transport_container = special_vehicle_container["specialTransportContainer"];
            if (field == "heavyLoad" || field == "excessWidth" || field == "excessLength" || field == "excessHeight") {
                set_value(special_transport_container["specialTransportType"][field.c_str()]);
                return;
            }
            if (field == "lightBarActivated" || field == "sirenActivated") {
                set_value(special_transport_container["lightBarSirenInUse"][field.c_str()]);
                return;
            }
            return;
        }

        case 3:
            if (field == "dangerousGoodsBasic") {
                set_value(special_vehicle_container["dangerousGoodsContainer"]["dangerousGoodsBasic"]);
                return;
            }
            return;

        case 4:
            if ((field == "lightBarActivated" || field == "sirenActivated")) {
                set_value(special_vehicle_container["roadWorksContainerBasic"]["lightBarSirenInUse"][field.c_str()]);
                return;
            }
            return;

        case 5:
            if ((field == "lightBarActivated" || field == "sirenActivated") ) {
                set_value(special_vehicle_container["rescueContainer"]["lightBarSirenInUse"][field.c_str()]);
                return;
            }
            return;

        case 6:
            if ((field == "lightBarActivated" || field == "sirenActivated")) {
                set_value(special_vehicle_container["emergencyContainer"]["lightBarSirenInUse"][field.c_str()]);
                return;
            }
            return;

        case 7:
            if ((field == "lightBarActivated" || field == "sirenActivated")) {
                set_value(special_vehicle_container["safetyCarContainer"]["lightBarSirenInUse"][field.c_str()]);
                return;
            }
            return;

        default:
            return;
    }
}

void CamDataReceiver::removeBasicVehicleHighFrequencyField(const std::string &field)
{
    auto& high_frequency_container = cam_shared_data_->containers["highFrequencyContainer"];
    auto& basic_vehicle_container = high_frequency_container["basicVehicleContainerHighFrequency"];

    if (field == "accelerationControl") {
        basic_vehicle_container.RemoveMember("accelerationControl");
        return;
    }

    if (field == "lanePosition") {
        basic_vehicle_container.RemoveMember("lanePosition");
        return;
    }

    if (field == "steeringWheelAngle") {
        basic_vehicle_container.RemoveMember("steeringWheelAngle");
        return;
    }

    if (field == "lateralAcceleration") {
        basic_vehicle_container.RemoveMember("lateralAcceleration");
        return;
    }

    if (field == "verticalAcceleration") {
        basic_vehicle_container.RemoveMember("verticalAcceleration");
        return;
    }

    if (field == "performanceClass") {
        basic_vehicle_container.RemoveMember("performanceClass");
        return;
    }

    if (field == "cenDsrcTollingZone") {
        basic_vehicle_container.RemoveMember("cenDsrcTollingZone");
        return;
    }
}

void CamDataReceiver::removeRsuHighFrequencyField(const std::string &field)
{
    if (field != "protectedCommunicationZonesRSU") {
        return;
    }

    auto& high_frequency_container = cam_shared_data_->containers["highFrequencyContainer"];

    high_frequency_container["rsuContainerHighFrequency"].RemoveMember("protectedCommunicationZonesRSU");
}

void CamDataReceiver::removeSpecialVehicleField(const std::string &field)
{
    switch (vehicle_characteristics_.role) {
    case 1:
        removePublicTransportField(field);
        return;

    case 4:
        removeRoadWorksField(field);
        return;

    case 6:
        removeEmergencyField(field);
        return;

    case 7:
        removeSafetyCarField(field);
        return;

    default:
        return;
    }
}

void CamDataReceiver::removePublicTransportField(const std::string &field)
{
    if (field != "ptActivation") {
        return;
    }

    auto& special_vehicle_container = cam_shared_data_->containers["specialVehicleContainer"];
    special_vehicle_container["publicTransportContainer"].RemoveMember("ptActivation");

}

void CamDataReceiver::removeRoadWorksField(const std::string &field)
{
    auto& special_vehicle_container = cam_shared_data_->containers["specialVehicleContainer"];

    auto& road_works_container = special_vehicle_container["roadWorksContainerBasic"];

    if (field == "roadworksSubCauseCode") {
        road_works_container.RemoveMember("roadworksSubCauseCode");
        return;
    }

    if (field == "closedLanes") {
        road_works_container.RemoveMember("closedLanes");
        return;
    }
}

void CamDataReceiver::removeEmergencyField(const std::string &field)
{
    auto& special_vehicle_container = cam_shared_data_->containers["specialVehicleContainer"];

    auto& emergency_container = special_vehicle_container["emergencyContainer"];

    if (field == "emergencyPriority") {
        emergency_container.RemoveMember("emergencyPriority");
        return;
    }

    if (field == "ccAndScc") {
        emergency_container.RemoveMember("incidentIndication");
        return;
    }
}

void CamDataReceiver::removeSafetyCarField(const std::string &field)
{
    auto& special_vehicle_container = cam_shared_data_->containers["specialVehicleContainer"];

    auto& safety_car_container = special_vehicle_container["safetyCarContainer"];

    if (field == "ccAndScc") {
        safety_car_container.RemoveMember("incidentIndication");
        return;
    }

    if (field == "trafficRule" || field == "speedLimit") {
        safety_car_container.RemoveMember(field.c_str());
    }
}


// ########## Helpers ##########
bool CamDataReceiver::validateCamField(rapidjson::Value &container, const std::string &field, const std::string &spec_key)
{
    if (!container.IsObject() || !container.HasMember(field.c_str())) {
        return false;
    }

    const auto spec_it = cam_field_specs_.find(spec_key);

    if (spec_it == cam_field_specs_.end()) {
        spdlog::warn("[CamDataReceiver::validateCamField] No validation spec for '{}'", spec_key);
        container.RemoveMember(field.c_str());
        return false;
    }

    const CamFieldSpec &spec = spec_it->second;
    auto& value = container[field.c_str()];

    if (spec.type == MessageValueType::Boolean) {
        if (!value.IsBool()) {
            spdlog::warn("[CamDataReceiver::validateCamField] Ignoring '{}': expected boolean value", spec_key);
            container.RemoveMember(field.c_str());
            return false;
        }
        return true;
    }

    if (spec.type == MessageValueType::Integer && !value.IsInt64() && !value.IsUint64()) {
        if (!value.IsNumber()) {
            spdlog::warn("[CamDataReceiver::validateCamField] Ignoring '{}': expected integer value", spec_key);
            container.RemoveMember(field.c_str());
            return false;
        }

        const double original_value = value.GetDouble();
        const auto integer_value = static_cast<int64_t>(original_value);
        spdlog::warn(
            "[CamDataReceiver::validateCamField] Converting '{}' from numeric value {} to integer value {}",
            spec_key, original_value, integer_value);
        value.SetInt64(integer_value);
    }

    if (spec.type == MessageValueType::Number && !value.IsNumber()) {
        spdlog::warn("[CamDataReceiver::validateCamField] Ignoring '{}': expected numeric value", spec_key);
        container.RemoveMember(field.c_str());
        return false;
    }

    const double numeric_value = value.GetDouble();

    // Check if inside range or equal to unavailable value
    if ((!spec.has_unavailable || numeric_value != spec.unavailable) &&
        (numeric_value < spec.min || numeric_value > spec.max)) {
        if (spec.has_unavailable) {
            spdlog::warn(
                "[CamDataReceiver::validateCamField] Ignoring '{}': value {} outside accepted range [{}, {}] and not unavailable value {}",
                spec_key, numeric_value, spec.min, spec.max, spec.unavailable);
        } else {
            spdlog::warn(
                "[CamDataReceiver::validateCamField] Ignoring '{}': value {} outside accepted range [{}, {}]",
                spec_key, numeric_value, spec.min, spec.max);
        }
        container.RemoveMember(field.c_str());
        return false;
    }

    return true;
}

bool CamDataReceiver::isVehicleStationType(unsigned int station_type) const
{
    return std::find(vehicle_station_types_.begin(),
                     vehicle_station_types_.end(),
                     station_type) != vehicle_station_types_.end();
}

bool CamDataReceiver::isCamFieldValueAvailable(const rapidjson::Value &container, const std::string &field, const std::string &spec_key) const
{
    if (!container.IsObject() || !container.HasMember(field.c_str())) {
        return false;
    }

    return isCamFieldValueAvailable(container[field.c_str()], spec_key);
}

bool CamDataReceiver::isCamFieldValueAvailable(const rapidjson::Value &value, const std::string &spec_key) const
{
    const auto spec = cam_field_specs_.find(spec_key);
    if (spec == cam_field_specs_.end()) {
        return true;
    }

    if (!value.IsNumber()) {
        return true;
    }

    return !(spec->second.has_unavailable && value.GetDouble() == spec->second.unavailable);
}

bool CamDataReceiver::readCamCcAndScc(rapidjson::Value &received_json, std::string &cause_code_name, int &sub_cause_code) const
{
    if (!received_json.IsObject()) {
        return false;
    }

    rapidjson::Value::MemberIterator cause_code = received_json.MemberEnd();
    unsigned int cause_code_count = 0;

    for (auto it = received_json.MemberBegin(); it != received_json.MemberEnd(); ++it) {
        const std::string field_name(it->name.GetString(), it->name.GetStringLength());

        if (valid_cause_codes_.find(field_name) != valid_cause_codes_.end()) {
            cause_code = it;
            ++cause_code_count;
        }
    }

    if (cause_code_count == 0) {
        return false;
    }

    if (cause_code_count > 1) {
        spdlog::warn(
            "[CamDataReceiver::readCamCcAndScc] Ignoring cause code: expected exactly 1 cause-code field, got {}",
            cause_code_count);
        return false;
    }

    cause_code_name.assign(cause_code->name.GetString(), cause_code->name.GetStringLength());

    if (!cause_code->value.IsInt()) {
        spdlog::warn(
            "[CamDataReceiver::readCamCcAndScc] Ignoring '{}': SubCauseCode value must be an integer",
            cause_code_name);
        return false;
    }

    sub_cause_code = cause_code->value.GetInt();
    if (sub_cause_code < 0 || sub_cause_code > 255) {
        spdlog::warn(
            "[CamDataReceiver::readCamCcAndScc] Ignoring '{}': SubCauseCode {} outside accepted range [0, 255]",
            cause_code_name,
            sub_cause_code);
        return false;
    }

    return true;
}

void CamDataReceiver::markCamFieldUpdated(const std::string &field, unsigned int timestamp, bool value_available)
{
    if (timestamp == 0) {
        changed_values_ts_.erase(field);
        return;
    }

    if (!value_available) {
        changed_values_ts_.erase(field);

        const auto spec = cam_field_specs_.find(field);
        if (spec != cam_field_specs_.end() && spec->second.presence == MessageFieldPresence::Optional) {
            removeCamFieldGroup(field, spec->second.container);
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

void CamDataReceiver::updateCamContainerAvailabilityStatuses()
{
    bool high_frequency_available = false;
    bool low_frequency_available = false;
    bool special_available = false;

    for (const auto &entry : changed_values_ts_) {
        const auto spec = cam_field_specs_.find(entry.first);
        if (spec == cam_field_specs_.end()) {
            continue;
        }

        switch (spec->second.container) {
            case CamFieldContainer::BasicVehicleHighFrequency:
            case CamFieldContainer::RsuHighFrequency:
                high_frequency_available = true;
                break;

            case CamFieldContainer::BasicVehicleLowFrequency:
                low_frequency_available = true;
                break;

            case CamFieldContainer::SpecialVehicle:
                special_available = true;
                break;

            default:
                break;
        }

        if (high_frequency_available && low_frequency_available && special_available) {
            break;
        }
    }

    cam_shared_data_->containers_available_status[MessageContainer::HighFrequency] = high_frequency_available;
    cam_shared_data_->containers_available_status[MessageContainer::LowFrequency] = low_frequency_available;
    cam_shared_data_->containers_available_status[MessageContainer::Special] = special_available;
}

int CamDataReceiver::unavailableCamInt(const std::string &field) const
{
    return static_cast<int>(cam_field_specs_.at(field).unavailable);
}

bool CamDataReceiver::unavailableCamBool(const std::string &field) const
{
    return unavailableCamInt(field) != 0;
}

unsigned int CamDataReceiver::calculateGenerationDeltaTime()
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

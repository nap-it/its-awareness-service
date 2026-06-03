
#include "dataReceiverCommon.h"


dataReceiverCommon::dataReceiverCommon(
    std::shared_ptr<SharedMessageData> msg_shared_data,
    std::shared_ptr<std::mutex> msgInfo_mutex,
    StationInfo station_info,
    std::string messageType
    )
    : msg_shared_data_(msg_shared_data),
      msgInfo_mutex_(msgInfo_mutex),
      station_info_(station_info),
      messageType_(messageType)
{
    spdlog::debug("[dataReceiverCommon::dataReceiverCommon] Initializing dataReceiverCommon");
}

// Create the BasicContainer CAM Container
void dataReceiverCommon::create_basic_container()
{
    std::lock_guard<std::mutex> lock(*msgInfo_mutex_);

    msg_shared_data_->containers["basicContainer"].SetObject();
    rapidjson::MemoryPoolAllocator<>& allocator = msg_shared_data_->containers["basicContainer"].GetAllocator();
    spdlog::debug("[dataReceiverCommon::create_basic_container] Creating Basic Container");

    // *** Basic Container ***

    // Basic Container - stationType
    msg_shared_data_->containers["basicContainer"].AddMember("stationType", station_info_.stationType, allocator);

    // Basic Container - referencePosition
    rapidjson::Value referencePosition(rapidjson::kObjectType);

    // Basic Container - referencePosition - latitude x
    referencePosition.AddMember("latitude", unavailableInt("latitude"), allocator);

    // Basic Container - referencePosition - longitude x
    referencePosition.AddMember("longitude", unavailableInt("longitude"), allocator);

    // Basic Container - referencePosition - positionConfidenceEllipse
    if(messageType_ == "CAM"){

        // Basic Container - referencePosition - positionConfidenceEllipse
        rapidjson::Value positionConfidenceEllipse(rapidjson::kObjectType);
        positionConfidenceEllipse.AddMember("semiMajorAxisLength", unavailableInt("semiMajorAxisLength"), allocator);
        positionConfidenceEllipse.AddMember("semiMinorAxisLength", unavailableInt("semiMinorAxisLength"), allocator);
        positionConfidenceEllipse.AddMember("semiMajorAxisOrientation", unavailableInt("semiMajorAxisOrientation"), allocator);
        referencePosition.AddMember("positionConfidenceEllipse", positionConfidenceEllipse, allocator);

    // VAMs in Vanetza are not yet in Release 2
    }else if(messageType_ == "VAM"){
        rapidjson::Value positionConfidenceEllipse(rapidjson::kObjectType);
        positionConfidenceEllipse.AddMember("semiMajorConfidence", unavailableInt("semiMajorAxisLength"), allocator);
        positionConfidenceEllipse.AddMember("semiMinorConfidence", unavailableInt("semiMinorAxisLength"), allocator);
        positionConfidenceEllipse.AddMember("semiMajorOrientation", unavailableInt("semiMajorAxisOrientation"), allocator);
        referencePosition.AddMember("positionConfidenceEllipse", positionConfidenceEllipse, allocator);

    }

    // Basic Container - referencePosition - altitude
    rapidjson::Value altitudeObj(rapidjson::kObjectType);
    altitudeObj.AddMember("altitudeValue", unavailableInt("altitudeValue"), allocator);
    altitudeObj.AddMember("altitudeConfidence", unavailableInt("altitudeConfidence"), allocator);

    // Join referencePosition to Basic Container
    referencePosition.AddMember("altitude", altitudeObj, allocator);
    msg_shared_data_->containers["basicContainer"].AddMember("referencePosition", referencePosition, allocator);

    spdlog::debug("[dataReceiverCommon::create_basic_container] Basic Container created, unavailable values set");

}


void dataReceiverCommon::update_basic_container(rapidjson::Document *receivedJson, unsigned int timestamp)
{
    const char *semi_major_axis_field = messageType_ == "VAM" ? "semiMajorConfidence" : "semiMajorAxisLength";
    const char *semi_minor_axis_field = messageType_ == "VAM" ? "semiMinorConfidence" : "semiMinorAxisLength";
    const char *semi_major_orientation_field = messageType_ == "VAM" ? "semiMajorOrientation" : "semiMajorAxisOrientation";

    if (auto value = readValue(receivedJson, "latitude")) {
        msg_shared_data_->containers["basicContainer"]["referencePosition"]["latitude"].SetFloat(*value);
        markChangedValue("latitude", timestamp, *value);
    }

    if (auto value = readValue(receivedJson, "longitude")) {
        msg_shared_data_->containers["basicContainer"]["referencePosition"]["longitude"].SetFloat(*value);
        markChangedValue("longitude", timestamp, *value);
    }

    if (auto value = readValue(receivedJson, "altitudeValue")) {
        msg_shared_data_->containers["basicContainer"]["referencePosition"]["altitude"]["altitudeValue"].SetFloat(*value);
        markChangedValue("altitudeValue", timestamp, *value);
    }

    if (auto value = readValue(receivedJson, "altitudeConfidence")) {
        msg_shared_data_->containers["basicContainer"]["referencePosition"]["altitude"]["altitudeConfidence"].SetInt(static_cast<int>(*value));
        markChangedValue("altitudeConfidence", timestamp, *value);
    }

    if (auto value = readValue(receivedJson, "semiMajorAxisLength")) {
        msg_shared_data_->containers["basicContainer"]["referencePosition"]["positionConfidenceEllipse"][semi_major_axis_field].SetFloat(*value);
        markChangedValue("semiMajorAxisLength", timestamp, *value);
    }

    if (auto value = readValue(receivedJson, "semiMinorAxisLength")) {
        msg_shared_data_->containers["basicContainer"]["referencePosition"]["positionConfidenceEllipse"][semi_minor_axis_field].SetFloat(*value);
        markChangedValue("semiMinorAxisLength", timestamp, *value);
    }

    if (auto value = readValue(receivedJson, "semiMajorAxisOrientation")) {
        msg_shared_data_->containers["basicContainer"]["referencePosition"]["positionConfidenceEllipse"][semi_major_orientation_field].SetFloat(*value);
        markChangedValue("semiMajorAxisOrientation", timestamp, *value);
    }

    if (auto value = readValue(receivedJson, "stationType")) {
        msg_shared_data_->containers["basicContainer"]["stationType"].SetInt(static_cast<int>(*value));
        markChangedValue("stationType", timestamp, *value);
    }

    if (timestamp != 0) {
        updateBasicContainerAvailabilityStatus();
    }
}


void dataReceiverCommon::expireStaleBasicContainerValues(unsigned int time_now)
{
    rapidjson::Document unavailable_values_json;
    unavailable_values_json.SetObject();
    rapidjson::MemoryPoolAllocator<>& allocator = unavailable_values_json.GetAllocator();
    std::vector<std::string> expired_values;

    for (const auto &entry : changed_values_ts_) {
        spdlog::debug("[dataReceiverCommon::expireStaleBasicContainerValues] {} updated at timestamp {}, current time is {}", entry.first, entry.second, time_now);
        if (time_now - entry.second <= UPDATE_VALUE_TIMEOUT_MS) {
            continue;
        }

        auto unavailable_value = BasicField.find(entry.first);
        if (unavailable_value == BasicField.end() || !unavailable_value->second.has_unavailable) {
            spdlog::debug("[dataReceiverCommon::expireStaleBasicContainerValues] No unavailable value configured for {}", entry.first);
            expired_values.push_back(entry.first);
            continue;
        }

        unavailable_values_json.AddMember(
            rapidjson::Value().SetString(entry.first.c_str(), allocator).Move(),
            rapidjson::Value().SetInt(static_cast<int>(unavailable_value->second.unavailable)),
            allocator);
        expired_values.push_back(entry.first);
    }

    for (const auto &entry : expired_values) {
        changed_values_ts_.erase(entry);
    }

    if (!expired_values.empty()) {
        update_basic_container(&unavailable_values_json, 0);
        spdlog::debug("[dataReceiverCommon::expireStaleBasicContainerValues] Expired {} basic-container values", expired_values.size());
    }

    updateBasicContainerAvailabilityStatus();
}

std::optional<double> dataReceiverCommon::readValue(rapidjson::Document *receivedJson, const std::string &field)
{
    if (!receivedJson->HasMember(field.c_str())) {
        return std::nullopt;
    }

    const BasicFieldSpec &spec = BasicField.at(field);
    auto& value = (*receivedJson)[field.c_str()];

    if (spec.type == BasicValueType::Integer && !value.IsInt()) {
        spdlog::warn("[dataReceiverCommon::readValue] Ignoring '{}': expected integer value", field);
        receivedJson->RemoveMember(field.c_str());
        return std::nullopt;
    }

    if (spec.type == BasicValueType::Number && !value.IsNumber()) {
        spdlog::warn("[dataReceiverCommon::readValue] Ignoring '{}': expected numeric value", field);
        receivedJson->RemoveMember(field.c_str());
        return std::nullopt;
    }

    const double numeric_value = value.GetDouble();
    if ((!spec.has_unavailable || numeric_value != spec.unavailable) &&
        (numeric_value < spec.min || numeric_value > spec.max)) {
        if (spec.has_unavailable) {
            spdlog::warn(
                "[dataReceiverCommon::readValue] Ignoring '{}': value {} outside accepted range [{}, {}] and not unavailable value {}",
                field, numeric_value, spec.min, spec.max, spec.unavailable);
        } else {
            spdlog::warn(
                "[dataReceiverCommon::readValue] Ignoring '{}': value {} outside accepted range [{}, {}]",
                field, numeric_value, spec.min, spec.max);
        }
        receivedJson->RemoveMember(field.c_str());
        return std::nullopt;
    }

    receivedJson->RemoveMember(field.c_str());
    return numeric_value;
}

void dataReceiverCommon::markChangedValue(const std::string &field, unsigned int timestamp, double value)
{
    if (timestamp == 0) {
        changed_values_ts_.erase(field);
        return;
    }

    const auto spec = BasicField.find(field);
    if (spec != BasicField.end() && spec->second.has_unavailable && value == spec->second.unavailable) {
        changed_values_ts_.erase(field);
        return;
    }

    changed_values_ts_[field] = timestamp;
}

void dataReceiverCommon::updateBasicContainerAvailabilityStatus()
{
    msg_shared_data_->containers_available_status[MessageContainer::Basic] = !changed_values_ts_.empty();
}

bool dataReceiverCommon::isBasicReferencePositionAvailable() const
{
    const auto container = msg_shared_data_->containers.find("basicContainer");
    if (container == msg_shared_data_->containers.end() || !container->second.IsObject()) {
        return false;
    }

    const auto& basic_container = container->second;
    if (!basic_container.HasMember("referencePosition") || !basic_container["referencePosition"].IsObject()) {
        return false;
    }

    const auto& reference_position = basic_container["referencePosition"];
    if (!reference_position.HasMember("latitude") ||
        !reference_position.HasMember("longitude") ||
        !reference_position.HasMember("altitude") ||
        !reference_position["altitude"].IsObject() ||
        !reference_position["altitude"].HasMember("altitudeValue")) {
        return false;
    }

    const auto& latitude = reference_position["latitude"];
    const auto& longitude = reference_position["longitude"];
    const auto& altitude = reference_position["altitude"]["altitudeValue"];

    auto value_available = [this](const rapidjson::Value &value, const std::string &field) {
        const auto spec = BasicField.find(field);
        if (spec == BasicField.end() || !value.IsNumber()) {
            return false;
        }

        return !(spec->second.has_unavailable && value.GetDouble() == spec->second.unavailable);
    };

    return value_available(latitude, "latitude") &&
           value_available(longitude, "longitude") &&
           value_available(altitude, "altitudeValue");
}

int dataReceiverCommon::unavailableInt(const std::string &field)
{
    return static_cast<int>(BasicField.at(field).unavailable);
}

# CAM Accepted Values

This document describes the CAM input fields accepted by the ITS Awareness Service.

Adapters publish JSON payloads to the configured data-receiver MQTT topic. The ITS Awareness Service validates each received field before merging it into the current CAM structure. Fields with the wrong type or values outside the accepted range are ignored and logged.

For fields with an unavailable value, the unavailable value is accepted even when it is outside the normal min/max range.

Fields marked as `enumeration` use integer values whose meanings are described in [Enumerated.md](Enumerated.md). This file defines the accepted numeric ranges; [Enumerated.md](Enumerated.md) explains what each enumerated value represents.

## Payload Shape

Most fields are received as flat JSON keys:

```json
{
  "latitude": 40.2,
  "longitude": -8.1,
  "speedValue": 12.5,
  "headingValue": 90.0
}
```

Some CAM groups are represented as nested JSON objects:

```json
{
  "longitudinalAcceleration": {
    "value": 0.0,
    "confidence": 0.1
  }
}
```


## Basic Container

| Field | Presence | Type | Min | Max | Unavailable | Unit / Meaning |
| --- | --- | --- | --- | --- | --- | --- |
| `stationType` | Mandatory | integer | 1 | 255 | 0 | ETSI station type (enumeration) |
| `latitude` | Mandatory | number | -90.0 | 90.0 | 900000001 | degrees, 7 decimal places |
| `longitude` | Mandatory | number | -180.0 | 180.0 | 1800000001 | degrees, 7 decimal places |
| `semiMajorAxisLength` | Mandatory | integer | 1 | 4094 | 4095 | 0.01 metres |
| `semiMinorAxisLength` | Mandatory | integer | 1 | 4094 | 4095 | 0.01 metres |
| `semiMajorAxisOrientation` | Mandatory | number | 0.0 | 360.0 | 3601 | degrees |
| `altitudeValue` | Mandatory | number | -1000.0 | 8000.0 | 800001 | metres, 2 decimal places |
| `altitudeConfidence` | Mandatory | integer | 0 | 14 | 15 | enumeration |

## High Frequency Container

| Field | Presence | Type | Min | Max | Unavailable | Unit / Meaning |
| --- | --- | --- | --- | --- | --- | --- |
| `headingValue` | Mandatory | number | 0 | 360 | 3601 | degrees, 1 decimal place |
| `headingConfidence` | Mandatory | number | 0.1 | 12.6 | 127 | degrees, 1 decimal place |
| `speedValue` | Mandatory | number | 0 | 163.82 | 16383 | m/s, 2 decimal places |
| `speedConfidence` | Mandatory | number | 0.01 | 1.26 | 127 | m/s, 2 decimal places |
| `driveDirection` | Mandatory | integer | 0 | 1 | 2 | `0` forward, `1` backward |
| `vehicleLengthValue` | Mandatory | number | 0.1 | 102.2 | 1023 | metres, 1 decimal place |
| `vehicleLengthConfidenceIndication` | Mandatory | integer | 0 | 3 | 4 | enumeration |
| `vehicleWidth` | Mandatory | number | 0.1 | 6.1 | 62 | metres, 1 decimal place |
| `longitudinalAcceleration.value` | Mandatory | number | -16.0 | 16.0 | 161 | m/s^2, 1 decimal place |
| `longitudinalAcceleration.confidence` | Mandatory | number | 0.1 | 10.1 | 102 | m/s^2, 1 decimal place |
| `curvatureValue` | Mandatory | integer | -1023 | 1022 | 1023 | 1 / 10000 metres |
| `curvatureConfidence` | Mandatory | integer | 0 | 6 | 7 | enumeration |
| `curvatureCalculationMode` | Mandatory | integer | 0 | 1 | 2 | `0` yaw-rate used, `1` yaw-rate not used |
| `yawRateValue` | Mandatory | number | -327.66 | 327.66 | 32767 | degrees per second, 2 decimal places |
| `yawRateConfidence` | Mandatory | integer | 0 | 7 | 8 | enumeration |
| `brakePedalEngaged` | Optional | boolean | - | - | - | acceleration-control flag |
| `gasPedalEngaged` | Optional | boolean | - | - | - | acceleration-control flag |
| `emergencyBrakeEngaged` | Optional | boolean | - | - | - | acceleration-control flag |
| `collisionWarningEngaged` | Optional | boolean | - | - | - | acceleration-control flag |
| `accEngaged` | Optional | boolean | - | - | - | acceleration-control flag |
| `cruiseControlEngaged` | Optional | boolean | - | - | - | acceleration-control flag |
| `speedLimiterEngaged` | Optional | boolean | - | - | - | acceleration-control flag |
| `lanePosition` | Optional | integer | -1 | 14 | - | lane position |
| `steeringWheelAngleValue` | Optional | number | -766.5 | 766.5 | 768 | degrees, 1 decimal place |
| `steeringWheelAngleConfidence` | Optional | integer | 1 | 126 | 127 | 1.5 degrees, integer |
| `lateralAcceleration.value` | Optional | number | -16.0 | 16.0 | 161 | m/s^2, 1 decimal place |
| `lateralAcceleration.confidence` | Optional | number | 0.1 | 10.1 | 102 | m/s^2, 1 decimal place |
| `verticalAcceleration.value` | Optional | number | -16.0 | 16.0 | 161 | m/s^2, 1 decimal place |
| `verticalAcceleration.confidence` | Optional | number | 0.1 | 10.1 | 102 | m/s^2, 1 decimal place |
| `performanceClass` | Optional | integer | 1 | 2 | 0 | `1` class A, `2` class B |
| `protectedZoneLatitude` | Optional | number | -90.0 | 90.0 | 900000001 | degrees, 7 decimal places |
| `protectedZoneLongitude` | Optional | number | -180.0 | 180.0 | 1800000001 | degrees, 7 decimal places |
| `cenDsrcTollingZoneId` | Optional | integer | 0 | 134217727 | - | tolling-zone identifier |

## RSU High Frequency Container

| Field | Presence | Type | Min | Max | Unavailable | Unit / Meaning |
| --- | --- | --- | --- | --- | --- | --- |
| `protectedZoneType` | Optional | integer | 0 | 1 | - | protected zone type |
| `expiryTime` | Optional | integer | 0 | 4398046511.103 | - | seconds, 3 decimal places |
| `protectedZoneLatitude` | Optional | number | -90.0 | 90.0 | 900000001 | degrees, 7 decimal places |
| `protectedZoneLongitude` | Optional | number | -180.0 | 180.0 | 1800000001 | degrees, 7 decimal places |
| `protectedZoneRadius` | Optional | integer | 1 | 255 | - | metres |
| `protectedZoneId` | Optional | integer | 0 | 134217727 | - | protected zone identifier |

## Low Frequency Container

| Field | Presence | Type | Min | Max | Unavailable | Unit / Meaning |
| --- | --- | --- | --- | --- | --- | --- |
| `vehicleRole` | Mandatory | integer | 0 | 15 | - | enumeration |
| `lowBeamHeadlightsOn` | Mandatory | boolean | - | - | - | exterior-light flag |
| `highBeamHeadlightsOn` | Mandatory | boolean | - | - | - | exterior-light flag |
| `leftTurnSignalOn` | Mandatory | boolean | - | - | - | exterior-light flag |
| `rightTurnSignalOn` | Mandatory | boolean | - | - | - | exterior-light flag |
| `daytimeRunningLightsOn` | Mandatory | boolean | - | - | - | exterior-light flag |
| `reverseLightOn` | Mandatory | boolean | - | - | - | exterior-light flag |
| `fogLightOn` | Mandatory | boolean | - | - | - | exterior-light flag |
| `parkingLightsOn` | Mandatory | boolean | - | - | - | exterior-light flag |

## Special Vehicle Containers

These fields are used only when the station type and optional-container configuration require the corresponding special vehicle container.

| Field | Presence | Type | Min | Max | Unavailable | Unit / Meaning |
| --- | --- | --- | --- | --- | --- | --- |
| `embarkationStatus` | Mandatory | boolean | - | - | - | public transport status |
| `ptActivationType` | Optional | integer | 1 | 2 | - | public transport activation type |
| `ptActivationData` | Optional | integer | 0 | 255 | - | public transport activation data |
| `heavyLoad` | Mandatory | boolean | - | - | - | special transport flag |
| `excessWidth` | Mandatory | boolean | - | - | - | special transport flag |
| `excessLength` | Mandatory | boolean | - | - | - | special transport flag |
| `excessHeight` | Mandatory | boolean | - | - | - | special transport flag |
| `lightBarActivated` | Mandatory | boolean | - | - | - | warning equipment flag |
| `sirenActivated` | Mandatory | boolean | - | - | - | warning equipment flag |
| `dangerousGoodsBasic` | Mandatory | integer | 0 | 19 | - | enumeration |
| `roadworksSubCauseCode` | Optional | integer | 1 | 255 | 0 | enumeration |
| `innerhardShoulderStatus` | Optional | integer | 0 | 2 | - | `0` available for stopping, `1` closed, `2` available for driving |
| `outerhardShoulderStatus` | Optional | integer | 0 | 2 | - | `0` available for stopping, `1` closed, `2` available for driving |
| `drivingLaneStatus` | Optional | integer | 0 | 8191 | - | bit string encoded as integer |
| supported cause-code field | Optional | integer | 0 | 255 | - | cause-code field name with sub-cause-code value |
| `trafficCondition1` | Optional | integer | 1 | 255 | 0 | enumeration (TrafficConditionSubCauseCode) |
| `accident2` | Optional | integer | 1 | 255 | 0 | enumeration (AccidentSubCauseCode) |
| `roadworks3` | Optional | integer | 1 | 255 | 0 | enumeration (Roadworks Subcause Code) |
| `detectedRoadworks4` | Optional | integer | 1 | 255 | 0 | enumeration (SubCauseCodeType) |
| `impassability5` | Optional | integer | 1 | 255 | 0 | enumeration (SubCauseCodeType) |
| `adhesion6` | Optional | integer | 1 | 255 | 0 | enumeration (AdverseWeatherCondition AdhesionSubCauseCode) |
| `aquaplaning7` | Optional | integer | 1 | 255 | 0 | enumeration (SubCauseCodeType) |
| `hazardousLocation-SurfaceCondition9` | Optional | integer | 1 | 255 | 0 | enumeration (HazardousLocation SurfaceConditionSubCauseCode) |
| `hazardousLocation-ObstacleOnTheRoad10` | Optional | integer | 1 | 255 | 0 | enumeration (HazardousLocation ObstacleOnTheRoadSubCauseCode) |
| `hazardousLocation-AnimalOnTheRoad11` | Optional | integer | 1 | 255 | 0 | enumeration (HazardousLocation AnimalOnTheRoadSubCauseCode) |
| `humanPresenceOnTheRoad12` | Optional | integer | 1 | 255 | 0 | enumeration (HumanPresenceOnTheRoadSubCauseCode) |
| `wrongWayDriving14` | Optional | integer | 1 | 255 | 0 | enumeration (WrongWayDrivingSubCauseCode) |
| `rescueRecoveryAndMaintenanceWorkInProgress15` | Optional | integer | 1 | 255 | 0 | enumeration (RescueAndRecoveryWorkInProgressSubCauseCode) |
| `adverseWeatherCondition-Wind17` | Optional | integer | 1 | 255 | 0 | enumeration (AdverseWeatherCondition ExtremeWeatherConditionSubCauseCode) |
| `adverseWeatherCondition-Visibility18` | Optional | integer | 1 | 255 | 0 | enumeration (AdverseWeatherCondition VisibilitySubCauseCode) |
| `adverseWeatherCondition-Precipitation19` | Optional | integer | 1 | 255 | 0 | enumeration (AdverseWeatherCondition PrecipitationSubCauseCode) |
| `violence20` | Optional | integer | 1 | 255 | 0 | enumeration (SubCauseCodeType) |
| `slowVehicle26` | Optional | integer | 1 | 255 | 0 | enumeration (SlowVehicleSubCauseCode) |
| `dangerousEndOfQueue27` | Optional | integer | 1 | 255 | 0 | enumeration (DangerousEndOfQueueSubCauseCode) |
| `publicTransportVehicleApproaching28` | Optional | integer | 1 | 255 | 0 | enumeration (SubCauseCodeType) |
| `dontPanic42` | Optional | integer | 1 | 255 | 0 | enumeration (SubCauseCodeType) |
| `vehicleBreakdown91` | Optional | integer | 1 | 255 | 0 | enumeration (VehicleBreakdownSubCauseCode) |
| `postCrash92` | Optional | integer | 1 | 255 | 0 | enumeration (PostCrashSubCauseCode) |
| `humanProblem93` | Optional | integer | 1 | 255 | 0 | enumeration (HumanProblemSubCauseCode) |
| `stationaryVehicle94` | Optional | integer | 1 | 255 | 0 | enumeration (StationaryVehicleSubCauseCode) |
| `emergencyVehicleApproaching95` | Optional | integer | 1 | 255 | 0 | enumeration (EmergencyVehicleApproachingSubCauseCode) |
| `hazardousLocation-DangerousCurve96` | Optional | integer | 1 | 255 | 0 | enumeration (HazardousLocation DangerousCurveSubCauseCode) |
| `collisionRisk97` | Optional | integer | 1 | 255 | 0 | enumeration (CollisionRiskSubCauseCode) |
| `signalViolation98` | Optional | integer | 1 | 255 | 0 | enumeration (SignalViolationSubCauseCode) |
| `dangerousSituation99` | Optional | integer | 1 | 255 | 0 | enumeration (DangerousSituationSubCauseCode) |
| `railwayLevelCrossing100` | Optional | integer | 1 | 255 | 0 | enumeration (RailwayLevelCrossingSubCauseCode) |
| `requestForRightOfWay` | Optional | boolean | - | - | - | emergency priority flag |
| `requestForFreeCrossingAtATrafficLight` | Optional | boolean | - | - | - | emergency priority flag |
| `trafficRule` | Optional | integer | 0 | 4 | - | traffic rule |
| `speedLimit` | Optional | integer | 1 | 255 | - | km/h |

## Notes

- Use `true` and `false` for boolean values. Numeric `0` and `1` are not treated as booleans.
- Integer fields may receive numeric JSON values; when possible, the service converts numeric values to integers and logs the conversion.
- For cause-code support, send exactly one supported cause-code field from [Enumerated.md](Enumerated.md). The field value is the sub-cause code.
- Optional fields may be removed from the outgoing CAM when they become stale or when an unavailable value is received.
- Mandatory fields may be set to their unavailable value when they become stale.

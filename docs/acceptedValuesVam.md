# VAM Accepted Values

This document describes the VAM input fields accepted by the ITS Awareness Service.

Adapters publish JSON payloads to the configured data-receiver MQTT topic. The ITS Awareness Service validates each received field before merging it into the current VAM structure. Fields with the wrong type or values outside the accepted range are ignored and logged.

For fields with an unavailable value, the unavailable value is accepted even when it is outside the normal min/max range.

Fields marked as `enumeration` use integer values whose meanings are described in [Enumerated.md](Enumerated.md). This file defines the accepted numeric ranges; [Enumerated.md](Enumerated.md) explains what each enumerated value represents.

## Payload Shape

Most fields are received as flat JSON keys:

```json
{
  "latitude": 40.2,
  "longitude": -8.1,
  "speedValue": 3.4,
  "headingValue": 90.0
}
```

Some VAM groups are represented as nested JSON objects:

```json
{
  "longitudinalAcceleration": {
    "value": 0.0,
    "confidence": 0.1
}
```

`exteriorLights` must be received as a complete nested object:

```json
{
  "exteriorLights": {
    "vehicular": {
      "lowBeamHeadlightsOn": true,
      "highBeamHeadlightsOn": false,
      "leftTurnSignalOn": false,
      "rightTurnSignalOn": false,
      "daytimeRunningLightsOn": true,
      "reverseLightOn": false,
      "fogLightOn": false,
      "parkingLightsOn": false
    },
    "vruSpecific": {
      "unavailable": false,
      "backFlashLight": true,
      "helmetLight": false,
      "armLight": false,
      "legLight": false,
      "wheelLight": false
    }
  }
}
```

## Basic Container

The VAM Basic Container uses the same basic reference-position fields as CAM.

| Field | Presence | Type | Min | Max | Unavailable | Unit / Meaning |
| --- | --- | --- | --- | --- | --- | --- |
| `stationType` | Mandatory | integer | 1 | 255 | 0 | ETSI station type |
| `latitude` | Mandatory | number | -90.0 | 90.0 | 900000001 | degrees, 7 decimal places |
| `longitude` | Mandatory | number | -180.0 | 180.0 | 1800000001 | degrees, 7 decimal places |
| `semiMajorConfidence` | Mandatory | integer | 1 | 4094 | 4095 | 0.01 metres |
| `semiMinorConfidence` | Mandatory | integer | 1 | 4094 | 4095 | 0.01 metres |
| `semiMajorOrientation` | Mandatory | number | 0.0 | 360.0 | 3601 | degrees |
| `altitudeValue` | Mandatory | number | -1000.0 | 8000.0 | 800001 | metres, 2 decimal places |
| `altitudeConfidence` | Mandatory | integer | 0 | 14 | 15 | enumeration |

## VRU High Frequency Container

| Field | Presence | Type | Min | Max | Unavailable | Unit / Meaning |
| --- | --- | --- | --- | --- | --- | --- |
| `headingValue` | Mandatory | number | 0 | 360.0 | 3601 | degrees, 1 decimal place |
| `headingConfidence` | Mandatory | number | 0.1 | 12.6 | 127 | degrees, 1 decimal place |
| `speedValue` | Mandatory | number | 0 | 163.82 | 16383 | m/s, 2 decimal places |
| `speedConfidence` | Mandatory | number | 0.01 | 12.5 | 127 | m/s, 2 decimal places |
| `longitudinalAcceleration.value` | Mandatory | number | -16.0 | 16.0 | 161 | m/s^2, 1 decimal place |
| `longitudinalAcceleration.confidence` | Mandatory | number | 0.1 | 10.1 | 102 | m/s^2, 1 decimal place |
| `curvature.value` | Optional | integer | -1023 | 1022 | 1023 | 1 / 10000 metres |
| `curvature.confidence` | Optional | integer | 0 | 6 | 7 | enumeration |
| `curvatureCalculationMode` | Optional | integer | 0 | 1 | 2 | `0` yaw-rate used, `1` yaw-rate not used |
| `yawRate.value` | Optional | number | -327.66 | 327.66 | 32767 | degrees per second, 2 decimal places |
| `yawRate.confidence` | Optional | integer | 0 | 7 | 8 | enumeration |
| `lateralAcceleration.value` | Optional | number | -16.0 | 16.0 | 161 | m/s^2, 1 decimal place |
| `lateralAcceleration.confidence` | Optional | number | 0.1 | 10.1 | 102 | m/s^2, 1 decimal place |
| `verticalAcceleration.value` | Optional | number | -16.0 | 16.0 | 161 | m/s^2, 1 decimal place |
| `verticalAcceleration.confidence` | Optional | number | 0.1 | 10.1 | 102 | m/s^2, 1 decimal place |
| `vruLanePosition` | Optional | integer | -1 | 14 | - | traffic lane position |
| `lanePosition` | Optional | integer | -1 | 14 | - | accepted alias for `vruLanePosition` |
| `environment` | Optional | integer | 0 | 255 | - | enumeration |
| `movementControl` | Optional | integer | 0 | 7 | - | enumeration |
| `orientation.value` | Optional | number | 0 | 360.0 | 3601 | degrees, 1 decimal place |
| `orientation.confidence` | Optional | integer | 1 | 126 | 127 | 0.1 degrees |
| `rollAngle.value` | Optional | number | 0 | 360.0 | 3601 | degrees |
| `rollAngle.confidence` | Optional | number | 0.1 | 12.7 | 127 | degrees |
| `deviceUsage` | Optional | integer | 0 | 15 | - | enumeration |

## VRU Low Frequency Container

`profileAndSubprofile` is created from the configured VRU characteristics, not from adapter JSON payloads.

| Field | Presence | Type | Min | Max | Unavailable | Unit / Meaning |
| --- | --- | --- | --- | --- | --- | --- |
| `profileAndSubprofile.vruProfile` | Mandatory | integer | 0 | 3 | - | enumeration |
| `profileAndSubprofile.subprofile` | Mandatory | integer | 0 | 4 | - | enumeration |
| `sizeClass` | Optional | integer | 1 | 15 | 0 | enumeration |
| `exteriorLights.vehicular.lowBeamHeadlightsOn` | Optional | boolean | - | - | - | exterior-light flag |
| `exteriorLights.vehicular.highBeamHeadlightsOn` | Optional | boolean | - | - | - | exterior-light flag |
| `exteriorLights.vehicular.leftTurnSignalOn` | Optional | boolean | - | - | - | exterior-light flag |
| `exteriorLights.vehicular.rightTurnSignalOn` | Optional | boolean | - | - | - | exterior-light flag |
| `exteriorLights.vehicular.daytimeRunningLightsOn` | Optional | boolean | - | - | - | exterior-light flag |
| `exteriorLights.vehicular.reverseLightOn` | Optional | boolean | - | - | - | exterior-light flag |
| `exteriorLights.vehicular.fogLightOn` | Optional | boolean | - | - | - | exterior-light flag |
| `exteriorLights.vehicular.parkingLightsOn` | Optional | boolean | - | - | - | exterior-light flag |
| `exteriorLights.vruSpecific.unavailable` | Optional | boolean | - | - | - | VRU-specific light flag |
| `exteriorLights.vruSpecific.backFlashLight` | Optional | boolean | - | - | - | VRU-specific light flag |
| `exteriorLights.vruSpecific.helmetLight` | Optional | boolean | - | - | - | VRU-specific light flag |
| `exteriorLights.vruSpecific.armLight` | Optional | boolean | - | - | - | VRU-specific light flag |
| `exteriorLights.vruSpecific.legLight` | Optional | boolean | - | - | - | VRU-specific light flag |
| `exteriorLights.vruSpecific.wheelLight` | Optional | boolean | - | - | - | VRU-specific light flag |

## Notes

- Use `true` and `false` for boolean values. 
- Integer fields may receive numeric JSON values; when possible, the service converts numeric values to integers and logs the conversion.
- Optional fields may be removed from the outgoing VAM when they become stale or when an unavailable value is received.
- Mandatory fields may be set to their unavailable value when they become stale.
- The VAM Motion Prediction Container is not supported yet.

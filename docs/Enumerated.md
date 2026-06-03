# ITS Awareness Service Enumerated Values

This document describes the integer enumerations used by the ITS Awareness Service.

The accepted numeric ranges for CAM and VAM input fields are documented in [AcceptedValuesCam.md](AcceptedValuesCam.md) and [AcceptedValuesVam.md](AcceptedValuesVam.md). This file explains the meaning of fields marked as `enumeration` in those accepted-value references.

## Index

- [Station Type](#station-type)
- [Altitude Confidence](#altitude-confidence)
- [Vehicle Length Confidence Indication](#vehicle-length-confidence-indication)
- [Curvature Confidence](#curvature-confidence)
- [Yaw Rate Confidence](#yaw-rate-confidence)
- [Vehicle Role](#vehicle-role)
- [Dangerous Goods Basic](#dangerous-goods-basic)
- [Roadworks Container Sub Cause Code](#roadworks-container-sub-cause-code)
- [Traffic Rule](#traffic-rule)
- [VRU Environment](#vru-environment)
- [VRU Movement Control](#vru-movement-control)
- [VRU Device Usage](#vru-device-usage)
- [VRU Profile](#vru-profile)
- [VRU Sub-Profile: Pedestrian](#vru-sub-profile-pedestrian)
- [VRU Sub-Profile: Bicyclist and Light VRU Vehicle](#vru-sub-profile-bicyclist-and-light-vru-vehicle)
- [VRU Sub-Profile: Motorcyclist](#vru-sub-profile-motorcyclist)
- [VRU Sub-Profile: Animal](#vru-sub-profile-animal)
- [VRU Size Class](#vru-size-class)
- [Cause Codes and Sub Cause Codes](#cause-codes-and-sub-cause-codes)

Cause-code details:

- [Supported Cause Codes](#supported-cause-codes)
- [Generic SubCauseCodeType](#generic-subcausecodetype)
- [Cause-Specific Sub Cause Codes](#cause-specific-sub-cause-codes)
- [trafficCondition1](#trafficcondition1)
- [accident2](#accident2)
- [roadworks3](#roadworks3)
- [adhesion6](#adhesion6)
- [hazardousLocation-SurfaceCondition9](#hazardouslocation-surfacecondition9)
- [hazardousLocation-ObstacleOnTheRoad10](#hazardouslocation-obstacleontheroad10)
- [hazardousLocation-AnimalOnTheRoad11](#hazardouslocation-animalontheroad11)
- [humanPresenceOnTheRoad12](#humanpresenceontheroad12)
- [wrongWayDriving14](#wrongwaydriving14)
- [rescueRecoveryAndMaintenanceWorkInProgress15](#rescuerecoveryandmaintenanceworkinprogress15)
- [adverseWeatherCondition-Wind17](#adverseweathercondition-wind17)
- [adverseWeatherCondition-Visibility18](#adverseweathercondition-visibility18)
- [adverseWeatherCondition-Precipitation19](#adverseweathercondition-precipitation19)
- [slowVehicle26](#slowvehicle26)
- [dangerousEndOfQueue27](#dangerousendofqueue27)
- [vehicleBreakdown91](#vehiclebreakdown91)
- [postCrash92](#postcrash92)
- [humanProblem93](#humanproblem93)
- [stationaryVehicle94](#stationaryvehicle94)
- [emergencyVehicleApproaching95](#emergencyvehicleapproaching95)
- [hazardousLocation-DangerousCurve96](#hazardouslocation-dangerouscurve96)
- [collisionRisk97](#collisionrisk97)
- [signalViolation98](#signalviolation98)
- [dangerousSituation99](#dangeroussituation99)
- [railwayLevelCrossing100](#railwaylevelcrossing100)

## Station Type

| Value | Meaning |
| --- | --- |
| 0 | unknown |
| 1 | pedestrian |
| 2 | cyclist |
| 3 | moped |
| 4 | motorcycle |
| 5 | passengerCar |
| 6 | bus |
| 7 | lightTruck |
| 8 | heavyTruck |
| 9 | trailer |
| 10 | specialVehicles |
| 11 | tram |
| 12 | lightVruVehicle |
| 13 | animal |
| 14 | reserved |
| 15 | roadSideUnit |
| 16-255 | reserved |

## Altitude Confidence

| Value | Name | Meaning |
| --- | --- | --- |
| 0 | alt-000-01 | Confidence is less than or equal to 0.01 m. |
| 1 | alt-000-02 | Confidence is less than or equal to 0.02 m and greater than 0.01 m. |
| 2 | alt-000-05 | Confidence is less than or equal to 0.05 m and greater than 0.02 m. |
| 3 | alt-000-10 | Confidence is less than or equal to 0.1 m and greater than 0.05 m. |
| 4 | alt-000-20 | Confidence is less than or equal to 0.2 m and greater than 0.1 m. |
| 5 | alt-000-50 | Confidence is less than or equal to 0.5 m and greater than 0.2 m. |
| 6 | alt-001-00 | Confidence is less than or equal to 1 m and greater than 0.5 m. |
| 7 | alt-002-00 | Confidence is less than or equal to 2 m and greater than 1 m. |
| 8 | alt-005-00 | Confidence is less than or equal to 5 m and greater than 2 m. |
| 9 | alt-010-00 | Confidence is less than or equal to 10 m and greater than 5 m. |
| 10 | alt-020-00 | Confidence is less than or equal to 20 m and greater than 10 m. |
| 11 | alt-050-00 | Confidence is less than or equal to 50 m and greater than 20 m. |
| 12 | alt-100-00 | Confidence is less than or equal to 100 m and greater than 50 m. |
| 13 | alt-200-00 | Confidence is less than or equal to 200 m and greater than 100 m. |
| 14 | outOfRange | Confidence is greater than 200 m. |
| 15 | unavailable | Confidence is unavailable. |

## Vehicle Length Confidence Indication

| Value | Meaning |
| --- | --- |
| 0 | noTrailerPresent |
| 1 | trailerWithKnownLength |
| 2 | trailerWithUnknownLength |
| 3 | trailerWithUnknownLengthOutOfRange |
| 4 | unavailable |

## Curvature Confidence

This value represents the estimated absolute accuracy range of a curvature value with a confidence level of 95%.

| Value | Name | Meaning |
| --- | --- | --- |
| 0 | onePerMeter-0-00002 | Confidence is less than or equal to 0.00002 m^-1. |
| 1 | onePerMeter-0-0001 | Confidence is less than or equal to 0.0001 m^-1 and greater than 0.00002 m^-1. |
| 2 | onePerMeter-0-0005 | Confidence is less than or equal to 0.0005 m^-1 and greater than 0.0001 m^-1. |
| 3 | onePerMeter-0-002 | Confidence is less than or equal to 0.002 m^-1 and greater than 0.0005 m^-1. |
| 4 | onePerMeter-0-01 | Confidence is less than or equal to 0.01 m^-1 and greater than 0.002 m^-1. |
| 5 | onePerMeter-0-1 | Confidence is less than or equal to 0.1 m^-1 and greater than 0.01 m^-1. |
| 6 | outOfRange | Confidence is greater than 0.1 m^-1. |
| 7 | unavailable | Confidence is unavailable. |

## Yaw Rate Confidence

This value represents the estimated accuracy of a yaw-rate value with a default confidence level of 95%.

| Value | Name | Meaning |
| --- | --- | --- |
| 0 | degSec-000-01 | Confidence is less than or equal to 0.01 degree/s. |
| 1 | degSec-000-05 | Confidence is less than or equal to 0.05 degree/s and greater than 0.01 degree/s. |
| 2 | degSec-000-10 | Confidence is less than or equal to 0.1 degree/s and greater than 0.05 degree/s. |
| 3 | degSec-001-00 | Confidence is less than or equal to 1 degree/s and greater than 0.1 degree/s. |
| 4 | degSec-005-00 | Confidence is less than or equal to 5 degree/s and greater than 1 degree/s. |
| 5 | degSec-010-00 | Confidence is less than or equal to 10 degree/s and greater than 5 degree/s. |
| 6 | degSec-100-00 | Confidence is less than or equal to 100 degree/s and greater than 10 degree/s. |
| 7 | outOfRange | Confidence is greater than 100 degree/s. |
| 8 | unavailable | Confidence is unavailable. |

## Vehicle Role

| Value | Meaning |
| --- | --- |
| 0 | default |
| 1 | publicTransport |
| 2 | specialTransport |
| 3 | dangerousGoods |
| 4 | roadWork |
| 5 | rescue |
| 6 | emergency |
| 7 | safetyCar |
| 8 | agriculture |
| 9 | commercial |
| 10 | military |
| 11 | roadOperator |
| 12 | taxi |
| 13 | reserved1 |
| 14 | reserved2 |
| 15 | reserved3 |

## Dangerous Goods Basic

| Value | Meaning |
| --- | --- |
| 0 | explosives1 |
| 1 | explosives2 |
| 2 | explosives3 |
| 3 | explosives4 |
| 4 | explosives5 |
| 5 | explosives6 |
| 6 | flammableGases |
| 7 | nonFlammableGases |
| 8 | toxicGases |
| 9 | flammableLiquids |
| 10 | flammableSolids |
| 11 | substancesLiableToSpontaneousCombustion |
| 12 | substancesEmittingFlammableGasesUponContactWithWater |
| 13 | oxidizingSubstances |
| 14 | organicPeroxides |
| 15 | toxicSubstances |
| 16 | infectiousSubstances |
| 17 | radioactiveMaterial |
| 18 | corrosiveSubstances |
| 19 | miscellaneousDangerousSubstances |

## Roadworks Container Sub Cause Code

Used by the CAM roadworks special vehicle container field `roadworksSubCauseCode`. This is separate from the DENM-style cause-code sub-cause fields documented in [Cause Codes and Sub Cause Codes](#cause-codes-and-sub-cause-codes).

| Value | Meaning |
| --- | --- |
| 0 | unavailable |
| 1 | majorRoadworks |
| 2 | roadMarkingWork |
| 3 | slowMovingRoadMaintenance |
| 4 | shortTermStationaryRoadworks |
| 5 | streetCleaning |
| 6 | winterService |
| 7-255 | reserved |

## Traffic Rule

| Value | Meaning |
| --- | --- |
| 0 | noPassing |
| 1 | noPassingForTrucks |
| 2 | passToRight |
| 3 | passToLeft |
| 4 | reserved |

## VRU Environment

| Value | Meaning |
| --- | --- |
| 0 | unavailable |
| 1 | intersectionCrossing |
| 2 | zebraCrossing |
| 3 | sidewalk |
| 4 | cycleLane |
| 5 | busLane |
| 6 | sharedLane |
| 7-255 | reserved |

## VRU Movement Control

| Value | Meaning |
| --- | --- |
| 0 | unavailable |
| 1 | braking |
| 2 | hardBraking |
| 3 | stopPedaling |
| 4 | brakingAndStopPedaling |
| 5 | hardBrakingAndStopPedaling |
| 6 | noReaction |
| 7 | reserved |

## VRU Device Usage

| Value | Meaning |
| --- | --- |
| 0 | unavailable |
| 1 | other |
| 2 | idle |
| 3 | listeningToAudio |
| 4 | typing |
| 5 | calling |
| 6 | playingGames |
| 7 | reading |
| 8 | viewing |
| 9-15 | reserved |

## VRU Profile

| Value | Meaning |
| --- | --- |
| 0 | pedestrian |
| 1 | bicyclistAndLightVruVehicle |
| 2 | motorcyclist |
| 3 | animal |

## VRU Sub-Profile: Pedestrian

| Value | Meaning |
| --- | --- |
| 0 | unavailable |
| 1 | ordinary-pedestrian |
| 2 | road-worker |
| 3 | first-responder |
| 4 | reserved |

## VRU Sub-Profile: Bicyclist and Light VRU Vehicle

| Value | Meaning |
| --- | --- |
| 0 | unavailable |
| 1 | bicyclist |
| 2 | wheelchair-user |
| 3 | horse-and-rider |
| 4 | rollerskater |
| 5 | e-scooter |
| 6 | personal-transporter |
| 7 | pedelec |
| 8 | speed-pedelec |
| 9-15 | reserved |

## VRU Sub-Profile: Motorcyclist

| Value | Meaning |
| --- | --- |
| 0 | unavailable |
| 1 | moped |
| 2 | motorcycle |
| 3 | motorcycle-and-sidecar-right |
| 4 | motorcycle-and-sidecar-left |
| 5-15 | reserved |

## VRU Sub-Profile: Animal

| Value | Meaning |
| --- | --- |
| 0 | unavailable |
| 1 | wild-animal |
| 2 | farm-animal |
| 3 | service-animal |
| 4-15 | reserved |

## VRU Size Class

| Value | Meaning |
| --- | --- |
| 0 | unavailable |
| 1 | low |
| 2 | medium |
| 3 | high |
| 4-15 | reserved |

## Cause Codes and Sub Cause Codes

CAM special vehicle incident indications use DENM-style cause-code field names. In the adapter payload, send exactly one supported cause-code field. The field name identifies the cause code, and the integer value is the sub-cause code.

Example:

```json
{
  "accident2": 4
}
```

The service currently validates that exactly one supported cause-code field is present and that its sub-cause value is an integer in the generic `SubCauseCodeType` range `[0, 255]`. The cause-specific tables below document the meaning of those values.

### Supported Cause Codes

| Payload field | Cause code | Group |
| --- | --- | --- |
| `trafficCondition1` | 1 | traffic condition |
| `accident2` | 2 | accident |
| `roadworks3` | 3 | roadworks |
| `detectedRoadworks4` | 4 | detected roadworks |
| `impassability5` | 5 | impassability |
| `adhesion6` | 6 | adverse weather condition: adhesion |
| `aquaplaning7` | 7 | adverse weather condition: aquaplaning |
| `hazardousLocation-SurfaceCondition9` | 9 | hazardous location: surface condition |
| `hazardousLocation-ObstacleOnTheRoad10` | 10 | hazardous location: obstacle on the road |
| `hazardousLocation-AnimalOnTheRoad11` | 11 | hazardous location: animal on the road |
| `humanPresenceOnTheRoad12` | 12 | human presence on the road |
| `wrongWayDriving14` | 14 | wrong way driving |
| `rescueRecoveryAndMaintenanceWorkInProgress15` | 15 | rescue, recovery, and maintenance work in progress |
| `adverseWeatherCondition-Wind17` | 17 | adverse weather condition: wind |
| `adverseWeatherCondition-Visibility18` | 18 | adverse weather condition: visibility |
| `adverseWeatherCondition-Precipitation19` | 19 | adverse weather condition: precipitation |
| `violence20` | 20 | violence |
| `slowVehicle26` | 26 | slow vehicle |
| `dangerousEndOfQueue27` | 27 | dangerous end of queue |
| `publicTransportVehicleApproaching28` | 28 | public transport vehicle approaching |
| `dontPanic42` | 42 | do not panic |
| `vehicleBreakdown91` | 91 | vehicle breakdown |
| `postCrash92` | 92 | post crash |
| `humanProblem93` | 93 | human problem |
| `stationaryVehicle94` | 94 | stationary vehicle |
| `emergencyVehicleApproaching95` | 95 | emergency vehicle approaching |
| `hazardousLocation-DangerousCurve96` | 96 | hazardous location: dangerous curve |
| `collisionRisk97` | 97 | collision risk |
| `signalViolation98` | 98 | signal violation |
| `dangerousSituation99` | 99 | dangerous situation |
| `railwayLevelCrossing100` | 100 | railway level crossing |

### Generic SubCauseCodeType

| Value | Meaning |
| --- | --- |
| 0 | unavailable |
| 1-255 | cause-specific sub-cause value |

For supported cause-code fields without a cause-specific table below, use the generic `SubCauseCodeType` meaning until a specific table is documented.

### Cause-Specific Sub Cause Codes

#### trafficCondition1

| Value | Meaning |
| --- | --- |
| 0 | unavailable |
| 1 | increasedVolumeOfTraffic |
| 2 | trafficJamSlowlyIncreasing |
| 3 | trafficJamIncreasing |
| 4 | trafficJamStronglyIncreasing |
| 5 | trafficStationary |
| 6 | trafficJamSlightlyDecreasing |
| 7 | trafficJamDecreasing |
| 8 | trafficJamStronglyDecreasing |
| 9-255 | reserved |

#### accident2

| Value | Meaning |
| --- | --- |
| 0 | unavailable |
| 1 | multiVehicleAccident |
| 2 | heavyAccident |
| 3 | accidentInvolvingLorry |
| 4 | accidentInvolvingBus |
| 5 | accidentInvolvingHazardousMaterials |
| 6 | accidentOnOppositeLane |
| 7 | unsecuredAccident |
| 8 | assistanceRequested |
| 9-255 | reserved |

#### roadworks3

| Value | Meaning |
| --- | --- |
| 0 | unavailable |
| 1 | majorRoadworks |
| 2 | roadMarkingWork |
| 3 | slowMovingRoadMaintenance |
| 4 | shortTermStationaryRoadworks |
| 5 | streetCleaning |
| 6 | winterService |
| 7-255 | reserved |

#### adhesion6

| Value | Meaning |
| --- | --- |
| 0 | unavailable |
| 1 | heavyFrostOnRoad |
| 2 | fuelOnRoad |
| 3 | mudOnRoad |
| 4 | snowOnRoad |
| 5 | iceOnRoad |
| 6 | blackIceOnRoad |
| 7 | oilOnRoad |
| 8 | looseChippings |
| 9 | instantBlackIce |
| 10 | roadsSalted |
| 11-255 | reserved |

#### hazardousLocation-SurfaceCondition9

| Value | Meaning |
| --- | --- |
| 0 | unavailable |
| 1 | rockfalls |
| 2 | earthquakeDamage |
| 3 | sewerCollapse |
| 4 | subsidence |
| 5 | snowDrifts |
| 6 | stormDamage |
| 7 | burstPipe |
| 8 | volcanoEruption |
| 9 | fallingIce |
| 10 | fire |
| 11-255 | reserved |

#### hazardousLocation-ObstacleOnTheRoad10

| Value | Meaning |
| --- | --- |
| 0 | unavailable |
| 1 | shedLoad |
| 2 | partsOfVehicles |
| 3 | partsOfTyres |
| 4 | bigObjects |
| 5 | fallenTrees |
| 6 | hubCaps |
| 7 | waitingVehicles |
| 8-255 | reserved |

#### hazardousLocation-AnimalOnTheRoad11

| Value | Meaning |
| --- | --- |
| 0 | unavailable |
| 1 | wildAnimals |
| 2 | herdOfAnimals |
| 3 | smallAnimals |
| 4 | largeAnimals |
| 5-255 | reserved |

#### humanPresenceOnTheRoad12

| Value | Meaning |
| --- | --- |
| 0 | unavailable |
| 1 | childrenOnRoadway |
| 2 | cyclistOnRoadway |
| 3 | motorcyclistOnRoadway |
| 4-255 | reserved |

#### wrongWayDriving14

| Value | Meaning |
| --- | --- |
| 0 | unavailable |
| 1 | wrongLane |
| 2 | wrongDirection |
| 3-255 | reserved |

#### rescueRecoveryAndMaintenanceWorkInProgress15

| Value | Meaning |
| --- | --- |
| 0 | unavailable |
| 1 | emergencyVehicles |
| 2 | rescueHelicopterLanding |
| 3 | policeActivityOngoing |
| 4 | medicalEmergencyOngoing |
| 5 | childAbductionInProgress |
| 6-255 | reserved |

#### adverseWeatherCondition-Wind17

| Value | Meaning |
| --- | --- |
| 0 | unavailable |
| 1 | strongWinds |
| 2 | damagingHail |
| 3 | hurricane |
| 4 | thunderstorm |
| 5 | tornado |
| 6 | blizzard |
| 7-255 | reserved |

#### adverseWeatherCondition-Visibility18

| Value | Meaning |
| --- | --- |
| 0 | unavailable |
| 1 | fog |
| 2 | smoke |
| 3 | heavySnowfall |
| 4 | heavyRain |
| 5 | heavyHail |
| 6 | lowSunGlare |
| 7 | sandstorms |
| 8 | swarmsOfInsects |
| 9-255 | reserved |

#### adverseWeatherCondition-Precipitation19

| Value | Meaning |
| --- | --- |
| 0 | unavailable |
| 1 | heavyRain |
| 2 | heavySnowfall |
| 3 | softHail |
| 4-255 | reserved |

#### slowVehicle26

| Value | Meaning |
| --- | --- |
| 0 | unavailable |
| 1 | maintenanceVehicle |
| 2 | vehiclesSlowingToLookAtAccident |
| 3 | abnormalLoad |
| 4 | abnormalWideLoad |
| 5 | convoy |
| 6 | snowplough |
| 7 | deicing |
| 8 | saltingVehicles |
| 9-255 | reserved |

#### dangerousEndOfQueue27

| Value | Meaning |
| --- | --- |
| 0 | unavailable |
| 1 | suddenEndOfQueue |
| 2 | queueOverHill |
| 3 | queueAroundBend |
| 4 | queueInTunnel |
| 5-255 | reserved |

#### vehicleBreakdown91

| Value | Meaning |
| --- | --- |
| 0 | unavailable |
| 1 | lackOfFuel |
| 2 | lackOfBatteryPower |
| 3 | engineProblem |
| 4 | transmissionProblem |
| 5 | engineCoolingProblem |
| 6 | brakingSystemProblem |
| 7 | steeringProblem |
| 8 | tyrePuncture |
| 9 | tyrePressureProblem |
| 10 | vehicleOnFire |
| 11-255 | reserved |

#### postCrash92

| Value | Meaning |
| --- | --- |
| 0 | unavailable |
| 1 | accidentWithoutECallTriggered |
| 2 | accidentWithECallManuallyTriggered |
| 3 | accidentWithECallAutomaticallyTriggered |
| 4 | accidentWithECallTriggeredWithoutAccessToCellularNetwork |
| 5-255 | reserved |

#### humanProblem93

| Value | Meaning |
| --- | --- |
| 0 | unavailable |
| 1 | glycemiaProblem |
| 2 | heartProblem |
| 3-255 | reserved |

#### stationaryVehicle94

| Value | Meaning |
| --- | --- |
| 0 | unavailable |
| 1 | humanProblem |
| 2 | vehicleBreakdown |
| 3 | postCrash |
| 4 | publicTransportStop |
| 5 | carryingDangerousGoods |
| 6 | vehicleOnFire |
| 7-255 | reserved |

#### emergencyVehicleApproaching95

| Value | Meaning |
| --- | --- |
| 0 | unavailable |
| 1 | emergencyVehicleApproaching |
| 2 | prioritizedVehicleApproaching |
| 3-255 | reserved |

#### hazardousLocation-DangerousCurve96

| Value | Meaning |
| --- | --- |
| 0 | unavailable |
| 1 | dangerousLeftTurnCurve |
| 2 | dangerousRightTurnCurve |
| 3 | multipleCurvesStartingWithUnknownTurningDirection |
| 4 | multipleCurvesStartingWithLeftTurn |
| 5 | multipleCurvesStartingWithRightTurn |
| 6-255 | reserved |

#### collisionRisk97

| Value | Meaning |
| --- | --- |
| 0 | unavailable |
| 1 | longitudinalCollisionRisk |
| 2 | crossingCollisionRisk |
| 3 | lateralCollisionRisk |
| 4 | vulnerableRoadUser |
| 5-255 | reserved |

#### signalViolation98

| Value | Meaning |
| --- | --- |
| 0 | unavailable |
| 1 | stopSignViolation |
| 2 | trafficLightViolation |
| 3 | turningRegulationViolation |
| 4-255 | reserved |

#### dangerousSituation99

| Value | Meaning |
| --- | --- |
| 0 | unavailable |
| 1 | emergencyElectronicBrakeEngaged |
| 2 | preCrashSystemEngaged |
| 3 | espEngaged |
| 4 | absEngaged |
| 5 | aebEngaged |
| 6 | brakeWarningEngaged |
| 7 | collisionRiskWarningEngaged |
| 8-255 | reserved |

#### railwayLevelCrossing100

| Value | Meaning |
| --- | --- |
| 0 | unavailable |
| 1 | doNotCrossAbnormalSituation |
| 2 | closed |
| 3 | unguarded |
| 4 | nominal |
| 5-255 | reserved |

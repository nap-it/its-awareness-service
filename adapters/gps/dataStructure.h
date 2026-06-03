#ifndef DATASTRUCTURES_H
#define DATASTRUCTURES_H

#include <string>

#define LATITUDE_UNAVAILABLE 900000001                  ///< Value defined by the ETSI to identify unavailability of the Latitude Value
#define LONGITUDE_UNAVAILABLE 1800000001                ///< Value defined by the ETSI to identify unavailability of the Longitude Value
#define SPEED_UNAVAILABLE 16383                         ///< Value defined by the ETSI to identify unavailability of the Speed Value
#define HEADING_UNAVAILABLE 3601                        ///< Value defined by the ETSI to identify unavailability of the Heading Value
#define YAW_RATE_UNAVAILABLE 32767                      ///< Value defined by the ETSI to identify unavailability of the Yaw Rate Value
#define ALTITUDE_UNAVAILABLE 800001                     ///< Value defined by the ETSI to identify unavailability of the Altitude Value


/**
 * @class GPSInfo
 * @brief Holds information obtain by the GPS to populate the CAM fields
 */
class GPSInfo
{
public:
    double latitude;  ///< Latitude value in degrees
    double longitude; ///< Longitude value in degrees
    double altitude;  ///< Altitude value in meters
    double speed;     ///< Speed value in m/s
    double heading;   ///< Heading value in degrees
    double yawRate;   ///< Yaw Rate value in degrees

    /**
     * @brief Constructor initializes CamInfo attributes to default values (value representing unavailable).
     */
    GPSInfo()
    {
        resetFields();
    }

    /**
     * @brief Puts all CamInfo attributes to default values (value representing unavailable).
     */
    void resetFields()
    {
        latitude = LATITUDE_UNAVAILABLE;
        longitude = LONGITUDE_UNAVAILABLE;
        altitude = ALTITUDE_UNAVAILABLE;
        speed = SPEED_UNAVAILABLE;
        heading = HEADING_UNAVAILABLE;
        yawRate = YAW_RATE_UNAVAILABLE;
    }
};

/**
 * @struct GPSServerConfig
 * @brief Configuration parameters for connecting to a GPS.
 */
struct GPSConfig
{
    std::string host;  ///< GPS host address
    std::string port;  ///< GPS port number
};

#endif // DATASTRUCTURES_H

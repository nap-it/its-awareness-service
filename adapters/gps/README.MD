## GPS Adapter

The GPS Adapter collects live position data from gpsd and publishes the obtained values to the ITS Awareness Service over MQTT.


## Data Flow

```text
gpsd
        |
        v
GPS Adapter
  - reads latitude, longitude, altitude, speed, and heading from gpsd
  - publishes the read information over MQTT
        |
        v
ITS Awareness Service
  - receives the GPS Adapter MQTT message
```


### Published Output

The adapter publishes a JSON object compatible with the ITS Awareness Service receiver field names.

Example output:

```json
{
  "latitude": 40.07128,
  "longitude": -8.405,
  "altitudeValue": 10.1,
  "altitudeConfidence": 15,
  "speedValue": 12.5,
  "headingValue": 90
}
```

### Configuration

Runtime configuration is loaded from `config.ini`.

| Section | Key | Description |
| --- | --- | --- |
| `[gps-adapter]` | `host` | MQTT broker host. |
| `[gps-adapter]` | `port` | MQTT broker port. |
| `[gps-adapter]` | `topic_publish` | MQTT topic where ITS Awareness Service-compatible data is published. |
| `[gps-adapter]` | `client_id` | MQTT client identifier used by the adapter. |
| `[gpsd]` | `host` | gpsd host. |
| `[gpsd]` | `port` | gpsd port. |
| `[spdlog]` | `level` | Logging level used by the adapter. |

```ini
[gps-adapter]
host = 127.0.0.1
port = 1883
topic_publish = messenger/adapters
client_id = gps-adapter

[gpsd]
host = localhost
port = 2947

[spdlog]
level=debug

```
## Running With Docker Compose

Using the image already present in the repository:

```sh
docker compose up
```

## Operational Notes

- The adapter waits for the MQTT connection before processing GPS data.
- The adapter connects to gpsd using the `[gpsd]` host and port from `config.ini`.
- The adapter waits until gpsd provides a valid GPS fix before publishing messages.
- A GPS fix is considered valid when latitude and longitude are available.
- If gpsd does not provide valid data during an update, the adapter skips that publish cycle.
- `altitudeConfidence` is currently published as the fixed unavailable value when altitude is present.
- The process handles `SIGINT` and `SIGTERM` so it can stop cleanly.
- Message range validation and unavailable-value handling are centralized in the ITS Awareness Service.

## Fixed Path Adapter

The Fixed Path Adapter publishes a predefined sequence of vehicle dynamics values to the ITS Awareness Service over MQTT.

It is useful when replaying a simple route, or when testing the ITS Awareness Service without connecting a live data source.

## Data Flow

```text
Dynamics.txt
        |
        v
Fixed Path Adapter
  - reads latitude, longitude, speed, and heading from the configured file
  - iterates over the configured points
  - publishes each point over MQTT
        |
        v
ITS Awareness Service
  - receives the Fixed Path Adapter MQTT message
```

## Expected Input

The adapter expects a file with the following values separated by commas or whitespace:

| Field | Unit | Required | Description |
| --- | --- | --- | --- |
| `latitude` | degrees | yes | Vehicle latitude. |
| `longitude` | degrees | yes | Vehicle longitude. |
| `speed` | m/s | yes | Vehicle speed. |
| `heading` | degrees | yes | Vehicle heading. |


Example input (dynamics.txt):

```txt
40.07128, -8.405, 12.5, 90
40.07128, -8.405, 12, 90
40.07128, -8.405, 12, 95
```

Empty lines and lines starting with `#` are ignored.

### Published Output

The adapter publishes a JSON object compatible with the ITS Awareness Service receiver field names.

Example output:

```json
{
  "latitude": 40.07128,
  "longitude": -8.405,
  "speedValue": 12.5,
  "headingValue": 90
}
```


### Configuration

Runtime configuration is loaded from `config.ini`.

| Section | Key | Description |
| --- | --- | --- |
| `[fixed-path]` | `host` | MQTT broker host. |
| `[fixed-path]` | `port` | MQTT broker port. |
| `[fixed-path]` | `topic_publish` | MQTT topic where ITS Awareness Service-compatible data is published. |
| `[fixed-path]` | `client_id` | MQTT client identifier used by the adapter. |
| `[fixed-path]` | `sending_interval_ms` | Interval between consecutive MQTT messages (in ms). |
| `[fixed-path]` | `file_data` | Name or path of the file with the fixed-path data. |
| `[spdlog]` | `level` | Logging level used by the adapter. |

Example:

```ini
[fixed-path]
host = 127.0.0.1
port = 1883
topic_publish = messenger/adapters
client_id = fixed-path-adapter
sending_interval_ms = 1000
file_data = dynamics.txt

[spdlog]
level=info
```

## Running With Docker Compose

Using the image already present in the repository:

```sh
docker compose up
```

## Operational Notes

- The adapter waits for the MQTT connection before publishing data.
- The fixed-path file is read once when the adapter starts.
- The adapter publishes one point every `sending_interval_ms` milliseconds.
- After the last point is published, the adapter starts again from the first point.
- If the configured file cannot be opened, or if no valid points are loaded, the adapter logs an error and stops the sender loop.
- Message range validation and unavailable-value handling are centralized in the ITS Awareness Service.

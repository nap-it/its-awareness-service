## RSU Adapter

The RSU Adapter publishes a fixed RSU position to the ITS Awareness Service over MQTT.

It reads the RSU latitude and longitude from `info.ini` and publishes the same position periodically. RSU position is static and does not need to be collected from an external positioning source.

## Data Flow

```text
info.ini
        |
        v
RSU Adapter
  - reads latitude and longitude from info.ini
  - publishes the RSU position periodically over MQTT
        |
        v
ITS Awareness Service
  - receives the RSU Adapter MQTT message
```

## Expected Input

The adapter expects `info.ini` to contain the RSU position under the `[mobility]` section:

| Section | Key | Description |
| --- | --- | --- |
| `[mobility]` | `latitude` | RSU latitude in degrees. |
| `[mobility]` | `longitude` | RSU longitude in degrees. |

Example input (info.ini):

```ini
[mobility]
latitude = 40.634724
longitude = -8.660401
```

### Published Output

The adapter publishes a JSON object compatible with the ITS Awareness Service receiver field names.

Example output:

```json
{
  "latitude": 40.634724,
  "longitude": -8.660401
}
```


### Configuration

Runtime configuration is loaded from `config.ini`.

| Section | Key | Description |
| --- | --- | --- |
| `[rsu-adapter]` | `host` | MQTT broker host. |
| `[rsu-adapter]` | `port` | MQTT broker port. |
| `[rsu-adapter]` | `client_id` | MQTT client identifier used by the adapter (optional). |
| `[rsu-adapter]` | `topic_publish` | MQTT topic where ITS Awareness Service-compatible data is published. |
| `[rsu-adapter]` | `sending_interval_ms` | Interval between consecutive MQTT messages, in milliseconds. |
| `[spdlog]` | `level` | Logging level used by the adapter. |

Example:

```ini
[rsu-adapter]
host = 127.0.0.1
port = 1883
topic_publish = messenger/adapters
client_id = rsu-adapter
sending_interval_ms = 1000

[spdlog]
level=info
```

## Running With Docker Compose

Using the image already present in the repository:

```sh
docker compose up
```

## Operational Notes

- The adapter waits for the MQTT connection before publishing RSU data.
- `info.ini` is read once when the adapter starts.
- The adapter publishes one RSU position every `sending_interval_ms` milliseconds.
- The published message contains only `latitude` and `longitude`.
- The locaotion of the `info.ini` is defined in the `docker-compose.yml`
- If `info.ini` cannot be loaded, or if `latitude` or `longitude` is missing or invalid, the adapter logs an error and stops.
- The process handles `SIGINT` and `SIGTERM` so it can stop cleanly.
- Message range validation and unavailable-value handling are centralized in the ITS Awareness Service.

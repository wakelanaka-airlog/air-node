# air-node

Sensor node firmware for wakelanaka-airlog: an ESP32 reading an SCD41 CO2/temperature/humidity sensor and publishing
readings over MQTT.

## Layout

- `src/` — hardware-agnostic logic, platform-independent C++, grouped by
  role: `state_machine/` (the GoF-State-pattern node logic), `interfaces/`
  (hardware-agnostic ports: `Sensor`, `Publisher`, `CommandSource`, `Clock`,
  `Logger`, `I2cBus`, `Delay`, `Measurement`, `CalibrationRequest`,
  `CalibrationResult`), `sensor/` (the SCD41 driver), `mqtt/` (topic names
  and payload formatting/parsing), `logging/`
  (the `FilteringLogger`, see Development mode below). Code under
  `src/platform/esp32/` may use ESP-IDF headers and is excluded from the
  host build below.
- `tests/` — GoogleTest unit tests for `src/`.
- `firmware/` — the ESP-IDF project that builds the actual firmware image for
  the esp32. Its `main/` component is the entry point (`app_main`)
  and wires the shared `src/` logic to real ESP32/SCD41/MQTT hardware.

Two independent CMake projects, since ESP-IDF's cross-compiling toolchain
can't link against a host GoogleTest build:

## Building & testing the logic (host)

```sh
cmake -S . -B cmake-build-debug
cmake --build cmake-build-debug
ctest --test-dir cmake-build-debug
```

## Wiring

The SCD41 connects to the node over I2C. Two boards are in use; the
firmware picks the right pins from the chip it's built for
(`idf.py set-target`):

| SCD41 pin | ESP-WROOM-32E dev board (`esp32`) | Seeed Studio XIAO ESP32-C3 (`esp32c3`) |
|-----------|-----------------------------------|----------------------------------------|
| SDA       | GPIO21                            | D4 (GPIO6)                             |
| SCL       | GPIO22                            | D5 (GPIO7)                             |
| VDD / VIN | 3V3                               | 3V3                                    |
| GND       | GND                               | GND                                    |

The pins are `NODE_I2C_SDA_GPIO`/`NODE_I2C_SCL_GPIO` in `idf.py menuconfig`
(`main/Kconfig.projbuild`) if a board is wired differently.

- **ESP32:** GPIO21/22 are the conventional default I2C pins on ESP32 dev
  boards (most silkscreen them as `SDA`/`SCL`). GPIO6-11 are *not* usable
  for anything - they're wired internally to the module's SPI flash - and
  GPIO34-39 are input-only.
- **XIAO ESP32-C3:** D4/D5 are the board's I2C pins. Attach the U.FL Wi-Fi
  antenna, otherwise reception is very weak. `sdkconfig.defaults.esp32c3`
  puts the console on the board's USB port.
- **Adafruit SCD-41 (STEMMA QT, product 5190):** has its own I2C pull-ups
  and accepts 3-5 V on VIN; power it from 3V3 so SDA/SCL stay at 3.3 V.
  STEMMA QT wire colours: red VIN, black GND, blue SDA, yellow SCL.

## Measurement behavior

The SCD41 runs in **low-power periodic measurement mode** (~30s internal
sample rate).

The node reads/stores/publishes **every reading the SCD41 produces** - there
is no reporting-interval throttle in the firmware.

Before (re)starting periodic measurement, `InitState` applies two
per-node compensation settings to the SCD41 (which only accepts settings in
idle mode, datasheet section 3.6):

- **Temperature offset** (`NODE_TEMPERATURE_OFFSET_CENTIDEGREES_C`) -
  corrects for the enclosure's self-heating. The SCD41 derives relative
  humidity from its own temperature reading, so this also corrects
  humidity; there is no separate humidity calibration.
- **Sensor altitude** (`NODE_SENSOR_ALTITUDE_METERS`) - lets the SCD41
  compensate its CO2 reading for ambient pressure. The sensor defaults to
  0 m (sea level); our apartment is at 414 m.

Both are sent on every (re)start rather than stored with `persist_settings`,
so the sensor's EEPROM (rated for ~2000 writes) is never written.

Every time `InitState` runs (at boot, or after any
`Error`-triggered restart), it stops and restarts periodic measurement, which
resets the SCD41's internal signal compensation - readings taken immediately
after aren't yet accurate (per Sensirion's datasheet, response time to 63% of
a step change is ~60s for CO2, ~90s for humidity, ~120s for temperature; full
settling takes a few time constants longer). `InitState` seeds a restart
timestamp (`Node::getLastRestartTime()`/`setLastRestartTime()`) on a
successful restart, and `IdleState` withholds the first post-restart reading
until `kSensorSettlingDelayMs` (10 minutes, `IdleState.cpp`) has passed -
after that, every ready reading is taken and published immediately.

## CO2 forced recalibration (FRC)

The SCD41's automatic self-calibration (ASC, on by default) handles
long-term drift as long as each room gets fresh air about once a week.
Forced recalibration (datasheet section 3.7.1) is for the drift ASC can't
fix quickly - mainly after assembly/soldering/shipping stress. Run it once
per node after building it, and again only if readings look off; every
FRC overrides what ASC has learned so far.

How to: put the node in fresh air (open window/outside) for at least
3-5 minutes, then publish the target concentration to the node's command
topic (the dashboard will do this from a long-press on a room tile):

```sh
mosquitto_pub -h <broker> -u <user> -P <password> -q 1 \
  -t wakelanaka-airlog/air-node/bedroom/command/calibrate -m 425
```

- **Payload**: plain decimal target in ppm, 400-5000 (the SCD41's
  specified range). An empty payload means
  `kDefaultCalibrationTargetCo2Ppm` (425 ppm, outdoor air). Anything else
  is rejected and logged.
- **Never publish the command retained** - the broker would re-deliver it
  on every reconnect and recalibrate the node wherever it happens to be.
  The node uses a clean session, so a command sent while it is offline is
  dropped rather than run later.
- `IdleState` only takes the request once the sensor has been measuring for
  >= 3 minutes since its last restart (a datasheet precondition for FRC);
  until then it stays pending. `CalibratingState` then stops measurement,
  runs the FRC, and always restarts via `InitState` - so the usual 10-minute
  settling window follows.
- **Result**: published retained to
  `wakelanaka-airlog/air-node/<room>/calibration` as
  `{"timestamp":...,"targetCo2Ppm":425,"success":true,"correctionPpm":-50}`
  (`"correctionPpm":null` on failure), so the dashboard can show each
  node's last calibration.
- The broker ACL must let `air-nodes` read and `dashboard` write
  `wakelanaka-airlog/air-node/+/command/#`.

If a publish fails (MQTT/WiFi outage), `SendingState` queues the reading in
`InMemoryMeasurementStore` - a RAM-only ring buffer - and drains it on a
later successful publish, so a failed send doesn't stop the node from
continuing to take new readings. `kMeasurementStoreCapacity` (`app_main.cpp`)
is derived from the SCD41's ~30s reading interval and a target overnight
(12h) outage-survival window. Being RAM-only, the backlog
doesn't survive a power cycle - acceptable for this project's lossy-telemetry
use case, not a guarantee.

## Building the firmware

```sh
cd firmware
. $IDF_PATH/export.sh
idf.py set-target esp32
idf.py menuconfig
idf.py build
idf.py -p <PORT> flash monitor
```

### Configuration

Before the first flash, set the node's config via `idf.py menuconfig` under
**"wakelanaka-airlog Node Configuration"** (`firmware/main/Kconfig.projbuild`).
`WIFI_SSID`, `WIFI_PASSWORD`, `NODE_ROOM`, and `MQTT_PASSWORD` all default to
empty strings, so the node won't connect to anything until these are set.

`NODE_DEVELOPMENT_MODE` (off by default) switches logging from
production mode (errors only) to development mode (verbose - includes the
state machine's entering/leaving-state logs). It's a general-purpose
dev-mode flag, meant to gate any future development-only feature, not just
logging.

### Flashing multiple nodes

`idf.py menuconfig` writes to a single `firmware/sdkconfig` file, which is
gitignored (it holds `WIFI_PASSWORD`/`MQTT_PASSWORD` in plaintext) but does
persist as-is across ordinary `idf.py build`/`flash` calls . The one thing
it can't do is hold two nodes' settings at once: each physical node needs 
its own `NODE_ROOM` and `NODE_TEMPERATURE_OFFSET_CENTIDEGREES_C` (see 
Measurement behavior above), so reusing the same `sdkconfig` file to flash
a second node overwrites the first node's settings.

To keep one persisted, gitignored config per node, override ESP-IDF's
`SDKCONFIG` (and build directory, since generated headers are
config-dependent) per node:

```sh
idf.py -D SDKCONFIG=sdkconfig.living_room -B build.living_room set-target esp32   # or esp32c3 (XIAO), first time only
idf.py -D SDKCONFIG=sdkconfig.living_room -B build.living_room menuconfig
idf.py -D SDKCONFIG=sdkconfig.living_room -B build.living_room build
idf.py -D SDKCONFIG=sdkconfig.living_room -B build.living_room -p <PORT> flash monitor
```
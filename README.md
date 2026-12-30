# Vista 20SE component for ESPHome

Monitor and control a Honeywell/Ademco Vista 20SE alarm panel with an ESP32 or ESP8266, from Home Assistant or MQTT.
The Vista 25IT uses the same bus. The newer panels, such as the Vista 15P and 20P, use another one: see
[esphome-vistaECP](https://github.com/Dilbert66/esphome-vistaECP) for those.

This replaces the `vista20SE` version in that project. The sensors and actions keep their names, but everything is now
set with options in the yaml, without lambdas. See [Coming from the old version](#coming-from-the-old-version).

**Not yet tested on a real panel:** this version was tested with simulated panel data, and compared that way with the old
version.

New to this? Follow [Getting started](#getting-started). [`Vista20SE.yaml`](Vista20SE.yaml) is the complete example that
it uses.

## Features

- Zones: open, bypassed, in alarm, and low battery for RF devices
- Status of the panel: ready, armed, alarm, fire, trouble, AC and battery
- The text on the keypad display, and the event reports for the monitoring station
- Arm, disarm and send keys
- A [web page](#web-page) with a keypad, also without Home Assistant
- Immediate updates from RF devices, zone expanders and relays
- Can act as a zone expander, to add 8 zones that you control from Home Assistant or from the pins of the board

## Getting started

You need an ESP32 or ESP8266 board, the parts under [Wiring](#wiring), and ESPHome: either the ESPHome app in Home
Assistant or the `esphome` command on a computer.

### 1. Check your panel

Look for the model on the wiring diagram inside the door of the panel, and on the circuit board. It should say 20SE or
25IT.

### 2. Do the wiring

Follow [Wiring](#wiring), with the panel turned off: both the transformer and the battery. Leave out optocoupler U2 for
now. Without it the device can only read, so it can't do anything to your alarm while you check that it works.

### 3. Create the configuration

Create a new device in ESPHome and replace its whole yaml with the contents of [`Vista20SE.yaml`](Vista20SE.yaml). With
the `esphome` command, save the file in a new folder instead. ESPHome downloads the component from GitHub by itself.

### 4. Add your passwords

The `!secret` lines in the yaml take their values from a file named `secrets.yaml`. In Home Assistant, open it with
**Secrets** in ESPHome. Otherwise create it next to the yaml. It needs these lines, with your own values:

```yaml
wifi_ssid: "your wifi name"
wifi_password: "your wifi password"   # at least 8 characters
access_code: "1234"                   # the alarm code that is used to arm. Keep the quotes.
ota_password: "choose a password"     # for later updates over wifi
encryption_key: "paste a key here"    # for the connection with Home Assistant
```

Make your own encryption key with `openssl rand -base64 32`, or copy the one that ESPHome made for the new device before
you replace its yaml.

### 5. Change the yaml to suit your system

- **Pins:** set `rxpin`, `txpin` and `monitorpin` to the GPIO numbers that you used.
- **Board:** change `board` under `esp32:` if you have another one.
- **ESP8266:** put a `#` in front of each line of the `esp32:` section and of the ESP32 pins. Then remove the `#` in front
  of the `esp8266:` section and the ESP8266 pins. Don't use GPIO16 for `rxpin` or `monitorpin`, because it has no
  interrupts.
- **Zones:** there is one block for each zone under `binary_sensor:`. Copy a block to add a zone, and remove the ones that
  you don't use. The `id` has to be `z` and the zone number. You can choose the `name` and
  [`device_class`](https://www.home-assistant.io/integrations/binary_sensor/#device-class), such as `door`, `window` or
  `motion`:

```yaml
  - platform: vista20se
    id: z5
    name: "Kitchen window"
    device_class: window
```

Leave the other sensors as they are. Their ids tell the component what to show, see [Sensors](#sensors). In yaml the
spaces at the start of a line matter, so keep new blocks lined up with the others.

### 6. Install

Connect the board with USB and choose **Install** in ESPHome, or run `esphome run Vista20SE.yaml`. Later updates can go
over wifi. Don't power the board from USB and the panel at the same time.

### 7. Check the log

Open the log in ESPHome, or run `esphome logs Vista20SE.yaml`. With `vistadebuglevel: 1` you should see lines like these
every few seconds:

```
CMD: 00 00 14 08 00 00
CMD: FE 52 4D 20 20
Prompt: ****DISARMED**** |   READY TO ARM   | Beeps: 0
```

The prompt must be the same as the text on your keypad. Then open and close each zone, and compare the sensors with the
keypad. The panel doesn't tell when a zone closes, so that takes up to 30 seconds to show (see `ttl`).

| In the log | What to check |
|---|---|
| `Data timeout. Is the panel connected?` | The yellow and black wires, `rxpin`, and that the panel is on |
| Strange prompts, `checksum error` or `parity error` | The resistor values and the ground. If there are only strange values: `invert_rx` |
| The prompt is right, but the zones never open | The panel has another language: set `fault_text`, `bypas_text` and `alarm_text` |
| `panel messages lost` | Something else in the yaml keeps the board busy. An ESP32 has more room than an ESP8266. |

### 8. Add it to Home Assistant

Home Assistant finds the device by itself under **Settings > Devices & services**. It asks for the encryption key from
step 4. The sensors appear on the device page.

### 9. Turn on arming and disarming

Once all the sensors are right, turn the panel off again, add optocoupler U2 and turn it back on. Test it while you are
at home. If a monitoring company watches your alarm, tell them first.

First send a key that does no harm, such as `*`, with the action `esphome.vista20se_alarm_keypress`. Then you can use the
other [actions](#actions) in your automations and dashboards.

## Wiring

**Working on an alarm system is at your own risk.** The board connects to the four keypad terminals of the panel.

| Panel wire | Yaml option | ESP32 | ESP8266 |
|---|---|---|---|
| Yellow (data from the panel) | `rxpin` | GPIO22 | GPIO5 (D1) |
| Green (data to the panel), through U2 | `txpin` | GPIO21 | GPIO4 (D2) |
| Green, to see the other devices | `monitorpin` | GPIO18 | GPIO14 (D5) |
| Black | ground | GND | GND |

These are only suggestions, other pins work too. Power the board from USB or a separate power supply, as the panel
doesn't have much current to spare. Without RF devices, relays or a zone expander you can leave out the monitor part and
set `monitorpin: -1`.

### Simple circuit

![Simple circuit](images/master_non_is_simple.png)

### Isolated circuit

Here the board and the panel have no electrical connection, which is safer for both. Don't connect their grounds.

![Isolated circuit](images/master_gnd_isolated.png)

If your circuit has transistors for reading, so that the signal is inverted, set `invert_rx` and `invert_mon` to `false`.

## Options

Only `rxpin` and `txpin` are required.

| Option | Default | |
|---|---|---|
| `rxpin`, `txpin` | | GPIO numbers |
| `monitorpin` | `-1` | GPIO number, or `-1` for none |
| `accesscode` | | 4 digits, in quotes. Used to arm. |
| `quickarm` | `false` | arm with `#` instead of the access code. The panel must have quick arm turned on. |
| `require_disarm_code` | `true` | `false`: disarm with `accesscode` if no code is given. Then anyone who can use your Home Assistant can disarm. |
| `rfseriallookup` | | your RF devices as `serial:loop:zone`, separated by commas |
| `expanderaddr1` | `0` | `1`: act as the zone expander for zones 10 to 17. Not if you have a real one. |
| `lrrsupervisor` | `false` | `true`: act as the long range radio, to get its event reports. Not if you have a real one. |
| `ttl` | `30000` | time in ms after which a zone is closed when the panel stops to report it |
| `vistadebuglevel` | `0` | `0` off, `1` panel messages, `2` also other devices, `3` also the keys that are sent. **3 shows your codes in the log.** |
| `fault_text`, `bypas_text`, `alarm_text` | `FAULT`, `BYPAS`, `ALARM` | first word on the display for a zone |
| `hitstar_text` | `to show` | part of the text that asks to press `*` to show the zones. The component then does so. |
| `invert_rx`, `invert_tx`, `invert_mon` | `true` | `false` for circuits that invert the signal |
| `input_mode_rx`, `input_mode_mon` | `INPUT` | or `INPUT_PULLUP`, `INPUT_PULLDOWN` |

## Sensors

The `id` tells what a sensor shows. To use another id, set `id_code` to one of these.

| Binary sensor | |
|---|---|
| `z1` to `z99` | zone open |
| `rdy_1` | ready to arm |
| `arm_1`, `arma_1`, `arms_1`, `armn_1`, `armi_1` | armed, armed away, stay, night, instant |
| `alm_1`, `fire_1` | alarm, fire |
| `byp_1`, `chm_1` | a zone is bypassed, chime is on |
| `ac`, `bat`, `trbl_1` | AC power, low battery, one of these two is wrong |
| `r` + address + channel, like `r91` | relay |

| Text sensor | |
|---|---|
| `ss_1` | state for the Home Assistant alarm panel: `disarmed`, `armed_away`, `armed_home`, `armed_night`, `triggered`, or `unavailable` when it isn't ready |
| `ln1_1`, `ln2_1` | the two lines of the keypad display |
| `bp_1` | number of beeps |
| `zs` | zones that aren't normal, like `OP:5,BY:7`. OP is open, AL alarm, BY bypassed, LB low battery. |
| `z1` to `z99` | `O` open or `C` closed, with `B` bypassed or `A` alarm before it, and `L` low battery after it |
| `lrr` | last event report, for 30 seconds |
| `rf` | last RF message, for 30 seconds: serial number and status |

To find the serial number of an RF device, open it and look at the `rf` sensor.

## Actions

These need `custom_services: true` under `api:`, as in the example. With the name `vista20se` they start with
`esphome.vista20se_`:

| Action | Data | |
|---|---|---|
| `alarm_arm_away`, `alarm_arm_home`, `alarm_arm_night` | `partition` | arms with `accesscode`, or with `#` if `quickarm` is on |
| `alarm_disarm` | `code`, `partition` | |
| `alarm_keypress` | `keys` | sends keys: `0` to `9`, `*` and `#` |
| `alarm_keypress_partition` | `keys`, `partition` | the same, for the keypad card |
| `set_zone_fault` | `zone`, `fault` | opens or closes a zone of the emulated expander |

The partition is always 1. For example, to arm when you leave:

```yaml
action: esphome.vista20se_alarm_arm_away
data:
  partition: 1
```

For a keypad on your dashboard, use `alarm-keypad-card.js` from
[esphome-vistaECP](https://github.com/Dilbert66/esphome-vistaECP/tree/master/ha_cards).

### Web page

The device can also show a keypad and all sensors on its own web page, without Home Assistant. This uses the
[`web_keypad`](https://github.com/Dilbert66/esphome-components#web-keypad) component. In [`Vista20SE.yaml`](Vista20SE.yaml), remove the `#`
in front of the lines of `web_keypad:` and of its source under `external_components:`. Then add `web_username` and
`web_password` to your secrets. The page is at `http://` followed by the IP address of the device.

The AWAY, STAY and NIGHT buttons must be held for 2 seconds. They arm with `accesscode`, or with `#` if `quickarm` is on.
To disarm, enter your code and `1`.

Without Home Assistant, also remove the `api:` section. Otherwise the device restarts every 15 minutes, because nothing
connects to it.

The page is for your local network only. Don't open it to the internet.

### MQTT

Remove the `api:` section from the example and turn on `mqtt:`. The topic is `<name>/alarm/set`, so `vista20se/alarm/set`
in the example. It takes these messages:

```json
{"state": "A"}
{"state": "D", "code": "1234"}
{"keys": "*"}
{"zone": 10, "fault": true}
```

The states are `A` away, `S` stay, `N` night and `D` disarm.

### Lambdas

`id(Vista20SE)` is the component. For example, `id(Vista20SE).set_zone_fault(10, true)`, `.connected()`, and `.stop()` to
disconnect from the panel until the next restart.

## Coming from the old version

Start from the new [`Vista20SE.yaml`](Vista20SE.yaml) and copy your settings and sensors to it. The `includes`,
`custom_component` and lambda sections are gone.

| Old | New |
|---|---|
| `rfSerialLookup` as `serial:zone:mask` | `rfseriallookup` as `serial:loop:zone`. Mask `80` is loop 1, `20` is loop 2, `10` is loop 3 and `40` is loop 4. |
| Disarming with a wrong or missing code used `accesscode` | A wrong code is refused, and so is a missing one. Set `require_disarm_code: false` to allow a missing one. |
| Keypad and relay addresses, number of zones and partitions | Removed. They had no effect on this panel. |
| Panic and fire actions, keys `A` to `D` | Removed. They did nothing on this panel. |

## Limits

- One partition, and access codes of 4 digits.
- The text on the display isn't updated while the panel is in program mode.
- The function keys `A` to `D` of the keypad can't be sent, because their codes on this bus aren't known.

## License

[LGPL 2.1](COPYING.LESSER) or later. The serial code is based on EspSoftwareSerial by Peter Lerup and Dirk O. Kaar.

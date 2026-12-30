"""Honeywell/Ademco Vista 20SE alarm panel."""

import logging
import re

from esphome import pins
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID
from esphome.core import CORE
import esphome.final_validate as fv

_LOGGER = logging.getLogger(__name__)

# These use the same C++ names
CONFLICTS_WITH = ["vista_alarm_panel", "dsc_alarm_panel", "dsc_classic_alarm_panel"]
AUTO_LOAD = ["binary_sensor", "text_sensor"]

component_ns = cg.esphome_ns.namespace("alarm_panel")
AlarmComponent = component_ns.class_("Vista20SEPanel", cg.PollingComponent)
web_keypad_ns = cg.esphome_ns.namespace("web_keypad")
WebKeypad = web_keypad_ns.class_("WebServer", cg.Component)

CONF_ACCESSCODE = "accesscode"
CONF_ALARM_ID = "alarm_id"
CONF_ALARM_TEXT = "alarm_text"
CONF_BYPASS_TEXT = "bypas_text"
CONF_DEBUGLEVEL = "vistadebuglevel"
CONF_EXPANDER1 = "expanderaddr1"
CONF_FAULT_TEXT = "fault_text"
CONF_HITSTAR_TEXT = "hitstar_text"
CONF_INPUT_MON = "input_mode_mon"
CONF_INPUT_RX = "input_mode_rx"
CONF_INVERT_MON = "invert_mon"
CONF_INVERT_RX = "invert_rx"
CONF_INVERT_TX = "invert_tx"
CONF_LRR = "lrrsupervisor"
CONF_MONITORPIN = "monitorpin"
CONF_QUICKARM = "quickarm"
CONF_REQUIRE_DISARM_CODE = "require_disarm_code"
CONF_RFSERIAL = "rfseriallookup"
CONF_RXPIN = "rxpin"
CONF_SORTING_GROUP_ID = "sorting_group_id"
CONF_SORTING_WEIGHT = "sorting_weight"
CONF_TTL = "ttl"
CONF_TXPIN = "txpin"
CONF_TYPE_ID = "id_code"
CONF_WEB_KEYPAD = "web_keypad"
CONF_WEB_KEYPAD_ID = "web_keypad_id"

# In the order of the enums Light and Text in vista20se.h
LIGHTS = [
    *("ac", "bat", "trbl_1", "byp_1", "rdy_1", "arm_1", "arma_1"),
    *("arms_1", "armi_1", "armn_1", "alm_1", "fire_1", "chm_1"),
]
TEXTS = ["ss_1", "ln1_1", "ln2_1", "bp_1", "zs", "lrr", "rf"]

ZONE_ID = r"z([1-9][0-9]?)"
RELAY_ID = r"r([0-9]{1,2})([1-4])"  # address and channel

# Bit of the RF status byte for each loop number
LOOP_MASKS = {1: 0x80, 2: 0x20, 3: 0x10, 4: 0x40}
MAX_RF_SERIAL = 0xFFFFF

INPUT_MODES = ["INPUT", "INPUT_PULLUP", "INPUT_PULLDOWN"]


def _validate_access_code(value):
    """A 4 digit code, or empty for none."""
    # YAML reads an unquoted 0123 as an octal number, so the real code is lost
    if isinstance(value, int) and not 1000 <= value <= 9999:
        raise cv.Invalid('Put the access code in quotes, e.g. "0123"')
    value = cv.string(value)
    if value and not re.fullmatch(r"[0-9]{4}", value):
        # Don't show the code itself
        raise cv.Invalid("The access code must be 4 digits")
    return value


def _validate_rf_devices(value):
    """Comma separated list of serial:loop:zone. Returns a list of tuples."""
    if isinstance(value, list):
        return value  # already validated
    devices = []
    for entry in filter(None, (x.strip() for x in cv.string_strict(value).split(","))):
        match = re.fullmatch(r"([0-9]+):([0-9A-Fa-f]+):([0-9A-Fa-f]+)", entry)
        if not match:
            raise cv.Invalid(f"'{entry}' must look like serial:loop:zone, for example 0123456:1:18")
        serial, loop, zone = match.groups()
        if loop not in ("1", "2", "3", "4"):
            raise cv.Invalid(
                f"The loop in '{entry}' must be 1 to 4. The order is serial:loop:zone. Before it was serial:zone:mask"
            )
        if not zone.isdigit() or not 1 <= int(zone) <= 99:
            raise cv.Invalid(f"The zone in '{entry}' must be 1 to 99")
        if not 1 <= int(serial) <= MAX_RF_SERIAL:
            raise cv.Invalid(f"The serial number in '{entry}' must be 1 to {MAX_RF_SERIAL}")
        devices.append((int(serial), int(loop), int(zone)))
    return devices


def _validate_different_pins(config):
    used = {}
    for key in (CONF_RXPIN, CONF_TXPIN, CONF_MONITORPIN):
        pin = config[key]
        if pin == -1:
            continue
        if pin in used:
            raise cv.Invalid(f"GPIO{pin} is already used for {used[pin]}", path=[key])
        used[pin] = key
    return config


def _validate_interrupt_pin(value):
    value = pins.internal_gpio_input_pin_number(value)
    if CORE.is_esp8266 and value == 16:
        raise cv.Invalid("GPIO16 has no interrupt, use another pin")
    return value


def _validate_pulldown(config):
    if CORE.is_esp8266:
        for key in (CONF_INPUT_RX, CONF_INPUT_MON):
            if config[key] == "INPUT_PULLDOWN":
                raise cv.Invalid("The ESP8266 has no pulldown", path=[key])
    return config


CONFIG_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(AlarmComponent),
            cv.Required(CONF_RXPIN): _validate_interrupt_pin,
            cv.Required(CONF_TXPIN): pins.internal_gpio_output_pin_number,
            # Without this we don't see the messages of the other devices
            cv.Optional(CONF_MONITORPIN, default=-1): cv.Any(
                cv.one_of(-1, int=True), _validate_interrupt_pin
            ),
            cv.Optional(CONF_INVERT_RX, default=True): cv.boolean,
            cv.Optional(CONF_INVERT_TX, default=True): cv.boolean,
            cv.Optional(CONF_INVERT_MON, default=True): cv.boolean,
            cv.Optional(CONF_INPUT_RX, default="INPUT"): cv.one_of(*INPUT_MODES, upper=True),
            cv.Optional(CONF_INPUT_MON, default="INPUT"): cv.one_of(*INPUT_MODES, upper=True),
            cv.Optional(CONF_ACCESSCODE, default=""): _validate_access_code,
            cv.Optional(CONF_REQUIRE_DISARM_CODE, default=True): cv.boolean,
            cv.Optional(CONF_QUICKARM, default=False): cv.boolean,
            cv.Optional(CONF_LRR, default=False): cv.boolean,
            cv.Optional(CONF_EXPANDER1, default=0): cv.one_of(0, 1, int=True),
            cv.Optional(CONF_RFSERIAL, default=""): _validate_rf_devices,
            cv.Optional(CONF_TTL, default=30000): cv.int_range(min=1000),
            cv.Optional(CONF_DEBUGLEVEL, default=0): cv.int_range(min=0, max=3),
            # What the panel shows on its display. Change these if it is in another language.
            cv.Optional(CONF_FAULT_TEXT, default="FAULT"): cv.string_strict,
            cv.Optional(CONF_BYPASS_TEXT, default="BYPAS"): cv.string_strict,
            cv.Optional(CONF_ALARM_TEXT, default="ALARM"): cv.string_strict,
            cv.Optional(CONF_HITSTAR_TEXT, default="to show"): cv.All(
                cv.string_strict, cv.Length(min=1)
            ),
        }
    ).extend(cv.polling_component_schema("8ms")),
    _validate_different_pins,
    _validate_pulldown,
    cv.only_on(["esp32", "esp8266"]),
)


def _final_validate(config):
    api = fv.full_config.get().get("api")
    if api is not None and not api.get("custom_services"):
        _LOGGER.warning(
            "vista20se: Home Assistant can't arm, disarm or send keys without 'custom_services: true' under 'api'"
        )
    return config


FINAL_VALIDATE_SCHEMA = _final_validate


# Position on the page of web_keypad, the same options as for the other panel components
WEBKEYPAD_SORTING_SCHEMA = cv.Schema(
    {
        cv.Optional(CONF_WEB_KEYPAD): cv.All(
            cv.requires_component("web_keypad"),
            cv.Schema(
                {
                    cv.OnlyWith(CONF_WEB_KEYPAD_ID, "web_keypad"): cv.use_id(WebKeypad),
                    cv.Optional(CONF_SORTING_WEIGHT): cv.float_,
                    cv.Optional(CONF_SORTING_GROUP_ID): cv.use_id(cg.int_),
                }
            ),
        )
    }
)


def alarm_sensor_schema(is_binary_sensor):
    """Options that the binary and text sensors of the panel have in common."""
    return cv.Schema(
        {
            cv.GenerateID(CONF_ALARM_ID): cv.use_id(AlarmComponent),
            cv.Optional(CONF_TYPE_ID): _validate_id_code(is_binary_sensor),
        }
    ).extend(WEBKEYPAD_SORTING_SCHEMA)


def _validate_id_code(is_binary_sensor):
    codes = LIGHTS if is_binary_sensor else TEXTS

    def validator(value):
        value = cv.string_strict(value)
        if value in codes or re.fullmatch(ZONE_ID, value):
            return value
        if is_binary_sensor and re.fullmatch(RELAY_ID, value):
            return value
        relays = ", r<address><channel>" if is_binary_sensor else ""
        raise cv.Invalid(
            f"'{value}' is not a sensor of the Vista 20SE. Use one of: {', '.join(codes)}, z1 to z99{relays}"
        )

    return validator


def validate_sensor(is_binary_sensor):
    """The type of the sensor is told by id_code, or else by its id."""

    def validator(config):
        if CONF_TYPE_ID not in config:
            _validate_id_code(is_binary_sensor)(config[CONF_ID].id or "")
        return config

    return validator


async def register_alarm_sensor(var, config, is_binary_sensor):
    paren = await cg.get_variable(config[CONF_ALARM_ID])
    code = config.get(CONF_TYPE_ID) or config[CONF_ID].id
    if match := re.fullmatch(ZONE_ID, code):
        zone = int(match[1])
        if is_binary_sensor:
            cg.add(paren.set_zone_sensor(zone, var))
        else:
            cg.add(paren.set_zone_text_sensor(zone, var))
    elif not is_binary_sensor:
        cg.add(paren.set_text_sensor(TEXTS.index(code), var))
    elif code in LIGHTS:
        cg.add(paren.set_light_sensor(LIGHTS.index(code), var))
    else:
        match = re.fullmatch(RELAY_ID, code)
        cg.add(paren.add_relay_sensor(int(match[1]), int(match[2]), var))
    if "web_keypad" in CORE.loaded_integrations:
        # Its keypad finds the sensors by these codes
        cg.add(paren.add_id_code(var, code))
    if web_keypad_config := config.get(CONF_WEB_KEYPAD):
        from esphome.components import web_keypad

        await web_keypad.add_entity_config(var, web_keypad_config)


async def to_code(config):
    if CORE.is_esp32:
        from esphome.components.esp32 import include_builtin_idf_component

        # Its header is included by ECPSoftwareSerial.h
        include_builtin_idf_component("esp_driver_gptimer")

    cg.add_define("USE_VISTA20SE_PANEL")

    var = cg.new_Pvariable(config[CONF_ID])
    cg.add(var.set_pins(config[CONF_RXPIN], config[CONF_TXPIN], config[CONF_MONITORPIN]))
    cg.add(var.set_inverted(config[CONF_INVERT_RX], config[CONF_INVERT_TX], config[CONF_INVERT_MON]))
    cg.add(
        var.set_input_modes(
            cg.RawExpression(config[CONF_INPUT_RX]), cg.RawExpression(config[CONF_INPUT_MON])
        )
    )
    cg.add(var.set_access_code(config[CONF_ACCESSCODE]))
    cg.add(var.set_require_disarm_code(config[CONF_REQUIRE_DISARM_CODE]))
    cg.add(var.set_quick_arm(config[CONF_QUICKARM]))
    cg.add(var.set_lrr_supervisor(config[CONF_LRR]))
    if config[CONF_EXPANDER1]:
        cg.add(var.set_expander())
    for serial, loop, zone in config[CONF_RFSERIAL]:
        cg.add(var.add_rf_device(serial, LOOP_MASKS[loop], zone))
    cg.add(var.set_ttl(config[CONF_TTL]))
    cg.add(var.set_debug(config[CONF_DEBUGLEVEL]))
    cg.add(
        var.set_panel_texts(
            config[CONF_FAULT_TEXT],
            config[CONF_BYPASS_TEXT],
            config[CONF_ALARM_TEXT],
            config[CONF_HITSTAR_TEXT],
        )
    )
    await cg.register_component(var, config)

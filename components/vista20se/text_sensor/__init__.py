from esphome.components import text_sensor
import esphome.config_validation as cv

from .. import alarm_sensor_schema, register_alarm_sensor, validate_sensor

DEPENDENCIES = ["vista20se"]

CONFIG_SCHEMA = cv.All(
    text_sensor.text_sensor_schema().extend(alarm_sensor_schema(False)),
    validate_sensor(False),
)


async def to_code(config):
    var = await text_sensor.new_text_sensor(config)
    await register_alarm_sensor(var, config, False)

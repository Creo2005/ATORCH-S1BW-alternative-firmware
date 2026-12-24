"""Bounded, local-only ATORCH S1BW transfer on LibreTiny."""
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import uart, tuya, sensor, text_sensor, atorch_screen
from esphome.const import CONF_ID
import re

DEPENDENCIES = ["uart", "tuya", "atorch_screen", "wifi"]
AUTO_LOAD = ["socket", "sha256"]
AtorchOTA = cg.esphome_ns.namespace("atorch_ota").class_("AtorchOTA", cg.Component)

CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(): cv.declare_id(AtorchOTA),
    cv.Required("uart_id"): cv.use_id(uart.UARTComponent),
    cv.Required("tuya_id"): cv.use_id(tuya.TuyaUART),
    cv.Required("screen_id"): cv.use_id(atorch_screen.AtorchScreen),
    cv.Required("host"): cv.ipv4address,
    cv.Required("progress"): sensor.sensor_schema(unit_of_measurement="%", accuracy_decimals=0),
    cv.Required("status"): text_sensor.text_sensor_schema(),
    cv.Required("result"): text_sensor.text_sensor_schema(),
}).extend(cv.COMPONENT_SCHEMA)

async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    bus = await cg.get_variable(config["uart_id"])
    controller = await cg.get_variable(config["tuya_id"])
    screen = await cg.get_variable(config["screen_id"])
    cg.add(var.configure(bus, controller, screen, str(config["host"])))
    pct = await sensor.new_sensor(config["progress"])
    state = await text_sensor.new_text_sensor(config["status"])
    result = await text_sensor.new_text_sensor(config["result"])
    cg.add(var.set_entities(pct, state, result))

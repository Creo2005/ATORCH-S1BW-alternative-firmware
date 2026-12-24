"""Знімок екрана ATORCH S1BW (прошивка test12 і новіші) як камера в Home Assistant."""

import esphome.codegen as cg
from esphome.components import camera, tuya, uart
import esphome.config_validation as cv
from esphome.const import CONF_ID
from esphome.core.entity_helpers import setup_entity

DEPENDENCIES = ["tuya", "uart", "api"]
AUTO_LOAD = ["camera"]

CONF_TUYA_ID = "tuya_id"

atorch_screen_ns = cg.esphome_ns.namespace("atorch_screen")
AtorchScreen = atorch_screen_ns.class_("AtorchScreen", cg.Component, cg.EntityBase)

CONFIG_SCHEMA = (
    cv.ENTITY_BASE_SCHEMA.extend(
        {
            cv.GenerateID(): cv.declare_id(AtorchScreen),
            cv.GenerateID(CONF_TUYA_ID): cv.use_id(tuya.Tuya),
        }
    )
    .extend(uart.UART_DEVICE_SCHEMA)
    .extend(cv.COMPONENT_SCHEMA)
)


async def to_code(config):
    cg.add_define("USE_CAMERA")
    var = cg.new_Pvariable(config[CONF_ID])
    await setup_entity(var, config, "camera")
    await cg.register_component(var, config)
    await uart.register_uart_device(var, config)
    cg.add(var.set_tuya(await cg.get_variable(config[CONF_TUYA_ID])))

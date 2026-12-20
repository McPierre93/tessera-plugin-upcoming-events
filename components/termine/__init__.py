"""Termine: the coming events of several Home Assistant calendars as one list on a tile.

The three settings are ESPHome entities of plugin.yaml; this component reads them and registers the tile
(termine.cpp). register_plugin() takes the id, version, tile memory and the screen's texts from the manifest and
translations/ beside this folder.
"""
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import number, smart_display, switch
from esphome.const import CONF_ID

DEPENDENCIES = ["smart_display"]

CONF_DAYS_AHEAD = "days_ahead"
CONF_SHOW_LOCATION = "show_location"
CONF_SHOW_END = "show_end"

termine_ns = cg.esphome_ns.namespace("termine")
Termine = termine_ns.class_("Termine", cg.Component)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(Termine),
        cv.Optional(CONF_DAYS_AHEAD): cv.use_id(number.Number),
        cv.Optional(CONF_SHOW_LOCATION): cv.use_id(switch.Switch),
        cv.Optional(CONF_SHOW_END): cv.use_id(switch.Switch),
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await smart_display.register_plugin(var, __file__)
    if CONF_DAYS_AHEAD in config:
        cg.add(var.set_days_ahead(await cg.get_variable(config[CONF_DAYS_AHEAD])))
    if CONF_SHOW_LOCATION in config:
        cg.add(var.set_show_location(await cg.get_variable(config[CONF_SHOW_LOCATION])))
    if CONF_SHOW_END in config:
        cg.add(var.set_show_end(await cg.get_variable(config[CONF_SHOW_END])))

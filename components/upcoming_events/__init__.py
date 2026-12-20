"""Upcoming Events: the coming events of several Home Assistant calendars as one list on a tile.

This component registers the tile (upcoming_events.cpp); everything a person chooses is an option of the tile. register_plugin()
takes the id, version, tile memory and the screen's texts from the manifest and translations/ beside this folder.
"""
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import smart_display
from esphome.const import CONF_ID

DEPENDENCIES = ["smart_display"]

upcoming_events_ns = cg.esphome_ns.namespace("upcoming_events")
UpcomingEvents = upcoming_events_ns.class_("UpcomingEvents", cg.Component)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(UpcomingEvents),
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await smart_display.register_plugin(var, __file__)

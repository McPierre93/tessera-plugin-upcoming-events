"""Upcoming Events: the coming events of several Home Assistant calendars as one list on a tile.

The eight settings (the place, the end time, the map, the weather, the calendars' names, whole-day events, the signs, the
next event large) are entities of plugin.yaml, a select for the signs and a switch for each other one, and a person's own
words for the signs are a text; this component reads them and registers the tile (upcoming_events.cpp), whose options hold the rest. register_plugin() takes the id,
version, tile memory and the screen's texts from the manifest and translations/ beside this folder.
"""
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import select, smart_display, switch, text
from esphome.const import CONF_ID

DEPENDENCIES = ["smart_display"]

CONF_SHOW_LOCATION = "show_location"
CONF_SHOW_END = "show_end"
CONF_SHOW_MAP = "show_map"
CONF_SHOW_WEATHER = "show_weather"
CONF_SHOW_NAMES = "show_names"
CONF_SHOW_ALL_DAY = "show_all_day"
CONF_SIGNS = "signs"
CONF_NEXT_LARGE = "next_large"
CONF_OWN_WORDS = "own_words"

upcoming_events_ns = cg.esphome_ns.namespace("upcoming_events")
UpcomingEvents = upcoming_events_ns.class_("UpcomingEvents", cg.Component)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(UpcomingEvents),
        cv.Optional(CONF_SHOW_LOCATION): cv.use_id(switch.Switch),
        cv.Optional(CONF_SHOW_END): cv.use_id(switch.Switch),
        cv.Optional(CONF_SHOW_MAP): cv.use_id(switch.Switch),
        cv.Optional(CONF_SHOW_WEATHER): cv.use_id(switch.Switch),
        cv.Optional(CONF_SHOW_NAMES): cv.use_id(switch.Switch),
        cv.Optional(CONF_SHOW_ALL_DAY): cv.use_id(switch.Switch),
        cv.Optional(CONF_SIGNS): cv.use_id(select.Select),
        cv.Optional(CONF_NEXT_LARGE): cv.use_id(switch.Switch),
        cv.Optional(CONF_OWN_WORDS): cv.use_id(text.Text),
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await smart_display.register_plugin(var, __file__)
    if CONF_SHOW_LOCATION in config:
        cg.add(var.set_show_location(await cg.get_variable(config[CONF_SHOW_LOCATION])))
    if CONF_SHOW_END in config:
        cg.add(var.set_show_end(await cg.get_variable(config[CONF_SHOW_END])))
    if CONF_SHOW_MAP in config:
        cg.add(var.set_show_map(await cg.get_variable(config[CONF_SHOW_MAP])))
    if CONF_SHOW_WEATHER in config:
        cg.add(var.set_show_weather(await cg.get_variable(config[CONF_SHOW_WEATHER])))
    if CONF_SHOW_NAMES in config:
        cg.add(var.set_show_names(await cg.get_variable(config[CONF_SHOW_NAMES])))
    if CONF_SHOW_ALL_DAY in config:
        cg.add(var.set_show_all_day(await cg.get_variable(config[CONF_SHOW_ALL_DAY])))
    if CONF_SIGNS in config:
        cg.add(var.set_signs(await cg.get_variable(config[CONF_SIGNS])))
    if CONF_NEXT_LARGE in config:
        cg.add(var.set_next_large(await cg.get_variable(config[CONF_NEXT_LARGE])))
    if CONF_OWN_WORDS in config:
        cg.add(var.set_own_words(await cg.get_variable(config[CONF_OWN_WORDS])))

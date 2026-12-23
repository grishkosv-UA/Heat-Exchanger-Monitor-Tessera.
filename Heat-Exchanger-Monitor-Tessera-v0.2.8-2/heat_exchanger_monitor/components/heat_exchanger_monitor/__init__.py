"""ESPHome component registration for Heat Exchanger Monitor."""
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import smart_display
from esphome.const import CONF_ID

DEPENDENCIES = ["smart_display"]
heat_exchanger_monitor_ns = cg.esphome_ns.namespace("heat_exchanger_monitor")
HeatExchangerMonitor = heat_exchanger_monitor_ns.class_("HeatExchangerMonitor", cg.Component)
CONFIG_SCHEMA = cv.Schema({cv.GenerateID(): cv.declare_id(HeatExchangerMonitor)}).extend(cv.COMPONENT_SCHEMA)

async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await smart_display.register_plugin(var, __file__)

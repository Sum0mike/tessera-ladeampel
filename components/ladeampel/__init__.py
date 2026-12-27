import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import smart_display

DEPENDENCIES = ["smart_display"]

ladeampel_ns = cg.esphome_ns.namespace("ladeampel")
LadeampelPlugin = ladeampel_ns.class_("LadeampelPlugin", cg.Component)

CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(): cv.declare_id(LadeampelPlugin),
}).extend(cv.COMPONENT_SCHEMA)

async def to_code(config):
    var = cg.new_Pvariable(config[cv.CONF_ID])
    await cg.register_component(var, config)
    smart_display.register_plugin("ladeampel", var)

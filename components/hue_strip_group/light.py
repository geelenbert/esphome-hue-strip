import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import light
from esphome.const import CONF_ID, CONF_OUTPUT_ID

DEPENDENCIES = ["light"]

CONF_MEMBERS = "members"
CONF_BALANCE = "balance"
CONF_STAGGER = "stagger"
CONF_OFF_ORDER = "off_order"
CONF_MIN_MIREDS = "min_mireds"
CONF_MAX_MIREDS = "max_mireds"

group_ns = cg.esphome_ns.namespace("hue_strip_group")
HueStripGroup = group_ns.class_("HueStripGroup", light.LightOutput, cg.Component)

MEMBER_SCHEMA = cv.Schema(
    {
        cv.Required(CONF_ID): cv.use_id(light.LightState),
        # Relative brightness of this member at full group brightness (0-1): the "balance".
        cv.Optional(CONF_BALANCE, default=1.0): cv.percentage,
    }
)

CONFIG_SCHEMA = light.RGB_LIGHT_SCHEMA.extend(
    {
        cv.GenerateID(CONF_OUTPUT_ID): cv.declare_id(HueStripGroup),
        cv.Required(CONF_MEMBERS): cv.ensure_list(MEMBER_SCHEMA),
        # Delay between members when switching: on = first to last, off = last to first.
        cv.Optional(CONF_STAGGER, default="0ms"): cv.positive_time_period_milliseconds,
        # Order when switching off: "reverse" = last to first (default), "same" = first to last.
        cv.Optional(CONF_OFF_ORDER, default="reverse"): cv.one_of("reverse", "same", lower=True),
        cv.Optional(CONF_MIN_MIREDS, default=153): cv.int_range(min=50, max=1000),
        cv.Optional(CONF_MAX_MIREDS, default=500): cv.int_range(min=50, max=1000),
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_OUTPUT_ID])
    await light.register_light(var, config)
    await cg.register_component(var, config)
    for m in config[CONF_MEMBERS]:
        member = await cg.get_variable(m[CONF_ID])
        cg.add(var.add_member(member, m[CONF_BALANCE]))
    cg.add(var.set_stagger_ms(config[CONF_STAGGER].total_milliseconds))
    cg.add(var.set_off_same_order(config[CONF_OFF_ORDER] == "same"))
    cg.add(var.set_mired_range(config[CONF_MIN_MIREDS], config[CONF_MAX_MIREDS]))

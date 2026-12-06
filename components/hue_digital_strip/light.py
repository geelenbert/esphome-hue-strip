import esphome.codegen as cg
import esphome.config_validation as cv
from esphome import pins
from esphome.components import light
from esphome.components.esp32 import include_builtin_idf_component
from esphome.const import CONF_OUTPUT_ID, CONF_PIN

DEPENDENCIES = ["esp32"]

# Pinned shared library (single source of protocol logic and profiles).
HUE_STRIP_LIB_REPO = "https://github.com/geelenbert/hue-digital-strip.git"
HUE_STRIP_LIB_REF = "main"  # TODO: pin to a release tag once v0.1.0 is tagged

CONF_PROFILE = "profile"
CONF_COLOR_PROFILE = "color_profile"
CONF_NUM_SEGMENTS = "num_segments"
CONF_REFRESH_INTERVAL = "refresh_interval"
CONF_INVERTED = "inverted"

hue_ns = cg.esphome_ns.namespace("hue_digital_strip")
HueLightOutput = hue_ns.class_("HueLightOutput", light.LightOutput, cg.Component)

CONFIG_SCHEMA = light.RGB_LIGHT_SCHEMA.extend(
    {
        cv.GenerateID(CONF_OUTPUT_ID): cv.declare_id(HueLightOutput),
        cv.Required(CONF_PIN): pins.internal_gpio_output_pin_number,
        cv.Required(CONF_PROFILE): cv.string_strict,           # e.g. "hue-omniglow"
        # Until a fitted Hue colour profile exists, the strip profile ships the
        # raw profile; this option selects the colour engine explicitly.
        cv.Optional(CONF_COLOR_PROFILE, default="generic-rgbcct-experimental"): cv.string_strict,
        cv.Required(CONF_NUM_SEGMENTS): cv.int_range(min=1, max=255),
        cv.Optional(CONF_REFRESH_INTERVAL, default="20ms"): cv.positive_time_period_milliseconds,
        cv.Optional(CONF_INVERTED, default=False): cv.boolean,
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_OUTPUT_ID])
    await cg.register_component(var, config)
    await light.register_light(var, config)
    cg.add(var.set_pin(config[CONF_PIN]))
    cg.add(var.set_profile(config[CONF_PROFILE]))
    cg.add(var.set_color_profile(config[CONF_COLOR_PROFILE]))
    cg.add(var.set_num_segments(config[CONF_NUM_SEGMENTS]))
    cg.add(var.set_refresh_interval_ms(config[CONF_REFRESH_INTERVAL].total_milliseconds))
    cg.add(var.set_inverted(config[CONF_INVERTED]))
    # ESPHome only builds explicitly requested IDF components (same as esp32_rmt_led_strip).
    include_builtin_idf_component("esp_driver_rmt")
    include_builtin_idf_component("esp_driver_gpio")
    cg.add_library("hue-digital-strip", None, f"{HUE_STRIP_LIB_REPO}#{HUE_STRIP_LIB_REF}")

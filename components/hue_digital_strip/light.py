import esphome.codegen as cg
import esphome.config_validation as cv
from esphome import pins
from esphome.components import light
from esphome.components.esp32 import include_builtin_idf_component
from esphome.const import CONF_OUTPUT_ID, CONF_PIN

DEPENDENCIES = ["esp32"]

# Pinned shared library (single source of protocol logic and profiles).
HUE_STRIP_LIB_REPO = "https://github.com/geelenbert/hue-digital-strip.git"
HUE_STRIP_LIB_REF = "787d6bb3c92c2f1b07d5dffeb023757548f41cc1"  # pinned library commit (bump together with profile updates)

CONF_PROFILE = "profile"
CONF_COLOR_PROFILE = "color_profile"
CONF_NUM_SEGMENTS = "num_segments"
CONF_REFRESH_INTERVAL = "refresh_interval"
CONF_INVERTED = "inverted"
CONF_MIN_MIREDS = "min_mireds"
CONF_MAX_MIREDS = "max_mireds"
CONF_RMT_SYMBOLS = "rmt_symbols"
CONF_TAIL = "tail"


def _hex_bytes(value):
    value = cv.string_strict(value).replace(" ", "")
    try:
        data = bytes.fromhex(value)
    except ValueError as exc:
        raise cv.Invalid("tail must be hex bytes, e.g. '034d34dd7408'") from exc
    if not 1 <= len(data) <= 16:
        raise cv.Invalid("tail must be 1-16 bytes")
    return list(data)

hue_ns = cg.esphome_ns.namespace("hue_digital_strip")
HueLightOutput = hue_ns.class_("HueLightOutput", light.LightOutput, cg.Component)

CONFIG_SCHEMA = light.RGB_LIGHT_SCHEMA.extend(
    {
        cv.GenerateID(CONF_OUTPUT_ID): cv.declare_id(HueLightOutput),
        cv.Required(CONF_PIN): pins.internal_gpio_output_pin_number,
        cv.Required(CONF_PROFILE): cv.string_strict,           # e.g. "hue-omniglow"
        # Default: the strip profile's own colour profile (hue-omniglow -> the measured
        # calibration table "hue-omniglow-table"). Override only for experiments.
        cv.Optional(CONF_COLOR_PROFILE, default=""): cv.string,
        cv.Required(CONF_NUM_SEGMENTS): cv.int_range(min=1, max=255),
        cv.Optional(CONF_REFRESH_INTERVAL, default="20ms"): cv.positive_time_period_milliseconds,
        cv.Optional(CONF_INVERTED, default=False): cv.boolean,
        # The calibration table covers 50-1000 mired; Home Assistant usually offers 153-500.
        cv.Optional(CONF_MIN_MIREDS, default=153): cv.int_range(min=50, max=1000),
        cv.Optional(CONF_MAX_MIREDS, default=500): cv.int_range(min=50, max=1000),
        # RMT memory per channel (symbols). 0 = chip minimum. Several strips on one ESP32
        # without DMA: give each channel more memory (e.g. 128 for 4 strips on an ESP32).
        cv.Optional(CONF_RMT_SYMBOLS, default=0): cv.int_range(min=0, max=1024),
        # The 6-byte frame tail is controller-specific (OmniGlow controller A:
        # 0375d77bec08, Flux controller B: 034d34dd7408). Default: the protocol profile's.
        cv.Optional(CONF_TAIL): _hex_bytes,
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
    cg.add(var.set_mired_range(config[CONF_MIN_MIREDS], config[CONF_MAX_MIREDS]))
    cg.add(var.set_rmt_symbols(config[CONF_RMT_SYMBOLS]))
    if CONF_TAIL in config:
        cg.add(var.set_tail(config[CONF_TAIL]))
    # ESPHome only builds explicitly requested IDF components (same as esp32_rmt_led_strip).
    include_builtin_idf_component("esp_driver_rmt")
    include_builtin_idf_component("esp_driver_gpio")
    cg.add_library("hue-digital-strip", None, f"{HUE_STRIP_LIB_REPO}#{HUE_STRIP_LIB_REF}")

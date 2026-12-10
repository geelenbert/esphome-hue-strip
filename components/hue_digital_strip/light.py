import esphome.codegen as cg
import esphome.config_validation as cv
from esphome import pins
from esphome.components import light
from esphome.components.esp32 import include_builtin_idf_component
from esphome.components.light.effects import register_addressable_effect
from esphome.components.light.types import AddressableLightEffect
from esphome.const import CONF_NAME, CONF_OUTPUT_ID, CONF_PIN

DEPENDENCIES = ["esp32"]

# Pinned shared library (single source of protocol logic and profiles).
HUE_STRIP_LIB_REPO = "https://github.com/geelenbert/hue-digital-strip.git"
HUE_STRIP_LIB_REF = "253736744321c0ef70595c2914db2778c9c6af89"  # pinned library commit (bump together with profile updates)

CONF_PROFILE = "profile"
CONF_COLOR_PROFILE = "color_profile"
CONF_NUM_SEGMENTS = "num_segments"
CONF_REFRESH_INTERVAL = "refresh_interval"
CONF_INVERTED = "inverted"
CONF_MIN_MIREDS = "min_mireds"
CONF_MAX_MIREDS = "max_mireds"
CONF_RMT_SYMBOLS = "rmt_symbols"
CONF_TAIL = "tail"
CONF_POWER_ANIMATION = "power_animation"
CONF_POWER_ANIMATION_LENGTH = "power_animation_length"
CONF_POWER_OFF_DIRECTION = "power_off_direction"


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
HueLightOutput = hue_ns.class_("HueLightOutput", light.AddressableLight)
HueGradientEffect = hue_ns.class_("HueGradientEffect", AddressableLightEffect)
CONF_SCENE = "scene"
# Hue gradient scenes measured on genuine controllers (hue-digital-strip GradientSet, 75 per type).
HUE_GRADIENT_SCENES = ["amber_bloom", "artic_aurora", "autumn_gold", "beginnings", "blood moon", "blossom", "blue_lagoon", "blue_planet", "cancun", "chinatown", "city_of_love", "colour_burst", "crocus", "crystalline", "disturbia", "emerald_flutter", "emerald_isle", "fairfax", "festive_fun", "first_light", "forest_adventure", "frosty_dawn", "galaxy", "glitz_and_glam", "golden_pond", "golden_star", "hal", "honolulu", "horizon", "ibiza", "lake_mist", "lake_placid", "lily", "lovebirds", "magneto", "memento", "miami", "midsummer_sun", "midwinter", "moonlight", "motown", "mountain_breeze", "narcissa", "nebula", "ocean_dawn", "orange_fields", "osaka", "painted_sky", "palm_beach", "precious", "promise", "resplendent", "rio", "rosy_sparkle", "ruby_romance", "runy_glow", "savanna_sunset", "scarlet_dream", "silent_night", "smitten", "soho", "spring_blossom", "spring_lake", "starlight", "sunday_morning", "sundown", "sunflare", "tokyo", "tropical_twilight", "tyrell", "under_the_tree", "valley_dawn", "vapor_wave", "winter_beauty", "winter_mountain"]


@register_addressable_effect(
    "hue_gradient",
    HueGradientEffect,
    "Hue gradient",
    {cv.Required(CONF_SCENE): cv.one_of(*HUE_GRADIENT_SCENES, lower=True)},
)
async def hue_gradient_effect_to_code(config, effect_id):
    var = cg.new_Pvariable(effect_id, config[CONF_NAME])
    cg.add(var.set_scene(config[CONF_SCENE]))
    return var

CONFIG_SCHEMA = light.ADDRESSABLE_LIGHT_SCHEMA.extend(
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
        # Animation when the light is switched on/off: "wipe" lights the segments one after
        # the other from the controller end (and retracts them when switched off).
        cv.Optional(CONF_POWER_ANIMATION, default="none"): cv.one_of("none", "wipe", lower=True),
        cv.Optional(CONF_POWER_ANIMATION_LENGTH, default="1s"): cv.positive_time_period_milliseconds,
        # Switch-off wipe: "from_end" = segments go dark from the far end back to the
        # controller (default); "from_controller" = from the controller towards the far end.
        cv.Optional(CONF_POWER_OFF_DIRECTION, default="from_end"): cv.one_of("from_end", "from_controller", lower=True),
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_OUTPUT_ID])
    await light.register_light(var, config)
    await cg.register_component(var, config)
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
    if config[CONF_POWER_ANIMATION] == "wipe":
        cg.add(var.set_power_animation(config[CONF_POWER_ANIMATION_LENGTH].total_milliseconds))
        cg.add(var.set_power_off_from_controller(config[CONF_POWER_OFF_DIRECTION] == "from_controller"))
    # ESPHome only builds explicitly requested IDF components (same as esp32_rmt_led_strip).
    include_builtin_idf_component("esp_driver_rmt")
    include_builtin_idf_component("esp_driver_gpio")
    cg.add_library("hue-digital-strip", None, f"{HUE_STRIP_LIB_REPO}#{HUE_STRIP_LIB_REF}")

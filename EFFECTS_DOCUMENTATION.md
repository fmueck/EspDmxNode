# NeoPixel Effects Documentation

## Overview
This implementation adds support for standalone neopixel effects that can run independently of DMX/ArtNet input. When an effect is enabled on a pixel port, the effect engine takes over and generates the output, overriding any incoming DMX/ArtNet data on that port.

## Supported Effects

### 1. Fire Effect (mode = 1)
Simulates realistic fire with configurable parameters.

**Parameters:**
- `speed` (0-255): Animation speed. Higher = faster.
- `brightness` (0-255): Overall brightness.
- `cooling` (0-255): How quickly the fire cools down. Higher = more aggressive cooling.
- `sparking` (0-255): Probability of new sparks. Higher = more sparks.
- `color_temp` (0-255): Color temperature. 0 = cool/blue tones, 128 = normal, 255 = hot/white tones.

**Example:**
```json
{
  "port_a": {
    "effect_mode": 1,
    "fire": {
      "speed": 120,
      "brightness": 255,
      "cooling": 50,
      "sparking": 120,
      "color_temp": 128
    }
  }
}
```

### 2. Rainbow Effect (mode = 2)
Displays a rainbow color cycle across the pixel strip.

**Parameters:**
- `speed` (0-255): Animation speed.
- `brightness` (0-255): Overall brightness.
- `hue_range` (0-255): Range of hues to display. 255 = full rainbow, lower values = narrower color range.

**Example:**
```json
{
  "port_a": {
    "effect_mode": 2,
    "rainbow": {
      "speed": 128,
      "brightness": 255,
      "hue_range": 255
    }
  }
}
```

### 3. Twinkle Effect (mode = 3)
Random twinkling stars effect.

**Parameters:**
- `speed` (0-255): Animation speed.
- `brightness` (0-255): Overall brightness.
- `density` (0-255): How many pixels twinkle. Higher = more twinkles.
- `color_r`, `color_g`, `color_b` (0-255): RGB color of the twinkles.

**Example:**
```json
{
  "port_a": {
    "effect_mode": 3,
    "twinkle": {
      "speed": 100,
      "brightness": 255,
      "density": 50,
      "color_r": 255,
      "color_g": 255,
      "color_b": 255
    }
  }
}
```

### 4. Chase Effect (mode = 4)
Color chase/runner effect.

**Parameters:**
- `speed` (0-255): Animation speed.
- `brightness` (0-255): Overall brightness.
- `size` (1-255): Size of the chase segment in pixels.
- `color_r`, `color_g`, `color_b` (0-255): RGB color of the chase.

**Example:**
```json
{
  "port_a": {
    "effect_mode": 4,
    "chase": {
      "speed": 100,
      "brightness": 255,
      "size": 5,
      "color_r": 255,
      "color_g": 0,
      "color_b": 0
    }
  }
}
```

## Usage

### Web API

#### Get Current Effect Configuration
```
GET /effects
```

Returns JSON with current effect configuration for both ports.

#### Save Effect Configuration
```
POST /effects/save
Content-Type: application/json

{
  "port_a": {
    "effect_mode": 1,
    "fire": {
      "speed": 120,
      "brightness": 255,
      "cooling": 50,
      "sparking": 120,
      "color_temp": 128
    }
  },
  "port_b": {
    "effect_mode": 2,
    "rainbow": {
      "speed": 128,
      "brightness": 255,
      "hue_range": 255
    }
  }
}
```

Configuration is automatically saved to EEPROM and will persist across reboots.

### MQTT Control

#### Set Effect Mode on Port A
```
Topic: <mqtt_prefix>/<mqtt_group>/effect_a
Payload: 0-4 (0=none, 1=fire, 2=rainbow, 3=twinkle, 4=chase)
```

#### Set Effect Mode on Port B
```
Topic: <mqtt_prefix>/<mqtt_group>/effect_b
Payload: 0-4
```

**Example:**
```
mosquitto_pub -h broker.local -t "dmx/node1/effect_a" -m "1"
```

This sets port A to fire effect mode.

### Configuration Persistence

All effect configurations are stored in the device's EEPROM and will be loaded automatically at startup. The effect mode and all parameters for each effect are preserved across power cycles.

## Implementation Details

- Effects only run when `effect_mode` is > 0 AND the port type is configured as `PORT_PIXELS`.
- When an effect is active, DMX/ArtNet input is ignored for that port.
- Setting `effect_mode` to 0 disables effects and returns control to DMX/ArtNet input.
- Each port (A and B) can run different effects independently.
- The fire effect uses dynamic memory allocation for the heat array, which is sized based on the number of pixels.
- All effects run asynchronously in the main loop and do not block DMX output on other ports.

## Performance Considerations

- Effects are optimized to run on ESP8266 hardware.
- Update intervals are internally controlled based on the speed parameter to maintain smooth animation while not overloading the CPU.
- The fire effect is the most CPU-intensive due to heat diffusion calculations.
- Tested with up to 170 pixels per port (full DMX universe).

## Troubleshooting

**Effects not working:**
1. Verify the port is configured as `PORT_PIXELS` (not `PORT_DMX`).
2. Check that `effect_mode` is set to a valid value (1-4).
3. Ensure the port is enabled in the main configuration.
4. Check logs for any initialization errors.

**Effects appear jerky or slow:**
- Increase the `speed` parameter.
- Reduce the number of pixels if using a very long strip.

**Fire effect looks wrong:**
- Adjust `cooling` and `sparking` parameters. Lower cooling = taller flames.
- Adjust `color_temp` for desired color palette.

**Colors don't match expectations:**
- Verify your pixel type (SK6812, WS2811, WS2812) is correctly configured.
- The library uses GRB color order by default.

## Future Enhancements

Potential additions for future versions:
- More effect types (meteor, scanner, comet, etc.)
- Effect parameter adjustment via MQTT
- Multiple effects running in zones on the same port
- Effect blending/crossfading
- Beat-reactive effects (with audio input)

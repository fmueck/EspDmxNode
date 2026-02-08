#ifndef ESPDMXNODE_EFFECTS_H
#define ESPDMXNODE_EFFECTS_H

#include <NeoPixelBus.h>

// Effect types
enum EFFECT_TYPE {
    EFFECT_NONE = 0,      // No effect, use DMX/ArtNet input
    EFFECT_FIRE = 1,      // Fire effect
    EFFECT_RAINBOW = 2,   // Rainbow cycle
    EFFECT_TWINKLE = 3,   // Random twinkling
    EFFECT_CHASE = 4      // Color chase
};

// Effect state for fire
typedef struct {
    uint8_t *heat;           // Heat array for fire effect
    uint32_t last_update;    // Last update time
} fire_state_t;

// Effect state for rainbow
typedef struct {
    uint16_t hue_offset;     // Current hue offset
    uint32_t last_update;    // Last update time
} rainbow_state_t;

// Effect state for twinkle
typedef struct {
    uint32_t last_update;    // Last update time
} twinkle_state_t;

// Effect state for chase
typedef struct {
    uint16_t position;       // Current position
    uint32_t last_update;    // Last update time
} chase_state_t;

// Global effect state
fire_state_t fire_state_a, fire_state_b;
rainbow_state_t rainbow_state_a, rainbow_state_b;
twinkle_state_t twinkle_state_a, twinkle_state_b;
chase_state_t chase_state_a, chase_state_b;

// Forward declarations
void effects_init();
void effects_cleanup();
void effects_update();
void effect_fire_init(uint8_t port);
void effect_fire_cleanup(uint8_t port);
void effect_fire_update(uint8_t port, NeoPixelBus<NeoGrbFeature, NeoEsp8266Uart0800KbpsMethod> *pixels, fire_config_t *cfg, fire_state_t *state);
void effect_rainbow_update(uint8_t port, NeoPixelBus<NeoGrbFeature, NeoEsp8266Uart0800KbpsMethod> *pixels, rainbow_config_t *cfg, rainbow_state_t *state);
void effect_rainbow_update_portb(NeoPixelBus<NeoGrbFeature, NeoEsp8266Uart1800KbpsMethod> *pixels, rainbow_config_t *cfg, rainbow_state_t *state);
void effect_twinkle_update(uint8_t port, NeoPixelBus<NeoGrbFeature, NeoEsp8266Uart0800KbpsMethod> *pixels, twinkle_config_t *cfg, twinkle_state_t *state);
void effect_twinkle_update_portb(NeoPixelBus<NeoGrbFeature, NeoEsp8266Uart1800KbpsMethod> *pixels, twinkle_config_t *cfg, twinkle_state_t *state);
void effect_chase_update(uint8_t port, NeoPixelBus<NeoGrbFeature, NeoEsp8266Uart0800KbpsMethod> *pixels, chase_config_t *cfg, chase_state_t *state);
void effect_chase_update_portb(NeoPixelBus<NeoGrbFeature, NeoEsp8266Uart1800KbpsMethod> *pixels, chase_config_t *cfg, chase_state_t *state);

// Helper function to convert HSL to RGB
RgbColor HslToRgb(float h, float s, float l)
{
    float r, g, b;

    if (s == 0.0f) {
        r = g = b = l; // achromatic
    } else {
        auto hue2rgb = [](float p, float q, float t) {
            if (t < 0.0f) t += 1.0f;
            if (t > 1.0f) t -= 1.0f;
            if (t < 1.0f/6.0f) return p + (q - p) * 6.0f * t;
            if (t < 1.0f/2.0f) return q;
            if (t < 2.0f/3.0f) return p + (q - p) * (2.0f/3.0f - t) * 6.0f;
            return p;
        };

        float q = l < 0.5f ? l * (1.0f + s) : l + s - l * s;
        float p = 2.0f * l - q;
        r = hue2rgb(p, q, h + 1.0f/3.0f);
        g = hue2rgb(p, q, h);
        b = hue2rgb(p, q, h - 1.0f/3.0f);
    }

    return RgbColor((uint8_t)(r * 255.0f), (uint8_t)(g * 255.0f), (uint8_t)(b * 255.0f));
}

// Initialize effects system
void effects_init()
{
    memset(&fire_state_a, 0, sizeof(fire_state_a));
    memset(&fire_state_b, 0, sizeof(fire_state_b));
    memset(&rainbow_state_a, 0, sizeof(rainbow_state_a));
    memset(&rainbow_state_b, 0, sizeof(rainbow_state_b));
    memset(&twinkle_state_a, 0, sizeof(twinkle_state_a));
    memset(&twinkle_state_b, 0, sizeof(twinkle_state_b));
    memset(&chase_state_a, 0, sizeof(chase_state_a));
    memset(&chase_state_b, 0, sizeof(chase_state_b));

    // Initialize fire state for both ports
    if (config.port_a.enabled && config.port_a.type == PORT_PIXELS && config.port_a.effect_mode == EFFECT_FIRE)
        effect_fire_init(0);
    if (config.port_b.enabled && config.port_b.type == PORT_PIXELS && config.port_b.effect_mode == EFFECT_FIRE)
        effect_fire_init(1);
}

// Cleanup effects system
void effects_cleanup()
{
    effect_fire_cleanup(0);
    effect_fire_cleanup(1);
}

// Initialize fire effect for a port
void effect_fire_init(uint8_t port)
{
    uint16_t num_pixels = port == 0 ? config.port_a.num_channels : config.port_b.num_channels;
    fire_state_t *state = port == 0 ? &fire_state_a : &fire_state_b;
    
    if (state->heat != NULL)
        free(state->heat);
    
    state->heat = (uint8_t *)malloc(num_pixels * sizeof(uint8_t));
    if (state->heat != NULL)
        memset(state->heat, 0, num_pixels);
    state->last_update = millis();
}

// Cleanup fire effect for a port
void effect_fire_cleanup(uint8_t port)
{
    fire_state_t *state = port == 0 ? &fire_state_a : &fire_state_b;
    if (state->heat != NULL)
    {
        free(state->heat);
        state->heat = NULL;
    }
}

// Fire effect implementation
void effect_fire_update(uint8_t port, NeoPixelBus<NeoGrbFeature, NeoEsp8266Uart0800KbpsMethod> *pixels, fire_config_t *cfg, fire_state_t *state)
{
    if (pixels == NULL || state->heat == NULL)
        return;

    uint16_t num_pixels = pixels->PixelCount();
    uint32_t now = millis();
    
    // Calculate update interval based on speed (higher speed = more frequent updates)
    uint32_t update_interval = map(255 - cfg->speed, 0, 255, 10, 100);
    
    if (now - state->last_update < update_interval)
        return;
    
    state->last_update = now;

    // Step 1: Cool down every cell a little
    for (uint16_t i = 0; i < num_pixels; i++)
    {
        uint8_t cooldown = random(0, ((cfg->cooling * 10) / num_pixels) + 2);
        if (cooldown > state->heat[i])
            state->heat[i] = 0;
        else
            state->heat[i] = state->heat[i] - cooldown;
    }

    // Step 2: Heat from each cell drifts up and diffuses a little
    for (uint16_t k = num_pixels - 1; k >= 2; k--)
    {
        state->heat[k] = (state->heat[k - 1] + state->heat[k - 2] + state->heat[k - 2]) / 3;
    }

    // Step 3: Randomly ignite new sparks near the bottom
    if (random(255) < cfg->sparking)
    {
        uint16_t y = random(7);
        state->heat[y] = min(255, state->heat[y] + random(160, 255));
    }

    // Step 4: Convert heat to LED colors
    for (uint16_t j = 0; j < num_pixels; j++)
    {
        uint8_t heat = state->heat[j];
        
        // Scale heat based on brightness
        heat = scale(heat, (float)cfg->brightness / 255.0f);
        
        // Apply color temperature
        uint8_t t192 = scale(heat, 191.0f / 255.0f);
        uint8_t heatramp = t192 & 0x3F; // 0..63
        heatramp <<= 2; // scale up to 0..252

        RgbColor color;
        if (t192 > 0x80)
        {
            // Hottest: white with color temp adjustment
            uint8_t temp_offset = map(cfg->color_temp, 0, 255, 0, 64);
            color = RgbColor(255, 255 - temp_offset, heatramp);
        }
        else if (t192 > 0x40)
        {
            // Medium: yellow to orange based on color temp
            uint8_t temp_r = map(cfg->color_temp, 0, 255, 200, 255);
            color = RgbColor(temp_r, heatramp, 0);
        }
        else
        {
            // Coolest: red to dark based on color temp
            uint8_t temp_r = map(cfg->color_temp, 0, 255, 100, heatramp);
            color = RgbColor(temp_r, 0, 0);
        }
        
        pixels->SetPixelColor(j, color);
    }
    
    pixels->Show();
}

// Rainbow effect implementation
void effect_rainbow_update(uint8_t port, NeoPixelBus<NeoGrbFeature, NeoEsp8266Uart0800KbpsMethod> *pixels, rainbow_config_t *cfg, rainbow_state_t *state)
{
    if (pixels == NULL)
        return;

    uint16_t num_pixels = pixels->PixelCount();
    uint32_t now = millis();
    
    uint32_t update_interval = map(255 - cfg->speed, 0, 255, 10, 100);
    
    if (now - state->last_update < update_interval)
        return;
    
    state->last_update = now;
    state->hue_offset = (state->hue_offset + 1) % 360;

    for (uint16_t i = 0; i < num_pixels; i++)
    {
        float hue = ((float)state->hue_offset + ((float)i * 360.0f / (float)num_pixels)) / 360.0f;
        if (hue > 1.0f) hue -= 1.0f;
        
        // Apply hue range
        hue = hue * ((float)cfg->hue_range / 255.0f);
        
        RgbColor color = HslToRgb(hue, 1.0f, 0.5f);
        
        // Apply brightness
        color.R = scale(color.R, (float)cfg->brightness / 255.0f);
        color.G = scale(color.G, (float)cfg->brightness / 255.0f);
        color.B = scale(color.B, (float)cfg->brightness / 255.0f);
        
        pixels->SetPixelColor(i, color);
    }
    
    pixels->Show();
}

// Rainbow effect for port B (different pixel type)
void effect_rainbow_update_portb(NeoPixelBus<NeoGrbFeature, NeoEsp8266Uart1800KbpsMethod> *pixels, rainbow_config_t *cfg, rainbow_state_t *state)
{
    if (pixels == NULL)
        return;

    uint16_t num_pixels = pixels->PixelCount();
    uint32_t now = millis();
    
    uint32_t update_interval = map(255 - cfg->speed, 0, 255, 10, 100);
    
    if (now - state->last_update < update_interval)
        return;
    
    state->last_update = now;
    state->hue_offset = (state->hue_offset + 1) % 360;

    for (uint16_t i = 0; i < num_pixels; i++)
    {
        float hue = ((float)state->hue_offset + ((float)i * 360.0f / (float)num_pixels)) / 360.0f;
        if (hue > 1.0f) hue -= 1.0f;
        
        hue = hue * ((float)cfg->hue_range / 255.0f);
        
        RgbColor color = HslToRgb(hue, 1.0f, 0.5f);
        
        color.R = scale(color.R, (float)cfg->brightness / 255.0f);
        color.G = scale(color.G, (float)cfg->brightness / 255.0f);
        color.B = scale(color.B, (float)cfg->brightness / 255.0f);
        
        pixels->SetPixelColor(i, color);
    }
    
    pixels->Show();
}

// Twinkle effect implementation
void effect_twinkle_update(uint8_t port, NeoPixelBus<NeoGrbFeature, NeoEsp8266Uart0800KbpsMethod> *pixels, twinkle_config_t *cfg, twinkle_state_t *state)
{
    if (pixels == NULL)
        return;

    uint16_t num_pixels = pixels->PixelCount();
    uint32_t now = millis();
    
    uint32_t update_interval = map(255 - cfg->speed, 0, 255, 20, 200);
    
    if (now - state->last_update < update_interval)
        return;
    
    state->last_update = now;

    // Fade all pixels slightly
    for (uint16_t i = 0; i < num_pixels; i++)
    {
        RgbColor current = pixels->GetPixelColor(i);
        current.R = scale(current.R, 0.95f);
        current.G = scale(current.G, 0.95f);
        current.B = scale(current.B, 0.95f);
        pixels->SetPixelColor(i, current);
    }

    // Add new twinkles based on density
    uint16_t num_new_twinkles = map(cfg->density, 0, 255, 0, num_pixels / 10);
    for (uint16_t i = 0; i < num_new_twinkles; i++)
    {
        uint16_t pixel = random(num_pixels);
        RgbColor color(cfg->color_r, cfg->color_g, cfg->color_b);
        color.R = scale(color.R, (float)cfg->brightness / 255.0f);
        color.G = scale(color.G, (float)cfg->brightness / 255.0f);
        color.B = scale(color.B, (float)cfg->brightness / 255.0f);
        pixels->SetPixelColor(pixel, color);
    }
    
    pixels->Show();
}

// Twinkle effect for port B
void effect_twinkle_update_portb(NeoPixelBus<NeoGrbFeature, NeoEsp8266Uart1800KbpsMethod> *pixels, twinkle_config_t *cfg, twinkle_state_t *state)
{
    if (pixels == NULL)
        return;

    uint16_t num_pixels = pixels->PixelCount();
    uint32_t now = millis();
    
    uint32_t update_interval = map(255 - cfg->speed, 0, 255, 20, 200);
    
    if (now - state->last_update < update_interval)
        return;
    
    state->last_update = now;

    for (uint16_t i = 0; i < num_pixels; i++)
    {
        RgbColor current = pixels->GetPixelColor(i);
        current.R = scale(current.R, 0.95f);
        current.G = scale(current.G, 0.95f);
        current.B = scale(current.B, 0.95f);
        pixels->SetPixelColor(i, current);
    }

    uint16_t num_new_twinkles = map(cfg->density, 0, 255, 0, num_pixels / 10);
    for (uint16_t i = 0; i < num_new_twinkles; i++)
    {
        uint16_t pixel = random(num_pixels);
        RgbColor color(cfg->color_r, cfg->color_g, cfg->color_b);
        color.R = scale(color.R, (float)cfg->brightness / 255.0f);
        color.G = scale(color.G, (float)cfg->brightness / 255.0f);
        color.B = scale(color.B, (float)cfg->brightness / 255.0f);
        pixels->SetPixelColor(pixel, color);
    }
    
    pixels->Show();
}

// Chase effect implementation
void effect_chase_update(uint8_t port, NeoPixelBus<NeoGrbFeature, NeoEsp8266Uart0800KbpsMethod> *pixels, chase_config_t *cfg, chase_state_t *state)
{
    if (pixels == NULL)
        return;

    uint16_t num_pixels = pixels->PixelCount();
    uint32_t now = millis();
    
    uint32_t update_interval = map(255 - cfg->speed, 0, 255, 20, 200);
    
    if (now - state->last_update < update_interval)
        return;
    
    state->last_update = now;
    state->position = (state->position + 1) % num_pixels;

    // Clear all pixels
    for (uint16_t i = 0; i < num_pixels; i++)
        pixels->SetPixelColor(i, RgbColor(0, 0, 0));

    // Light up chase segment
    for (uint16_t i = 0; i < cfg->size && i < num_pixels; i++)
    {
        uint16_t pixel = (state->position + i) % num_pixels;
        RgbColor color(cfg->color_r, cfg->color_g, cfg->color_b);
        color.R = scale(color.R, (float)cfg->brightness / 255.0f);
        color.G = scale(color.G, (float)cfg->brightness / 255.0f);
        color.B = scale(color.B, (float)cfg->brightness / 255.0f);
        pixels->SetPixelColor(pixel, color);
    }
    
    pixels->Show();
}

// Chase effect for port B
void effect_chase_update_portb(NeoPixelBus<NeoGrbFeature, NeoEsp8266Uart1800KbpsMethod> *pixels, chase_config_t *cfg, chase_state_t *state)
{
    if (pixels == NULL)
        return;

    uint16_t num_pixels = pixels->PixelCount();
    uint32_t now = millis();
    
    uint32_t update_interval = map(255 - cfg->speed, 0, 255, 20, 200);
    
    if (now - state->last_update < update_interval)
        return;
    
    state->last_update = now;
    state->position = (state->position + 1) % num_pixels;

    for (uint16_t i = 0; i < num_pixels; i++)
        pixels->SetPixelColor(i, RgbColor(0, 0, 0));

    for (uint16_t i = 0; i < cfg->size && i < num_pixels; i++)
    {
        uint16_t pixel = (state->position + i) % num_pixels;
        RgbColor color(cfg->color_r, cfg->color_g, cfg->color_b);
        color.R = scale(color.R, (float)cfg->brightness / 255.0f);
        color.G = scale(color.G, (float)cfg->brightness / 255.0f);
        color.B = scale(color.B, (float)cfg->brightness / 255.0f);
        pixels->SetPixelColor(pixel, color);
    }
    
    pixels->Show();
}

// Main effects update function - called from main loop
void effects_update()
{
    // Update port A effects
    if (config.port_a.enabled && config.port_a.type == PORT_PIXELS && pixelsA != NULL)
    {
        switch (config.port_a.effect_mode)
        {
            case EFFECT_FIRE:
                effect_fire_update(0, pixelsA, &config.port_a.fire_cfg, &fire_state_a);
                break;
            case EFFECT_RAINBOW:
                effect_rainbow_update(0, pixelsA, &config.port_a.rainbow_cfg, &rainbow_state_a);
                break;
            case EFFECT_TWINKLE:
                effect_twinkle_update(0, pixelsA, &config.port_a.twinkle_cfg, &twinkle_state_a);
                break;
            case EFFECT_CHASE:
                effect_chase_update(0, pixelsA, &config.port_a.chase_cfg, &chase_state_a);
                break;
            case EFFECT_NONE:
            default:
                // No effect, use normal DMX/ArtNet input
                break;
        }
    }

    // Update port B effects
    if (config.port_b.enabled && config.port_b.type == PORT_PIXELS && pixelsB != NULL)
    {
        switch (config.port_b.effect_mode)
        {
            case EFFECT_FIRE:
                // Port B uses different NeoPixelBus type, but we can reuse the logic
                // This is a bit of code duplication but necessary due to template types
                {
                    fire_config_t *cfg = &config.port_b.fire_cfg;
                    fire_state_t *state = &fire_state_b;
                    
                    if (state->heat == NULL)
                        break;

                    uint16_t num_pixels = pixelsB->PixelCount();
                    uint32_t now = millis();
                    uint32_t update_interval = map(255 - cfg->speed, 0, 255, 10, 100);
                    
                    if (now - state->last_update >= update_interval)
                    {
                        state->last_update = now;

                        for (uint16_t i = 0; i < num_pixels; i++)
                        {
                            uint8_t cooldown = random(0, ((cfg->cooling * 10) / num_pixels) + 2);
                            if (cooldown > state->heat[i])
                                state->heat[i] = 0;
                            else
                                state->heat[i] = state->heat[i] - cooldown;
                        }

                        for (uint16_t k = num_pixels - 1; k >= 2; k--)
                            state->heat[k] = (state->heat[k - 1] + state->heat[k - 2] + state->heat[k - 2]) / 3;

                        if (random(255) < cfg->sparking)
                        {
                            uint16_t y = random(7);
                            state->heat[y] = min(255, state->heat[y] + random(160, 255));
                        }

                        for (uint16_t j = 0; j < num_pixels; j++)
                        {
                            uint8_t heat = state->heat[j];
                            heat = scale(heat, (float)cfg->brightness / 255.0f);
                            uint8_t t192 = scale(heat, 191.0f / 255.0f);
                            uint8_t heatramp = t192 & 0x3F;
                            heatramp <<= 2;

                            RgbColor color;
                            if (t192 > 0x80)
                            {
                                uint8_t temp_offset = map(cfg->color_temp, 0, 255, 0, 64);
                                color = RgbColor(255, 255 - temp_offset, heatramp);
                            }
                            else if (t192 > 0x40)
                            {
                                uint8_t temp_r = map(cfg->color_temp, 0, 255, 200, 255);
                                color = RgbColor(temp_r, heatramp, 0);
                            }
                            else
                            {
                                uint8_t temp_r = map(cfg->color_temp, 0, 255, 100, heatramp);
                                color = RgbColor(temp_r, 0, 0);
                            }
                            
                            pixelsB->SetPixelColor(j, color);
                        }
                        
                        pixelsB->Show();
                    }
                }
                break;
            case EFFECT_RAINBOW:
                effect_rainbow_update_portb(pixelsB, &config.port_b.rainbow_cfg, &rainbow_state_b);
                break;
            case EFFECT_TWINKLE:
                effect_twinkle_update_portb(pixelsB, &config.port_b.twinkle_cfg, &twinkle_state_b);
                break;
            case EFFECT_CHASE:
                effect_chase_update_portb(pixelsB, &config.port_b.chase_cfg, &chase_state_b);
                break;
            case EFFECT_NONE:
            default:
                break;
        }
    }
}

#endif

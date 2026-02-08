#ifndef ESPDMXNODE_WEB_H
#define ESPDMXNODE_WEB_H

#include <ESPAsyncTCP.h>
#include <ESPAsyncWebServer.h>

// Include gzipped web app
#include "web_app/dist/index.html.gz.h"

const char CONTENTTYPE_HTML[] = "text/html";
const char CONTENTTYPE_TEXT[] = "text/plain";
const char CONTENTTYPE_JSON[] = "application/json";

const int HTTPSTATUS_OK = 200;
const int HTTPSTATUS_NOTFOUND = 404;
const int HTTPSTATUS_ERROR = 500;

AsyncWebServer webServer(HTTP_PORT);

// https://github.com/me-no-dev/ESPAsyncWebServer/pull/391
class OneParamRewrite : public AsyncWebRewrite
{
protected:
    String _urlPrefix;
    int _paramIndex;
    String _paramsBackup;

public:
    OneParamRewrite(const char *from, const char *to) : AsyncWebRewrite(from, to)
    {
        _paramIndex = _from.indexOf('{');

        if (_paramIndex >= 0 && _from.endsWith("}"))
        {
            _urlPrefix = _from.substring(0, _paramIndex);
            int index = _params.indexOf('{');
            if (index >= 0)
                _params = _params.substring(0, index);
        }
        else
            _urlPrefix = _from;

        _paramsBackup = _params;
    }

    bool match(AsyncWebServerRequest *request) override
    {
        if (request->url().startsWith(_urlPrefix))
        {
            if (_paramIndex >= 0)
                _params = _paramsBackup + request->url().substring(_paramIndex);
            else
                _params = _paramsBackup;
            return true;
        }
        else
            return false;
    }
};

bool web_check_ota_auth(AsyncWebServerRequest *request)
{
    AsyncWebHeader *authHeader = request->getHeader(PSTR("Auth"));
    if (authHeader == NULL ||
        strcmp(authHeader->value().c_str(), default_ota_password) != 0)
    {
        return false;
    }
    return true;
}

void web_init()
{
    #pragma region NODE ENDPOINTS
    auto indexHandler = ([](AsyncWebServerRequest *request) {
        // Client still has a valid cached version
        if (request->header("If-Modified-Since").equals(WEBAPP_LASTMODIFIED))
            request->send(304);
        // Send the gzipped webapp from PROGMEM
        else
        {
            AsyncWebServerResponse *response = request->beginResponse_P(HTTPSTATUS_OK, CONTENTTYPE_HTML, WEBAPP_COMPRESSED, WEBAPP_COMPRESSED_LEN);
            response->addHeader("Last-Modified", WEBAPP_LASTMODIFIED);
            response->addHeader("Content-Encoding", "gzip");
            request->send(response);
        }
    });
    webServer.on(PSTR("/"), HTTP_GET, indexHandler);
    webServer.on(PSTR("/status"), HTTP_GET, [](AsyncWebServerRequest *request) {
        request->send(HTTPSTATUS_OK, CONTENTTYPE_JSON, status_print());
    });
    webServer.on(PSTR("/logs"), HTTP_GET, [](AsyncWebServerRequest *request) {
        AsyncResponseStream *response = request->beginResponseStream(CONTENTTYPE_TEXT);
        uint8_t logIdx = logEntries < LOG_BUFFER_ENTRIES ? 0 : curLogIdx;
        while (true)
        {
            response->println(logBuffer[logIdx]);
            logIdx = (logIdx + 1) % LOG_BUFFER_ENTRIES;
            if (logIdx == curLogIdx)
            break;
        }
        request->send(response);
    });
    webServer.on(PSTR("/settings"), HTTP_GET, [](AsyncWebServerRequest *request) {
        request->send(HTTPSTATUS_OK, CONTENTTYPE_JSON, config_print());
    });
    webServer.on(PSTR("/settings/save"), HTTP_POST, [](AsyncWebServerRequest *request) {
            // Do nothing, see: https://github.com/me-no-dev/ESPAsyncWebServer/issues/195#issuecomment-379458163
        }, NULL, [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) {
            if (index == 0)
            config_string_buf[0] = 0;

            strncpy(config_string_buf + index, (char *)data, len);

            if (index + len == total)
            {
                if (config_parse(config_string_buf, total))
                {
                    config_save();

                    request->send(HTTPSTATUS_OK);

                    if (wifi_ap_started)
                        WiFi.softAPdisconnect();

                    restart();
                }
                else
                    request->send(HTTPSTATUS_ERROR);
            }
        }
    );
    webServer.on(PSTR("/settings/reset"), HTTP_GET, [](AsyncWebServerRequest *request) {
        config_reset();
        request->send(HTTPSTATUS_OK);
        restart();
    });
    webServer.on(PSTR("/networks"), HTTP_GET, [](AsyncWebServerRequest *request) {
        DynamicJsonDocument doc(2048);
        JsonArray arr = doc.to<JsonArray>();

        int16_t status = WiFi.scanComplete();
        if (status == WIFI_SCAN_FAILED)
            WiFi.scanNetworks(true);
        else if (status >= 0)
        {
            for (int i = 0; i < status; i++)
            {
                JsonObject netObj = arr.createNestedObject();
                netObj[F("ssid")] = WiFi.SSID(i);
                netObj[F("rssi")] = WiFi.RSSI(i);
            }
            
            WiFi.scanDelete();

            AsyncResponseStream *response = request->beginResponseStream(CONTENTTYPE_JSON);
            serializeJson(arr, *response);
            request->send(response);
        }
    });
    webServer.on(PSTR("/testoutput"), HTTP_GET, [](AsyncWebServerRequest *request) {
        request->send(HTTPSTATUS_OK);
        out_isTestingOutput = true;
    });
    
    // Effect API endpoints
    webServer.on(PSTR("/effects"), HTTP_GET, [](AsyncWebServerRequest *request) {
        DynamicJsonDocument doc(1024);
        JsonObject portA = doc.createNestedObject("port_a");
        portA["effect_mode"] = config.port_a.effect_mode;
        JsonObject fireA = portA.createNestedObject("fire");
        fireA["speed"] = config.port_a.fire_cfg.speed;
        fireA["brightness"] = config.port_a.fire_cfg.brightness;
        fireA["cooling"] = config.port_a.fire_cfg.cooling;
        fireA["sparking"] = config.port_a.fire_cfg.sparking;
        fireA["color_temp"] = config.port_a.fire_cfg.color_temp;
        JsonObject rainbowA = portA.createNestedObject("rainbow");
        rainbowA["speed"] = config.port_a.rainbow_cfg.speed;
        rainbowA["brightness"] = config.port_a.rainbow_cfg.brightness;
        rainbowA["hue_range"] = config.port_a.rainbow_cfg.hue_range;
        JsonObject twinkleA = portA.createNestedObject("twinkle");
        twinkleA["speed"] = config.port_a.twinkle_cfg.speed;
        twinkleA["brightness"] = config.port_a.twinkle_cfg.brightness;
        twinkleA["density"] = config.port_a.twinkle_cfg.density;
        twinkleA["color_r"] = config.port_a.twinkle_cfg.color_r;
        twinkleA["color_g"] = config.port_a.twinkle_cfg.color_g;
        twinkleA["color_b"] = config.port_a.twinkle_cfg.color_b;
        JsonObject chaseA = portA.createNestedObject("chase");
        chaseA["speed"] = config.port_a.chase_cfg.speed;
        chaseA["brightness"] = config.port_a.chase_cfg.brightness;
        chaseA["size"] = config.port_a.chase_cfg.size;
        chaseA["color_r"] = config.port_a.chase_cfg.color_r;
        chaseA["color_g"] = config.port_a.chase_cfg.color_g;
        chaseA["color_b"] = config.port_a.chase_cfg.color_b;

        JsonObject portB = doc.createNestedObject("port_b");
        portB["effect_mode"] = config.port_b.effect_mode;
        JsonObject fireB = portB.createNestedObject("fire");
        fireB["speed"] = config.port_b.fire_cfg.speed;
        fireB["brightness"] = config.port_b.fire_cfg.brightness;
        fireB["cooling"] = config.port_b.fire_cfg.cooling;
        fireB["sparking"] = config.port_b.fire_cfg.sparking;
        fireB["color_temp"] = config.port_b.fire_cfg.color_temp;
        JsonObject rainbowB = portB.createNestedObject("rainbow");
        rainbowB["speed"] = config.port_b.rainbow_cfg.speed;
        rainbowB["brightness"] = config.port_b.rainbow_cfg.brightness;
        rainbowB["hue_range"] = config.port_b.rainbow_cfg.hue_range;
        JsonObject twinkleB = portB.createNestedObject("twinkle");
        twinkleB["speed"] = config.port_b.twinkle_cfg.speed;
        twinkleB["brightness"] = config.port_b.twinkle_cfg.brightness;
        twinkleB["density"] = config.port_b.twinkle_cfg.density;
        twinkleB["color_r"] = config.port_b.twinkle_cfg.color_r;
        twinkleB["color_g"] = config.port_b.twinkle_cfg.color_g;
        twinkleB["color_b"] = config.port_b.twinkle_cfg.color_b;
        JsonObject chaseB = portB.createNestedObject("chase");
        chaseB["speed"] = config.port_b.chase_cfg.speed;
        chaseB["brightness"] = config.port_b.chase_cfg.brightness;
        chaseB["size"] = config.port_b.chase_cfg.size;
        chaseB["color_r"] = config.port_b.chase_cfg.color_r;
        chaseB["color_g"] = config.port_b.chase_cfg.color_g;
        chaseB["color_b"] = config.port_b.chase_cfg.color_b;

        AsyncResponseStream *response = request->beginResponseStream(CONTENTTYPE_JSON);
        serializeJson(doc, *response);
        request->send(response);
    });
    
    webServer.on(PSTR("/effects/save"), HTTP_POST, [](AsyncWebServerRequest *request) {
            // Do nothing, see body handler below
        }, NULL, [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) {
            if (index + len == total)
            {
                DynamicJsonDocument doc(1024);
                DeserializationError err = deserializeJson(doc, data, len);
                if (err)
                {
                    request->send(HTTPSTATUS_ERROR, CONTENTTYPE_TEXT, PSTR("JSON parse error"));
                    return;
                }

                // Parse port_a effects
                if (doc.containsKey("port_a"))
                {
                    JsonObject portA = doc["port_a"];
                    if (portA.containsKey("effect_mode"))
                        config.port_a.effect_mode = portA["effect_mode"];
                    if (portA.containsKey("fire"))
                    {
                        JsonObject fire = portA["fire"];
                        if (fire.containsKey("speed")) config.port_a.fire_cfg.speed = fire["speed"];
                        if (fire.containsKey("brightness")) config.port_a.fire_cfg.brightness = fire["brightness"];
                        if (fire.containsKey("cooling")) config.port_a.fire_cfg.cooling = fire["cooling"];
                        if (fire.containsKey("sparking")) config.port_a.fire_cfg.sparking = fire["sparking"];
                        if (fire.containsKey("color_temp")) config.port_a.fire_cfg.color_temp = fire["color_temp"];
                    }
                    if (portA.containsKey("rainbow"))
                    {
                        JsonObject rainbow = portA["rainbow"];
                        if (rainbow.containsKey("speed")) config.port_a.rainbow_cfg.speed = rainbow["speed"];
                        if (rainbow.containsKey("brightness")) config.port_a.rainbow_cfg.brightness = rainbow["brightness"];
                        if (rainbow.containsKey("hue_range")) config.port_a.rainbow_cfg.hue_range = rainbow["hue_range"];
                    }
                    if (portA.containsKey("twinkle"))
                    {
                        JsonObject twinkle = portA["twinkle"];
                        if (twinkle.containsKey("speed")) config.port_a.twinkle_cfg.speed = twinkle["speed"];
                        if (twinkle.containsKey("brightness")) config.port_a.twinkle_cfg.brightness = twinkle["brightness"];
                        if (twinkle.containsKey("density")) config.port_a.twinkle_cfg.density = twinkle["density"];
                        if (twinkle.containsKey("color_r")) config.port_a.twinkle_cfg.color_r = twinkle["color_r"];
                        if (twinkle.containsKey("color_g")) config.port_a.twinkle_cfg.color_g = twinkle["color_g"];
                        if (twinkle.containsKey("color_b")) config.port_a.twinkle_cfg.color_b = twinkle["color_b"];
                    }
                    if (portA.containsKey("chase"))
                    {
                        JsonObject chase = portA["chase"];
                        if (chase.containsKey("speed")) config.port_a.chase_cfg.speed = chase["speed"];
                        if (chase.containsKey("brightness")) config.port_a.chase_cfg.brightness = chase["brightness"];
                        if (chase.containsKey("size")) config.port_a.chase_cfg.size = chase["size"];
                        if (chase.containsKey("color_r")) config.port_a.chase_cfg.color_r = chase["color_r"];
                        if (chase.containsKey("color_g")) config.port_a.chase_cfg.color_g = chase["color_g"];
                        if (chase.containsKey("color_b")) config.port_a.chase_cfg.color_b = chase["color_b"];
                    }
                }

                // Parse port_b effects
                if (doc.containsKey("port_b"))
                {
                    JsonObject portB = doc["port_b"];
                    if (portB.containsKey("effect_mode"))
                        config.port_b.effect_mode = portB["effect_mode"];
                    if (portB.containsKey("fire"))
                    {
                        JsonObject fire = portB["fire"];
                        if (fire.containsKey("speed")) config.port_b.fire_cfg.speed = fire["speed"];
                        if (fire.containsKey("brightness")) config.port_b.fire_cfg.brightness = fire["brightness"];
                        if (fire.containsKey("cooling")) config.port_b.fire_cfg.cooling = fire["cooling"];
                        if (fire.containsKey("sparking")) config.port_b.fire_cfg.sparking = fire["sparking"];
                        if (fire.containsKey("color_temp")) config.port_b.fire_cfg.color_temp = fire["color_temp"];
                    }
                    if (portB.containsKey("rainbow"))
                    {
                        JsonObject rainbow = portB["rainbow"];
                        if (rainbow.containsKey("speed")) config.port_b.rainbow_cfg.speed = rainbow["speed"];
                        if (rainbow.containsKey("brightness")) config.port_b.rainbow_cfg.brightness = rainbow["brightness"];
                        if (rainbow.containsKey("hue_range")) config.port_b.rainbow_cfg.hue_range = rainbow["hue_range"];
                    }
                    if (portB.containsKey("twinkle"))
                    {
                        JsonObject twinkle = portB["twinkle"];
                        if (twinkle.containsKey("speed")) config.port_b.twinkle_cfg.speed = twinkle["speed"];
                        if (twinkle.containsKey("brightness")) config.port_b.twinkle_cfg.brightness = twinkle["brightness"];
                        if (twinkle.containsKey("density")) config.port_b.twinkle_cfg.density = twinkle["density"];
                        if (twinkle.containsKey("color_r")) config.port_b.twinkle_cfg.color_r = twinkle["color_r"];
                        if (twinkle.containsKey("color_g")) config.port_b.twinkle_cfg.color_g = twinkle["color_g"];
                        if (twinkle.containsKey("color_b")) config.port_b.twinkle_cfg.color_b = twinkle["color_b"];
                    }
                    if (portB.containsKey("chase"))
                    {
                        JsonObject chase = portB["chase"];
                        if (chase.containsKey("speed")) config.port_b.chase_cfg.speed = chase["speed"];
                        if (chase.containsKey("brightness")) config.port_b.chase_cfg.brightness = chase["brightness"];
                        if (chase.containsKey("size")) config.port_b.chase_cfg.size = chase["size"];
                        if (chase.containsKey("color_r")) config.port_b.chase_cfg.color_r = chase["color_r"];
                        if (chase.containsKey("color_g")) config.port_b.chase_cfg.color_g = chase["color_g"];
                        if (chase.containsKey("color_b")) config.port_b.chase_cfg.color_b = chase["color_b"];
                    }
                }

                config_save();
                
                // Reinitialize effects if mode changed
                effects_cleanup();
                effects_init();

                request->send(HTTPSTATUS_OK, CONTENTTYPE_TEXT, PSTR("Effects saved"));
            }
        }
    );
    
    webServer.on(PSTR("/restart"), HTTP_GET, [](AsyncWebServerRequest *request) {
        request->send(HTTPSTATUS_OK);
        restart();
    });
    webServer.on(PSTR("/update"), HTTP_POST, [](AsyncWebServerRequest *request) {
            if (!web_check_ota_auth(request))
            {
                request->send(401, CONTENTTYPE_TEXT, PSTR("Access Denied"));
                return;
            }
            if (Update.hasError())
            {
                char buf[128];
                snprintf_P(buf, sizeof(buf), PSTR("Update failed: %s"), Update.getError());
                request->send(HTTPSTATUS_ERROR, CONTENTTYPE_TEXT, buf);
            }
            else
                request->send(HTTPSTATUS_OK, CONTENTTYPE_TEXT, PSTR("Update successful! Restarting ..."));
        }, [](AsyncWebServerRequest *request, String filename, size_t index, uint8_t *data, size_t len, bool final) {
            if (!web_check_ota_auth(request))
                return;

            if (!index)
            {
                watchdog_disable();
                Update.runAsync(true);

                logf_P(LOG_INFO, PSTR("Starting update from file \"%s\" ..."), filename.c_str());
                
                if (!Update.begin((ESP.getFreeSketchSpace() - 0x1000) & 0xFFFFF000))
                    log(LOG_INFO, (char *)Update.getError());
            }
            if (!Update.hasError())
            {
                if (Update.write(data, len) != len)
                    log(LOG_INFO, (char *)Update.getError());
            }
            if (final)
            {
                if (Update.end(true))
                    logf_P(LOG_INFO, PSTR("Successfully written %u bytes"), index + len);
                else
                {
                    log(LOG_INFO, (char *)Update.getError());
                    watchdog_enable();
                }
            }
    });
#pragma endregion

    #pragma region HTTP API ENDPOINTS
    //////////////////////////////
    // /state
    //////////////////////////////
    webServer.on(API_PATH_STATE, HTTP_GET, [](AsyncWebServerRequest *request) {
        if (out_curDimmerScale > 0)
            request->send(HTTPSTATUS_OK, CONTENTTYPE_TEXT, PSTR("ON"));
        else
            request->send(HTTPSTATUS_OK, CONTENTTYPE_TEXT, PSTR("OFF"));
    });
    webServer.on(API_PATH_STATE, HTTP_POST | HTTP_PUT, [](AsyncWebServerRequest *request) { }, NULL, [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) {
        if (api_set_state((char *)data, total))
            request->send(HTTPSTATUS_OK);
        else
            request->send(HTTPSTATUS_ERROR);
    });

    //////////////////////////////
    // /dimmer
    //////////////////////////////
    webServer.on(API_PATH_DIMMER, HTTP_GET, [](AsyncWebServerRequest *request) {
        char buf[4];
        snprintf(buf, sizeof(buf), "%u", (uint8_t)(out_curDimmerScale * UINT8_MAX));
        request->send(HTTPSTATUS_OK, CONTENTTYPE_TEXT, buf);
    });
    webServer.on(API_PATH_DIMMER, HTTP_POST | HTTP_PUT, [](AsyncWebServerRequest *request) { }, NULL, [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) {
        if (api_set_dimmer((char *)data, total))
            request->send(HTTPSTATUS_OK);
        else
            request->send(HTTPSTATUS_ERROR);
    });
    
    //////////////////////////////
    // /scene
    //////////////////////////////
    webServer.on(API_PATH_SCENE, HTTP_GET, [](AsyncWebServerRequest *request) {
        char buf[2];
        snprintf(buf, sizeof(buf), "%u", out_curSceneIdx);
        request->send(HTTPSTATUS_OK, CONTENTTYPE_TEXT, buf);
    });
    webServer.on(API_PATH_SCENE, HTTP_POST | HTTP_PUT, [](AsyncWebServerRequest *request) { }, NULL, [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) {
        if (api_set_scene((char *)data, total))
            request->send(HTTPSTATUS_OK);
        else
            request->send(HTTPSTATUS_ERROR);
    });

    //////////////////////////////
    // /dmx
    //////////////////////////////
    webServer.addRewrite(new OneParamRewrite("/dmx/{ch}", "/dmx?ch={ch}"));
    webServer.on(API_PATH_DMX, HTTP_GET, [](AsyncWebServerRequest *request) {
        if (!isOutputEnabled())
        {
            request->send(HTTPSTATUS_ERROR);
            return;
        }
        // print out individual channel value
        if (request->hasParam("ch"))
        {
            AsyncWebParameter *chParam = request->getParam("ch");
            int channel = str2int(chParam->value().c_str(), chParam->value().length()) - 1;
            if (channel < 0 || channel > out_poolSize - 1)
                request->send(HTTPSTATUS_NOTFOUND);
            else
                request->send(HTTPSTATUS_OK, CONTENTTYPE_TEXT, out_print_channel(channel));
        }
        // print out all channel values (as raw bytes)
        else
            request->send_P(HTTPSTATUS_OK, CONTENTTYPE_TEXT, out_poolMerged, out_poolSize);
    });
    webServer.on(API_PATH_DMX, HTTP_POST | HTTP_PUT, [](AsyncWebServerRequest *request) { }, NULL, [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) {
        if (!isOutputEnabled())
        {
            request->send(HTTPSTATUS_ERROR);
            return;
        }
        // set individual channel value
        if (request->hasParam("ch") && total <= 3)
        {
            AsyncWebParameter *chParam = request->getParam("ch");
            int channel = str2int(chParam->value().c_str(), chParam->value().length()) - 1;
            if (channel < 0 || channel > out_poolSize - 1)
                request->send(HTTPSTATUS_NOTFOUND);
            else
            {
                int value = str2int((char *)data, total);
                if (value < 0 || value > UINT8_MAX)
                {
                    request->send(HTTPSTATUS_ERROR);
                    return;
                }
                out_set_channel(channel, value);
                request->send(HTTPSTATUS_OK);
            }
        }
        else
            request->send(HTTPSTATUS_ERROR);
    });
    #pragma endregion

    webServer.onNotFound(wifi_ap_started ? indexHandler : [](AsyncWebServerRequest *request) { request->send(HTTPSTATUS_NOTFOUND); });

    // Allow CORS
    DefaultHeaders::Instance().addHeader("Access-Control-Allow-Origin", "*");

    webServer.begin();

    logf_P(LOG_INFO, PSTR("Started async webserver on TCP %u"), HTTP_PORT);
}

#endif

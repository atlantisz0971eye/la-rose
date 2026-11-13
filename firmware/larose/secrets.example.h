// Copy this file to secrets.h and fill in real values.
// secrets.h is git-ignored; never commit real credentials.
#pragma once

// 2.4 GHz network the board joins on boot (can be changed later in the admin page)
#define WIFI_SSID "your-hotspot-name"
#define WIFI_PASS "your-hotspot-password"

// MQTT broker (EMQX Serverless), MQTT over TLS
#define MQTT_HOST "p022afa2.ala.eu-central-1.emqxsl.com"
#define MQTT_PORT 8883
#define MQTT_USER "larose-device"
#define MQTT_PASS "paste-device-password-here"

// Password for the local admin page (user name is "admin") and for the
// setup hotspot. Must be at least 8 characters.
#define ADMIN_PASS "change-me-please"

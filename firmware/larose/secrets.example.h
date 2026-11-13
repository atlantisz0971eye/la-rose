// Copy this file to secrets.h and fill in real values.
// secrets.h is git-ignored; never commit real credentials.
#pragma once

// Optional default 2.4 GHz network. Leave both empty to configure WiFi from
// the admin page instead: the board opens its "LaRose-xxxxxx" setup hotspot
// on first boot, and whatever is saved there takes priority over these.
#define WIFI_SSID ""
#define WIFI_PASS ""

// MQTT broker (EMQX Serverless), MQTT over TLS
#define MQTT_HOST "p022afa2.ala.eu-central-1.emqxsl.com"
#define MQTT_PORT 8883
#define MQTT_USER "larose-device"
#define MQTT_PASS "paste-device-password-here"

// Password for the local admin page (user name is "admin") and for the
// setup hotspot. Must be at least 8 characters.
#define ADMIN_PASS "change-me-please"

// Device gateway that receives photos (optional; without it the "snapshot"
// command reports an error). Use the deployed https:// address, or
// http://<computer LAN address>:3210 for a dev gateway on your own network.
// The token must match GATEWAY_DEVICE_TOKEN on the gateway.
#define GATEWAY_URL ""
#define GATEWAY_DEVICE_TOKEN ""

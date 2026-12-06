// Copy this file to "secrets.h" (same folder) and fill in your own values.
// secrets.h is listed in .gitignore and must never be pushed to GitHub.
#pragma once

#define WIFI_SSID      "your-wifi-name"
#define WIFI_PASSWORD  "your-wifi-password"

// The computer that runs the backend (its IP address on the same Wi-Fi).
// Find it on Windows with the command:  ipconfig   (look for "IPv4 Address")
#define SERVER_IP      "192.168.1.100"
#define SERVER_PORT    8000

// Must be the same text as API_KEY in the backend's .env file.
#define API_KEY        "your-api-key"

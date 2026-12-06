// Wi-Fi connection and sending temperature readings to the backend.
#pragma once

// Connect to the Wi-Fi network named in secrets.h. Returns true on success.
bool backend_connect_wifi();

// Send one reading to the backend as:  POST /readings  {"temperature": N}
// Returns false if Wi-Fi is not connected or the request could not be started.
// The result of the request is printed on the serial monitor.
bool backend_send_temperature(int temperature);

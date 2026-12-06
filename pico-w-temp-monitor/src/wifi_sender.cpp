// Wi-Fi connection and HTTP POST to the backend, using the Pico SDK's
// network stack (lwIP).
#include "backend.hpp"

#include <stdio.h>
#include <stdint.h>
#include <string.h>

#include "lwip/ip_addr.h"
#include "lwip/pbuf.h"
#include "lwip/tcp.h"
#include "pico/cyw43_arch.h"

#include "secrets.h"   // WIFI_SSID, WIFI_PASSWORD, SERVER_IP, SERVER_PORT, API_KEY

static bool chip_ready = false;      // wireless chip started?
static bool wifi_connected = false;  // joined the Wi-Fi network?

bool backend_connect_wifi()
{
    if (!chip_ready) {
        if (cyw43_arch_init() != 0) {
            printf("Wi-Fi: could not start the wireless chip\n");
            return false;
        }
        cyw43_arch_enable_sta_mode();   // "station" mode = join an existing network
        chip_ready = true;
    }

    printf("Wi-Fi: connecting to \"%s\"...\n", WIFI_SSID);
    int err = cyw43_arch_wifi_connect_timeout_ms(WIFI_SSID, WIFI_PASSWORD,
                                                 CYW43_AUTH_WPA2_AES_PSK, 15000);
    if (err != 0) {
        printf("Wi-Fi: connection failed (error %d). Readings will not be sent.\n", err);
        return false;
    }
    printf("Wi-Fi: connected\n");
    wifi_connected = true;
    return true;
}

// Close a connection and remove its callbacks.
static void close_connection(struct tcp_pcb *pcb)
{
    tcp_arg(pcb, NULL);
    tcp_recv(pcb, NULL);
    tcp_err(pcb, NULL);
    tcp_close(pcb);
}

// Called when the backend answers (or closes the connection).
static err_t on_response(void *arg, struct tcp_pcb *pcb, struct pbuf *p, err_t err)
{
    (void)arg; (void)err;
    if (p != NULL) {
        // The answer starts with e.g. "HTTP/1.1 201 Created": print the status code.
        char status[13] = {0};
        pbuf_copy_partial(p, status, 12, 0);
        printf("Backend: answered with status %s\n", status + 9);
        tcp_recved(pcb, p->tot_len);
        pbuf_free(p);
    }
    close_connection(pcb);
    return ERR_OK;
}

// Called when the connection could not be made or was lost.
static void on_error(void *arg, err_t err)
{
    (void)arg;
    printf("Backend: could not reach %s:%d (error %d)\n", SERVER_IP, SERVER_PORT, (int)err);
}

// Called when the connection to the backend is open: send the POST request.
static err_t on_connected(void *arg, struct tcp_pcb *pcb, err_t err)
{
    if (err != ERR_OK) {
        close_connection(pcb);
        return err;
    }
    int temperature = (int)(intptr_t)arg;

    char body[40];
    int body_len = snprintf(body, sizeof body, "{\"temperature\": %d}", temperature);

    char request[400];
    int request_len = snprintf(request, sizeof request,
        "POST /readings HTTP/1.1\r\n"
        "Host: %s:%d\r\n"
        "Content-Type: application/json\r\n"
        "X-API-Key: %s\r\n"
        "Content-Length: %d\r\n"
        "Connection: close\r\n"
        "\r\n"
        "%s",
        SERVER_IP, SERVER_PORT, API_KEY, body_len, body);
    if (request_len >= (int)sizeof request) {
        printf("Backend: request too long (API key too long?)\n");
        close_connection(pcb);
        return ERR_OK;
    }

    tcp_write(pcb, request, (u16_t)request_len, TCP_WRITE_FLAG_COPY);
    tcp_output(pcb);
    return ERR_OK;
}

bool backend_send_temperature(int temperature)
{
    // Not connected yet (or the first try failed): try again now, so the
    // result is visible in the Serial Monitor.
    if (!wifi_connected) {
        printf("Backend: Wi-Fi is not connected, trying again...\n");
        if (!backend_connect_wifi()) {
            printf("Backend: reading %d C was NOT sent\n", temperature);
            return false;
        }
    }

    ip_addr_t server;
    if (!ipaddr_aton(SERVER_IP, &server)) {
        printf("Backend: SERVER_IP in secrets.h is not a valid IP address\n");
        return false;
    }

    cyw43_arch_lwip_begin();   // lock the network stack while we use it
    struct tcp_pcb *pcb = tcp_new_ip_type(IPADDR_TYPE_V4);
    err_t err = ERR_MEM;
    if (pcb != NULL) {
        tcp_arg(pcb, (void *)(intptr_t)temperature);   // remember the value to send
        tcp_recv(pcb, on_response);
        tcp_err(pcb, on_error);
        err = tcp_connect(pcb, &server, SERVER_PORT, on_connected);
        if (err != ERR_OK) close_connection(pcb);
    }
    cyw43_arch_lwip_end();

    if (err != ERR_OK) {
        printf("Backend: could not start the request (error %d)\n", (int)err);
        return false;
    }
    printf("Backend: sending %d C...\n", temperature);
    return true;
}

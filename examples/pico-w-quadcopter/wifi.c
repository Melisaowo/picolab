#include <strings.h>

#include "pico/cyw43_arch.h"
#include "pico/stdlib.h"
#include "lwip/apps/httpd.h"

#include "ap_config.h"
#include "dhcpserver/dhcpserver.h"
#include "web_controls.h"

static dhcp_server_t dhcp;
static WebControls state;
static bool updated;
static struct {
    void *connection;
    uint8_t bytes[COMMAND_BYTES];
    size_t used;
} upload;

bool controls_init(void) {
    size_t password_length = strlen(QUAD_AP_PASSWORD);
    if (password_length < 8 || password_length > 63 || cyw43_arch_init()) {
        return false;
    }
    cyw43_arch_enable_ap_mode(QUAD_AP_NAME, QUAD_AP_PASSWORD, CYW43_AUTH_WPA2_AES_PSK);
    ip_addr_t address, mask;
    IP_ADDR4(&address, 192, 168, 4, 1);
    IP_ADDR4(&mask, 255, 255, 255, 0);
    dhcp_server_init(&dhcp, &cyw43_state.netif[CYW43_ITF_AP], &address, &mask);
    httpd_init();
    return true;
}

bool controls_poll(uint16_t channels[CONTROL_COUNT]) {
    static uint32_t last_poll;
    uint32_t now = time_us_32();
    if (now - last_poll < 1000) {
        return false;
    }
    last_poll = now;
    cyw43_arch_poll();
    if (!updated) {
        return false;
    }
    updated = false;
    memcpy(channels, state.channels, sizeof state.channels);
    return true;
}

static bool has_local_origin(const char *headers, u16_t length) {
    // POSTs from the control page include Origin. Bound the search to HTTP headers.
    const char field[] = "\r\nOrigin: ";
    const char origin[] = "http://192.168.4.1";
    for (size_t i = 0; i + sizeof field + sizeof origin - 1 <= length; ++i) {
        if (headers[i] == '\0') {
            break;
        }
        const char *value = headers + i + sizeof field - 1;
        if (strncasecmp(headers + i, field, sizeof field - 1) == 0 &&
            memcmp(value, origin, sizeof origin - 1) == 0 &&
            (value[sizeof origin - 1] == '\r' || value[sizeof origin - 1] == '\0')) {
            return true;
        }
    }
    return false;
}

err_t httpd_post_begin(void *connection, const char *uri, const char *headers,
                       u16_t header_length, int content_length, char *response,
                       u16_t response_length, u8_t *auto_window) {
    (void)response;
    (void)response_length;
    (void)auto_window;
    if (upload.connection || strcmp(uri, "/control") != 0 ||
        content_length != COMMAND_BYTES || !has_local_origin(headers, header_length)) {
        return ERR_VAL;
    }
    upload.connection = connection;
    upload.used = 0;
    return ERR_OK;
}

err_t httpd_post_receive_data(void *connection, struct pbuf *p) {
    bool fits = upload.connection == connection &&
                p->tot_len <= sizeof upload.bytes - upload.used;
    if (fits) {
        upload.used += pbuf_copy_partial(p, upload.bytes + upload.used, p->tot_len, 0);
    }
    pbuf_free(p);
    return fits ? ERR_OK : ERR_VAL;
}

void httpd_post_finished(void *connection, char *response, u16_t response_length) {
    if (upload.connection != connection) {
        return;
    }
    upload.connection = NULL;
    if (upload.used == sizeof upload.bytes &&
        accept_command(&state, upload.bytes, time_us_64())) {
        updated = true;
        if (response_length >= sizeof "/ack") {
            memcpy(response, "/ack", sizeof "/ack");
        }
    }
}

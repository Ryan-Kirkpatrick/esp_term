#include "web.h"
#include <esp_http_server.h>
#include "esp_log_level.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/projdefs.h"
#include "freertos/semphr.h"
#include "web_resources/web_console.h"

// Server handling web requests
static httpd_handle_t web_server = NULL;

// =============================================================================
// Logging
// =============================================================================

// Logging tag
static const char* TAG = "WEB";

static web_log_callback log_callback = NULL;

#define WEB_LOGV(tag, fmt, ...) log_callback(ESP_LOG_VERBOSE, tag, fmt, ##__VA_ARGS__)
#define WEB_LOGD(tag, fmt, ...) log_callback(ESP_LOG_DEBUG, tag, fmt, ##__VA_ARGS__)
#define WEB_LOGI(tag, fmt, ...) log_callback(ESP_LOG_INFO, tag, fmt, ##__VA_ARGS__)
#define WEB_LOGW(tag, fmt, ...) log_callback(ESP_LOG_WARN, tag, fmt, ##__VA_ARGS__)
#define WEB_LOGE(tag, fmt, ...) log_callback(ESP_LOG_ERROR, tag, fmt, ##__VA_ARGS__)

// =============================================================================
// Websocket
// =============================================================================
static web_ws_callback ws_rx_callback = NULL;  // Callback to send incoming websocket data to

typedef struct ws_client_info {
    httpd_handle_t handle;  // Handle for the HTTP server, used to queue work.
    int socket_fd;          // File descriptor for the socket the websocket is using.
    uint32_t id;            // ID is incremented on each new connection.
    bool connected;         // If a client is currently considered connected.
} ws_client_info_t;
static ws_client_info_t ws_client_info = {.handle = NULL, .socket_fd = 0, .id = 0, .connected = false};
static StaticSemaphore_t ws_client_info_mutex_block = {0};
static SemaphoreHandle_t ws_client_info_mutex = NULL;  // Held while the client info is in use

#define WEB_WS_RX_BUFFER_SIZE 1024
static uint8_t ws_rx_buffer[WEB_WS_RX_BUFFER_SIZE] = {0};  // Buffer holds incoming websocket data
static StaticSemaphore_t ws_rx_buffer_mutex_block = {0};
static SemaphoreHandle_t ws_rx_buffer_mutex = NULL;  // Held while the RX buffer is in use;

#define WEB_WS_TX_BUFFER_SIZE (1024 * 4)
static uint8_t ws_tx_buffer[WEB_WS_TX_BUFFER_SIZE] = {0};  // Buffer holds incoming websocket data
static size_t ws_tx_buffer_length = 0;                     // Holds the strlen of ws_tx_buffer;
static StaticSemaphore_t ws_tx_buffer_mutex_block = {0};
static SemaphoreHandle_t ws_tx_buffer_mutex = NULL;  // Held while the RX buffer is in use;

// Handle incoming websocket data
static esp_err_t ws_handler_rx(httpd_req_t* request) {
    // Handle incoming websocket data
    httpd_ws_frame_t ws_packet = {0};

    // Determine message length
    const size_t max_len = WEB_WS_RX_BUFFER_SIZE - 1;
    esp_err_t ret = httpd_ws_recv_frame(request, &ws_packet, 0);
    if (ret != ESP_OK) {
        WEB_LOGE(TAG, "Error getting websocket frame length: %s", esp_err_to_name(ret));
        return ret;
    }
    if (ws_packet.len > WEB_WS_RX_BUFFER_SIZE) {
        WEB_LOGE(TAG, "Websocket frame length is too large. Maximum length is %d. Actual length is %d", max_len,
                 ws_packet.len);
        return ESP_ERR_NO_MEM;
    }

    // Receive the message
    const TickType_t timeout = pdMS_TO_TICKS(500);
    if (pdPASS != xSemaphoreTake(ws_rx_buffer_mutex, timeout)) {
        WEB_LOGE(TAG, "Websocket failed to receive message because the RX buffer lock timed out.");
        return ESP_ERR_TIMEOUT;
    }

    ws_packet.payload = ws_rx_buffer;
    ret = httpd_ws_recv_frame(request, &ws_packet, max_len);
    ws_packet.payload[ws_packet.len] = '\0';
    if (ESP_OK != ret) {
        WEB_LOGE(TAG, "Websocket failed to receive frame: %s", esp_err_to_name(ret));
        goto unlock;
    }
    if (HTTPD_WS_TYPE_CLOSE == ws_packet.type) {
        WEB_LOGI(TAG, "Websocket client disconnected.");
        ret = ESP_OK;
        goto unlock;
    }
    ws_rx_callback((char*)ws_packet.payload);
    ret = ESP_OK;

unlock:
    xSemaphoreGive(ws_rx_buffer_mutex);
    return ret;
};

// Handle outgoing websocket data
static void ws_handler_tx(void* unused) {
    // Get client data
    const TickType_t client_info_timeout = pdMS_TO_TICKS(100);
    if (pdPASS != xSemaphoreTake(ws_client_info_mutex, client_info_timeout)) {
        WEB_LOGE(TAG, "Websocket TX timed out getting client info.");
        return;
    }
    ws_client_info_t client = ws_client_info;
    xSemaphoreGive(ws_client_info_mutex);

    // Do nothing if no client is connected
    if (!client.connected) {
        return;
    }

    // Get TX mutex
    const TickType_t tx_buffer_timeout = pdMS_TO_TICKS(500);
    if (pdPASS != xSemaphoreTake(ws_tx_buffer_mutex, tx_buffer_timeout)) {
        WEB_LOGE(TAG, "Websocket failed to send message because the TX buffer lock timed out.");
        return;
    }

    // Do nothing if the buffer is empty
    if (0 == ws_tx_buffer_length) {
        xSemaphoreGive(ws_tx_buffer_mutex);
        return;
    }

    // Send TX payload
    httpd_ws_frame_t frame = {0};
    frame.type = HTTPD_WS_TYPE_TEXT;
    frame.payload = (uint8_t*)ws_tx_buffer;
    frame.len = ws_tx_buffer_length;

    esp_err_t ret = httpd_ws_send_frame_async(client.handle, client.socket_fd, &frame);
    if (ESP_OK != ret) {
        WEB_LOGE(TAG, "Failed to send broadcast to websocket client: %s", esp_err_to_name(ret));

        WEB_LOGI(TAG, "Disconnecting websocket client.");
        if (pdPASS != xSemaphoreTake(ws_client_info_mutex, client_info_timeout)) {
            WEB_LOGE(TAG, "Websocket TX timed out getting client info.");
            return;
        }
        if (ws_client_info.id == client.id) {
            // Only disconnect the client if it is the same one we just tried to to send to
            ws_client_info.connected = false;
            httpd_sess_trigger_close(client.handle, client.socket_fd);
        }
        xSemaphoreGive(ws_client_info_mutex);

        // Exit, we don't want to clear the buffer because we didn't send anything.
        xSemaphoreGive(ws_tx_buffer_mutex);
        return;
    }

    // Zero out TX buffer
    ws_tx_buffer[0] = '\0';
    ws_tx_buffer_length = 0;

    // Cleanup
    xSemaphoreGive(ws_tx_buffer_mutex);
}

// Handle websocket
static esp_err_t ws_handler(httpd_req_t* request) {
    // Handle new clients
    if (HTTP_GET == request->method) {

        uint32_t id = 0;
        const TickType_t timeout = pdMS_TO_TICKS(100);
        if (pdPASS == xSemaphoreTake(ws_client_info_mutex, timeout)) {
            // Close the connection with the existing client, if one exists
            httpd_sess_trigger_close(ws_client_info.handle, ws_client_info.socket_fd);

            // Set up the new client
            ws_client_info.handle = request->handle;
            ws_client_info.socket_fd = httpd_req_to_sockfd(request);
            ws_client_info.connected = true;
            ws_client_info.id++;
            id = ws_client_info.id;

            // Try to clear the TX buffer.
            // It's cosmetic, so we won't try too hard or care if it fails
            if (pdPASS == xSemaphoreTake(ws_tx_buffer_mutex, timeout)) {
                ws_tx_buffer_length = 0;
                ws_tx_buffer[0] = '\0';
                xSemaphoreGive(ws_tx_buffer_mutex);
            }

            // Release the client info mutex
            xSemaphoreGive(ws_client_info_mutex);

            WEB_LOGI(TAG, "New websocket client connected with ID %u", id);
        } else {
            WEB_LOGI(TAG, "A new websocket client tried to connect but failed because the client info lock timed out.");
            return ESP_ERR_TIMEOUT;
        }
        return ESP_OK;
    }

    // Handle incoming data
    esp_err_t ret = ws_handler_rx(request);
    if (ESP_OK != ret) {
        WEB_LOGE(TAG, "Websocket RX failed: %s", esp_err_to_name(ret));
    }
    return ret;
}

static esp_err_t ws_trigger_send() {
    const TickType_t timeout = pdMS_TO_TICKS(100);
    if (pdPASS == xSemaphoreTake(ws_client_info_mutex, timeout)) {
        httpd_queue_work(ws_client_info.handle, ws_handler_tx, NULL);
        xSemaphoreGive(ws_client_info_mutex);
    } else {
        WEB_LOGE(TAG, "Could not trigger websocket TX. Timed out.");
        return ESP_ERR_TIMEOUT;
    }

    return ESP_OK;
}

static esp_err_t ws_broadcast(const char* msg) {
    if (NULL == msg || *msg == '\0') {
        return ESP_OK;
    }

    // Get mutex
    const TickType_t timeout = pdMS_TO_TICKS(500);
    if (pdPASS != xSemaphoreTake(ws_tx_buffer_mutex, timeout)) {
        WEB_LOGE(TAG, "Failed to add message to websocket TX buffer. Timed out getting lock.");
        return ESP_ERR_TIMEOUT;
    }

    // Append msg to the TX buffer
    size_t msg_length = strlen(msg);
    if ((ws_tx_buffer_length + msg_length + 1) > WEB_WS_TX_BUFFER_SIZE) {
        // Not enough space
        xSemaphoreGive(ws_tx_buffer_mutex);
        return ESP_ERR_NO_MEM;
    }

    // Copy message, overwriting existing null terminator.
    memcpy(ws_tx_buffer + ws_tx_buffer_length, msg, msg_length);
    ws_tx_buffer_length += msg_length;
    ws_tx_buffer[ws_tx_buffer_length] = '\0';

    // Clean up
    xSemaphoreGive(ws_tx_buffer_mutex);
    ws_trigger_send();  // todo REMOVE;
    return ESP_OK;
}

static int ws_broadcastf(const char* fmt, va_list args) {
    if (NULL == fmt) {
        return -1;
    }

    const TickType_t timeout = pdMS_TO_TICKS(500);
    if (pdPASS != xSemaphoreTake(ws_tx_buffer_mutex, timeout)) {
        WEB_LOGE(TAG, "Failed to add message to websocket TX buffer. Timed out getting lock.");
        return -1;
    }

    // Append msg to TX buffer
    size_t max_len = WEB_WS_TX_BUFFER_SIZE - ws_tx_buffer_length - 1;
    const int length = vsnprintf((char*)(ws_tx_buffer + ws_tx_buffer_length), max_len, fmt, args);
    if (length > 0) {
        ws_tx_buffer_length += length;
        if (ws_tx_buffer_length >= WEB_WS_TX_BUFFER_SIZE) {
            ws_tx_buffer_length = WEB_WS_TX_BUFFER_SIZE;
        }
    }

    xSemaphoreGive(ws_tx_buffer_mutex);
    ws_trigger_send();  // todo REMOVE;
    return length;
}

// =============================================================================
// Web Server
// =============================================================================

static esp_err_t web_console_html_handler(httpd_req_t* request) {
    httpd_resp_set_type(request, "text/html");
    return httpd_resp_send(request, WEB_CONSOLE_HTML, strlen(WEB_CONSOLE_HTML));
}

// Start the web server
static httpd_handle_t start_webserver(void) {
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();

    httpd_handle_t server = NULL;
    if (httpd_start(&server, &config) == ESP_OK) {
        httpd_uri_t ws = {.uri = "/ws", .method = HTTP_GET, .handler = ws_handler, .is_websocket = true};
        httpd_uri_t xterm_css = {
            .uri = "/console", .method = HTTP_GET, .handler = web_console_html_handler, .is_websocket = false};
        ESP_ERROR_CHECK(httpd_register_uri_handler(server, &ws));
        ESP_ERROR_CHECK(httpd_register_uri_handler(server, &xterm_css));
    }
    return server;
}

// =============================================================================
// Public Interface
// =============================================================================

void web_start(web_ws_callback rx_cb, web_log_callback log_cb) {
    // Check args
    assert(NULL != rx_cb);
    assert(NULL != log_cb);

    // Set up callbacks
    ws_rx_callback = rx_cb;
    log_callback = log_cb;

    if (web_server == NULL) {
        // Semaphores
        ws_rx_buffer_mutex = xSemaphoreCreateMutexStatic(&ws_rx_buffer_mutex_block);
        ws_tx_buffer_mutex = xSemaphoreCreateMutexStatic(&ws_tx_buffer_mutex_block);
        ws_client_info_mutex = xSemaphoreCreateMutexStatic(&ws_client_info_mutex_block);

        // Web server
        web_server = start_webserver();
    }
}

void web_broadcast(const char* msg) {
    ws_broadcast(msg);
}

int web_broadcastf(const char* fmt, va_list args) {
    vprintf(fmt, args);
    return ws_broadcastf(fmt, args);
}

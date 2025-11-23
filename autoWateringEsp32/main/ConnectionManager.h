#pragma once

#include <string>
#include <functional>
#include <map>
#include <vector>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_http_client.h"
#include "esp_websocket_client.h"
#include "cJSON.h"

/**
 * @brief Менеджер соединений, нужен для создания и поддержания websocket
 * TODO: Перевести на secured websocket
 * 
 */
class ConnectionManager {
public:
    /**
     * @brief Callback для запроса
     * 
     */
    using HttpResponseCallback = std::function<void(int status_code, const std::string& response)>;
    /**
     * @brief Обработчик комманд
     * 
     */
    using CommandHandler = std::function<void(const std::string& command, const std::string& data)>;
    /**
     * @brief CallBack для статуса соединений
     * 
     */
    using ConnectionCallback = std::function<void(bool connected)>;

    ConnectionManager();
    ~ConnectionManager();

    void initialize(const std::string& device_id);
    
    // WebSocket
    void start_websocket(const std::string& uri);
    void stop_websocket();
    void send_websocket_message(const std::string& message);
    bool is_websocket_connected() const { return websocket_connected; }
    
    // HTTP
    void send_http_get(const std::string& url, HttpResponseCallback callback = nullptr);
    void send_http_post(const std::string& url, const std::string& data, 
                       const std::string& content_type = "application/json", 
                       HttpResponseCallback callback = nullptr);

    // КОМАНДЫ
    void register_command_handler(const std::string& command, CommandHandler handler);
    void set_connection_callback(ConnectionCallback callback) { connection_callback = callback; }

    // JSON
    std::string create_command_json(const std::string& command, const std::string& data = "");

private:
    static constexpr const char* TAG = "ConnectionManager";
    static constexpr int MAX_RECONNECT_ATTEMPTS = -1;

    struct HttpRequest {
        std::string url;
        std::string method;
        std::string data;
        std::string content_type;
        HttpResponseCallback callback;
    };

    esp_websocket_client_handle_t websocket_client = nullptr;
    QueueHandle_t http_queue;
    TaskHandle_t http_task_handle = nullptr;
    
    bool websocket_connected = false;
    int reconnect_attempts = 0;
    bool first_message_received = false;
    std::string device_id;
    std::string websocket_uri;
    
    std::map<std::string, CommandHandler> command_handlers;
    ConnectionCallback connection_callback;

    // WebSocket
    void websocket_event_handler(esp_websocket_event_data_t* event);
    static void static_websocket_event_handler(void* handler_args, esp_event_base_t base, 
                                             int32_t event_id, void* event_data);
    void reconnect_websocket();
    
    // HTTP
    void http_client_task();
    static void static_http_client_task(void* param);
    static esp_err_t http_event_handler(esp_http_client_event_t* evt);
    
    // JSON
    bool parse_json(const std::string& json_str, 
                   std::vector<std::pair<std::string, std::string>>& result);
};
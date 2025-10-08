#include "ConnectionManager.h"
#include "esp_log.h"
#include <cstring>
#include <algorithm>

// Global variables for HTTP client
static std::string current_response;
static ConnectionManager::HttpResponseCallback current_callback;

ConnectionManager::ConnectionManager() {
    http_queue = xQueueCreate(10, sizeof(HttpRequest));
}

ConnectionManager::~ConnectionManager() {
    if (http_queue) {
        vQueueDelete(http_queue);
    }
    stop_websocket();
    
    if (http_task_handle) {
        vTaskDelete(http_task_handle);
    }
}

void ConnectionManager::initialize(const std::string& device_id) {
    this->device_id = device_id;
    
    // обработчик http - соединений в отдельном потоке
    xTaskCreate(static_http_client_task, "http_client", 8192, this, 5, &http_task_handle);
    ESP_LOGI(TAG, "ConnectionManager инициализирован с id: %s", device_id.c_str());
}

void ConnectionManager::start_websocket(const std::string& uri) {
    websocket_uri = uri;
    
    if (websocket_client) {
        stop_websocket();
        vTaskDelay(1000 / portTICK_PERIOD_MS);
    }

    ESP_LOGI(TAG, "Запускаем веб-сокет: %s", uri.c_str());
    
    esp_websocket_client_config_t websocket_cfg = {};
    websocket_cfg.uri = uri.c_str();
    websocket_cfg.user_context = this;
    websocket_cfg.buffer_size = 1024;
    websocket_cfg.disable_auto_reconnect = false;
    websocket_cfg.reconnect_timeout_ms = 10000;
    
    websocket_client = esp_websocket_client_init(&websocket_cfg);
    
    if (websocket_client == nullptr) {
        ESP_LOGE(TAG, "Ошибка при создании веб-сокета");
        reconnect_websocket();
        return;
    }
    
    // Регистрируем event handler
    esp_websocket_register_events(websocket_client, WEBSOCKET_EVENT_ANY, 
                                 static_websocket_event_handler, this);
    
    ESP_LOGI(TAG, "Конфигурация веб-сокета закончена, запуск...");
    
    esp_err_t result = esp_websocket_client_start(websocket_client);
    if (result != ESP_OK) {
        ESP_LOGE(TAG, "Ошибка запуска веб-сокета: %s", esp_err_to_name(result));
        reconnect_websocket();
    } else {
        ESP_LOGI(TAG, "Веб-сокет успешно стартовал");
    }
}

void ConnectionManager::stop_websocket() {
    if (websocket_client) {
        esp_websocket_client_stop(websocket_client);
        esp_websocket_client_destroy(websocket_client);
        websocket_client = nullptr;
    }
    websocket_connected = false;
    ESP_LOGI(TAG, "Веб-сокет остановлен");
}

void ConnectionManager::static_websocket_event_handler(void* handler_args, esp_event_base_t base, 
                                               int32_t event_id, void* event_data) {
    ConnectionManager* instance = static_cast<ConnectionManager*>(handler_args);
    esp_websocket_event_data_t* event = static_cast<esp_websocket_event_data_t*>(event_data);
    
    switch (event_id) {
        case WEBSOCKET_EVENT_CONNECTED:
            instance->websocket_connected = true;
            instance->reconnect_attempts = 0;
            ESP_LOGI("WS", "УСПЕХ: соединение с сервером установлено");
            
            if (instance->connection_callback) {
                instance->connection_callback(true);
            }
            
            vTaskDelay(500 / portTICK_PERIOD_MS);
            break;
            
        case WEBSOCKET_EVENT_DISCONNECTED:
            instance->websocket_connected = false;
            ESP_LOGW("WS", "ВЫХОД: соединение с сервером разорвано");
            
            if (instance->connection_callback) {
                instance->connection_callback(false);
            }
            
            vTaskDelay(2000 / portTICK_PERIOD_MS);
            instance->reconnect_websocket();
            break;
            
        case WEBSOCKET_EVENT_DATA:
            if (event->op_code == 1) { 
                ESP_LOGI("WS", "Получено сообщение");
                instance->websocket_event_handler(event);
            }
            break;
            
        case WEBSOCKET_EVENT_ERROR:
            ESP_LOGE("WS", "КРИТ. ОШИБКА: ошибка веб-сокета");
            instance->websocket_connected = false;
            vTaskDelay(3000 / portTICK_PERIOD_MS);
            instance->reconnect_websocket();
            break;
            
        default:
            break;
    }
}

void ConnectionManager::websocket_event_handler(esp_websocket_event_data_t* event) {
    if (event->data_len > 0 && event->data_ptr != nullptr) {
        std::string message((char*)event->data_ptr, event->data_len);
        ESP_LOGI("WS", "Получено: %s", message.c_str());
        
        // проверка на heart bit
        if (message.find("\"command\":\"ping\"") != std::string::npos) {
            ESP_LOGI("WS", "Получен запрос на heart bit, отправляем ответ...");
            send_websocket_message(create_command_json("pong", "Alive!"));
            return;
        }
        
        // Проверяем другие команды
        std::vector<std::pair<std::string, std::string>> parsed;
        if (parse_json(message, parsed)) {
            std::string command;
            std::string data;
            
            for (const auto& item : parsed) {
                if (item.first == "command") {
                    command = item.second;
                } else if (item.first == "data") {
                    data = item.second;
                }
            }
            
            ESP_LOGI("WS", "Команда: %s, Данные: %s", command.c_str(), data.c_str());
            
            if (!command.empty() && command != "ping") {
                auto it = command_handlers.find(command);
                if (it != command_handlers.end()) {
                    it->second(command, data);
                } else {
                    ESP_LOGW("WS", "Неизвестная команда: %s", command.c_str());
                }
            }
        } else {
            ESP_LOGW("WS", "Ошибка при парсинге json");
        }
    }
}

void ConnectionManager::send_websocket_message(const std::string& message) {
    if (!websocket_connected || !websocket_client) {
        ESP_LOGW("WS", "Соединения веб-сокета нет, не могу отправить сообщение");
        return;
    }

    if (!esp_websocket_client_is_connected(websocket_client)) {
        ESP_LOGW("WS", "веб-сокет не подключен");
        websocket_connected = false;
        return;
    }

    ESP_LOGI("WS", "попытка отправить сообщение: %s", message.c_str());
    
    int bytes_sent = esp_websocket_client_send_text(websocket_client, message.c_str(), message.length(), portMAX_DELAY);
    
    if (bytes_sent > 0) {
        ESP_LOGI("WS", "Успешно отправлено сообщение, %d bytes", bytes_sent);
    } else {
        ESP_LOGE("WS", "Ошибка отправки сообщения %d", bytes_sent);
        websocket_connected = false;
    }
}

void ConnectionManager::reconnect_websocket() {
    first_message_received = false;
    
    if (reconnect_attempts >= MAX_RECONNECT_ATTEMPTS) {
        ESP_LOGW(TAG, "Максимальное количество попыток установить соединение прошло, немного подожду...");
        reconnect_attempts = 0;
        vTaskDelay(60000 / portTICK_PERIOD_MS);
        return;
    }
    
    reconnect_attempts++;
    ESP_LOGI(TAG, "Переподключение к веб-сокету... Попытка %d/%d", 
            reconnect_attempts, MAX_RECONNECT_ATTEMPTS);
    
    int backoff_delay = (reconnect_attempts * 3000) + (esp_random() % 2000);
    ESP_LOGI(TAG, "Задержка перед следующей попыткой: %d ms", backoff_delay);
    vTaskDelay(backoff_delay / portTICK_PERIOD_MS);
    
    stop_websocket();
    vTaskDelay(3000 / portTICK_PERIOD_MS);
    start_websocket(websocket_uri);
}

void ConnectionManager::register_command_handler(const std::string& command, CommandHandler handler) {
    command_handlers[command] = handler;
    ESP_LOGI(TAG, "Зарегестрирован обработчик команды: %s", command.c_str());
}

// JSON
std::string ConnectionManager::create_command_json(const std::string& command, const std::string& data) {
    cJSON* root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "command", command.c_str());
    cJSON_AddStringToObject(root, "data", data.c_str());
    cJSON_AddStringToObject(root, "device_id", device_id.c_str());
    
    char* json_str = cJSON_PrintUnformatted(root);
    std::string result(json_str);
    
    cJSON_free(json_str);
    cJSON_Delete(root);
    
    return result;
}

bool ConnectionManager::parse_json(const std::string& json_str, 
                           std::vector<std::pair<std::string, std::string>>& result) {
    result.clear();
    
    size_t pos = 0;
    while (pos < json_str.length()) {
        size_t key_start = json_str.find('"', pos);
        if (key_start == std::string::npos) break;
        
        size_t key_end = json_str.find('"', key_start + 1);
        if (key_end == std::string::npos) break;
        
        std::string key = json_str.substr(key_start + 1, key_end - key_start - 1);
        
        size_t colon_pos = json_str.find(':', key_end);
        if (colon_pos == std::string::npos) break;
        
        size_t value_start = json_str.find('"', colon_pos);
        if (value_start == std::string::npos) break;
        
        size_t value_end = value_start + 1;
        while (value_end < json_str.length()) {
            if (json_str[value_end] == '"') {
                if (value_end > 0 && json_str[value_end - 1] == '\\') {
                    value_end++;
                    continue;
                }
                break;
            }
            value_end++;
        }
        
        if (value_end >= json_str.length()) break;
        
        std::string value = json_str.substr(value_start + 1, value_end - value_start - 1);
        
        size_t escape_pos = 0;
        while ((escape_pos = value.find("\\\"", escape_pos)) != std::string::npos) {
            value.replace(escape_pos, 2, "\"");
        }
        
        result.push_back({key, value});
        pos = value_end + 1;
    }
    
    return !result.empty();
}

// HTTP клиент
esp_err_t ConnectionManager::http_event_handler(esp_http_client_event_t* evt) {
    switch(evt->event_id) {
        case HTTP_EVENT_ON_DATA:
            if (!esp_http_client_is_chunked_response(evt->client)) {
                current_response.append((char*)evt->data, evt->data_len);
            }
            break;
            
        case HTTP_EVENT_ON_FINISH:
            if (current_callback) {
                int status_code = esp_http_client_get_status_code(evt->client);
                current_callback(status_code, current_response);
            }
            current_response.clear();
            break;
            
        case HTTP_EVENT_ERROR:
            if (current_callback) {
                current_callback(-1, "Ошибка http-запроса");
            }
            current_response.clear();
            break;
            
        default:
            break;
    }
    return ESP_OK;
}

void ConnectionManager::static_http_client_task(void* param) {
    ConnectionManager* instance = static_cast<ConnectionManager*>(param);
    instance->http_client_task();
}

void ConnectionManager::http_client_task() {
    HttpRequest request;
    
    while (true) {
        if (xQueueReceive(http_queue, &request, portMAX_DELAY) == pdTRUE) {
            ESP_LOGI(TAG, "Обработка http %s запроса к: %s", 
                     request.method.c_str(), request.url.c_str());
            
            esp_http_client_config_t config = {};
            config.url = request.url.c_str();
            config.event_handler = http_event_handler;
            config.timeout_ms = 10000;
            
            esp_http_client_handle_t client = esp_http_client_init(&config);
            
            if (request.method == "POST") {
                esp_http_client_set_method(client, HTTP_METHOD_POST);
                esp_http_client_set_header(client, "Content-Type", request.content_type.c_str());
                esp_http_client_set_post_field(client, request.data.c_str(), request.data.length());
            } else {
                esp_http_client_set_method(client, HTTP_METHOD_GET);
            }
            
            current_callback = request.callback;
            
            esp_err_t err = esp_http_client_perform(client);
            if (err != ESP_OK) {
                ESP_LOGE(TAG, "Ошибка http запроса: %s", esp_err_to_name(err));
                if (request.callback) {
                    request.callback(-1, "Отправка запроса не удалась");
                }
            }
            
            esp_http_client_cleanup(client);
            current_callback = nullptr;
        }
    }
}

void ConnectionManager::send_http_get(const std::string& url, HttpResponseCallback callback) {
    HttpRequest request;
    request.url = url;
    request.method = "GET";
    request.callback = callback;
    
    if (http_queue) {
        xQueueSend(http_queue, &request, portMAX_DELAY);
    }
}

void ConnectionManager::send_http_post(const std::string& url, const std::string& data, 
                               const std::string& content_type, HttpResponseCallback callback) {
    HttpRequest request;
    request.url = url;
    request.method = "POST";
    request.data = data;
    request.content_type = content_type;
    request.callback = callback;
    
    if (http_queue) {
        xQueueSend(http_queue, &request, portMAX_DELAY);
    }
}
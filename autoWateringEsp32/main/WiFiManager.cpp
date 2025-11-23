#include "WiFiManager.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_system.h"
#include <cstring>
#include <algorithm>
#include "esp_sntp.h"

WiFiManager::WiFiManager() {
    //Инициализация группы ивентов для получения колбэков
    wifi_event_group = xEventGroupCreate();
}

WiFiManager::~WiFiManager() {
    if (wifi_event_group) {
        vEventGroupDelete(wifi_event_group);
    }
    stop_webserver();
}

void WiFiManager::initialize() {
    ESP_LOGI(TAG, "Инициализация WIFIMANAGER...");
    
    // Инициализация сетевого стека
    esp_netif_init();
    /**
     * Это нужно для того, чтобы все события обрабатывать не в 1 месте, а в разных
     * Так, в коде ниже сообщения с вифи и ip по различным хэндлерам распиханы
     * 
     */
    esp_event_loop_create_default(); //система обработки событий
    
    // Инициализация вифи
    esp_netif_create_default_wifi_sta();
    esp_netif_create_default_wifi_ap();
    
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_wifi_init(&cfg);
    
    // Регистрируем handler для событий вифи
    esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID,
                                       &static_wifi_event_handler, this, nullptr);
    esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP,
                                       &static_wifi_event_handler, this, nullptr);
    
    // Попытка загрузки существующих данных и памяти устройства для подключения к вифи
    WiFiCredentials creds = load_credentials();
    if (creds.is_valid()) {
        ESP_LOGI(TAG, "Найдены сохранённые данные для вифи: %s", creds.ssid.c_str());
        connect_to_wifi(creds);
    } else {
        ESP_LOGI(TAG, "Нет данных для вифи");
        start_softap();
    }
}

static void time_sync_notification_cb(struct timeval *tv)
{
    ESP_LOGI("SNTP", "Time synchronized");
    setenv("TZ", "MSK-3", 1);
    tzset(); // применяем часовой пояс
}

void WiFiManager::initSNTP()
{
    ESP_LOGI(TAG, "Initializing SNTP...");

    sntp_setoperatingmode(SNTP_OPMODE_POLL);
    sntp_setservername(0, "time.google.com");
    sntp_setservername(1, "time1.google.com");
    sntp_setservername(2, "pool.ntp.org");
    sntp_set_time_sync_notification_cb(time_sync_notification_cb);
    sntp_init();

    // Ждем синхронизации времени до 5 секунд
    int retry = 0;
    const int retry_count = 30;
    while (sntp_get_sync_status() == SNTP_SYNC_STATUS_RESET && retry < retry_count) {
        ESP_LOGI(TAG, "Waiting for system time to be set... (%d/%d)", retry + 1, retry_count);
        vTaskDelay(500 / portTICK_PERIOD_MS);
        retry++;
    }

    time_t now = 0;
    struct tm timeinfo = {};
    time(&now);
    localtime_r(&now, &timeinfo);

    ESP_LOGI(TAG, "Current time: %02d:%02d:%02d %02d.%02d.%04d",
             timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec,
             timeinfo.tm_mday, timeinfo.tm_mon + 1, timeinfo.tm_year + 1900);
}

void WiFiManager::start_softap() {
    ESP_LOGI(AP_TAG, "Запуск точки доступа...");
    
    esp_wifi_disconnect();
    esp_wifi_stop();

    // Создаём точку доступа
    esp_netif_create_default_wifi_ap();
    
    // Конфигурируем точку доступа
    wifi_config_t ap_config = {};
    strcpy(reinterpret_cast<char*>(ap_config.ap.ssid), "ESP32_Setup");
    ap_config.ap.ssid_len = strlen("ESP32_Setup");
    ap_config.ap.channel = 1;
    ap_config.ap.max_connection = 4;
    ap_config.ap.authmode = WIFI_AUTH_OPEN;
    
    esp_wifi_set_mode(WIFI_MODE_AP);
    esp_wifi_set_config(WIFI_IF_AP, &ap_config);
    esp_wifi_start();
    
    start_webserver();
    ESP_LOGI(AP_TAG, "Точка доступа работает. SSID: ESP32_Setup, IP: 192.168.4.1");
}

void WiFiManager::connect_to_wifi(const WiFiCredentials& creds) {
    ESP_LOGI(TAG, "Подключаемся к WiFi: %s", creds.ssid.c_str());
    
    esp_wifi_stop();
    esp_wifi_set_mode(WIFI_MODE_STA);
    
    wifi_config_t sta_config = {};
    strncpy(reinterpret_cast<char*>(sta_config.sta.ssid), creds.ssid.c_str(), 
            sizeof(sta_config.sta.ssid));
    strncpy(reinterpret_cast<char*>(sta_config.sta.password), creds.password.c_str(),
            sizeof(sta_config.sta.password));
    sta_config.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
    
    esp_wifi_set_config(WIFI_IF_STA, &sta_config);
    esp_wifi_start();
    
    /**
     * Тут мы ждём подключения к вифи 30 секунд, 
     * если не получается, то пишем
     * 
     */
    EventBits_t bits = xEventGroupWaitBits(wifi_event_group,
        WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
        pdFALSE, pdFALSE, 30000 / portTICK_PERIOD_MS);
    
    if (bits & WIFI_CONNECTED_BIT) {
        ESP_LOGI(TAG, "Подключение в WiFi успешно!");
    } else if (bits & WIFI_FAIL_BIT) {
        ESP_LOGI(TAG, "Ошибка подключения к WiFi");
        start_softap();
    } else {
        ESP_LOGE(TAG, "Таймаут WiFi");
        start_softap();
    }
}

void WiFiManager::wifi_event_handler(esp_event_base_t event_base, int32_t event_id, void* event_data) {
    if (event_base == WIFI_EVENT) {
        if (event_id == WIFI_EVENT_STA_START) {
            esp_wifi_connect();//Подключаемся к точке доступа вифи, если включили его(пытаемся)
        } else if (event_id == WIFI_EVENT_STA_DISCONNECTED) {
            wifi_connected = false;
            if (wifi_event_callback) {
                wifi_event_callback(false);//Уведомляем, что у нас проблемы с вифи
            }
            //Пытаемся, пока есть попытки
            if (retry_num < MAX_RETRY) {
                esp_wifi_connect();
                retry_num++;
                ESP_LOGI(TAG, "Попытка подключиться к точке доступа (%d/%d)", retry_num, MAX_RETRY);
            } else {
                xEventGroupSetBits(wifi_event_group, WIFI_FAIL_BIT);
                ESP_LOGI(TAG, "Попытка подключиться к WiFi провальна, запускаем локальную точку доступа");
                start_softap();
            }
        }
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t* event = static_cast<ip_event_got_ip_t*>(event_data);
        ESP_LOGI(TAG, "IP: " IPSTR, IP2STR(&event->ip_info.ip));
        retry_num = 0;
        wifi_connected = true;//Всё успешно, ip получили, офаем точку доступа свою и уведомляем всех
        initSNTP();

        xEventGroupSetBits(wifi_event_group, WIFI_CONNECTED_BIT);
        stop_webserver();
        
        if (wifi_event_callback) {
            wifi_event_callback(true);//Уведомляем sugar daddy, что мы готовы
        }
    }
}

void WiFiManager::static_wifi_event_handler(void* arg, esp_event_base_t event_base, 
                                         int32_t event_id, void* event_data) {
    //Метод, который вызывает другой метод, классека
    WiFiManager* instance = static_cast<WiFiManager*>(arg);
    instance->wifi_event_handler(event_base, event_id, event_data);
}

std::string WiFiManager::get_ip_address() const {
    esp_netif_ip_info_t ip_info;
    //у сетевого интерфейса ip берём)
    esp_netif_t* netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    if (netif && esp_netif_get_ip_info(netif, &ip_info) == ESP_OK) {
        char ip_str[16];
        snprintf(ip_str, sizeof(ip_str), IPSTR, IP2STR(&ip_info.ip));
        return std::string(ip_str);
    }
    return "0.0.0.0";
}

// Начало веб-сервера
void WiFiManager::start_webserver() {
    if (server) return;
    
    //получаем дефолт конфиг, порт
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = 80;
    
    if (httpd_start(&server, &config) == ESP_OK) {
        // самая важная страница(ОНА И НУЖНА ТОК, ну и сохранение)
        httpd_uri_t root_uri = {
            .uri = "/",
            .method = HTTP_GET,
            .handler = root_get_handler,
            .user_ctx = nullptr
        };
        httpd_register_uri_handler(server, &root_uri);
        
        // Сохранение логина/пароля
        httpd_uri_t save_uri = {
            .uri = "/save",
            .method = HTTP_POST,
            .handler = save_post_handler,
            .user_ctx = this
        };
        httpd_register_uri_handler(server, &save_uri);
        
        // статус, но он уже не нужен по идее
        httpd_uri_t api_uri = {
            .uri = "/api/status",
            .method = HTTP_GET,
            .handler = api_handler,
            .user_ctx = this
        };
        httpd_register_uri_handler(server, &api_uri);
        
        ESP_LOGI(TAG, "Веб-сервер запущен на порту 80");
    } else {
        ESP_LOGE(TAG, "Ошибка запуска веб-сервера");
    }
}

void WiFiManager::stop_webserver() {
    if (server) {
        httpd_stop(server);
        server = nullptr;
        ESP_LOGI(TAG, "Веб-сервер остановлен успешно");
    }
}

esp_err_t WiFiManager::root_get_handler(httpd_req_t *req) {
    //TODO: придумать способ, как избежать того, ЧТО ВНИЗУ
    //(мне это не нравится, но пока только так регать сети вифи могу)
    const char* html_form = 
        "<html>"
        "<head><title>ESP32 Wi-Fi Setup</title>"
        "<meta name='viewport' content='width=device-width, initial-scale=1'>"
        "<style>"
        "body { font-family: Arial; margin: 40px; }"
        ".container { max-width: 400px; margin: 0 auto; }"
        "input { width: 100%; padding: 10px; margin: 8px 0; }"
        "button { background: #4CAF50; color: white; padding: 12px; border: none; width: 100%; }"
        ".info { background: #f0f0f0; padding: 10px; margin: 10px 0; border-radius: 5px; }"
        "</style>"
        "</head>"
        "<body>"
        "<div class='container'>"
        "<h2>ESP32 Wi-Fi Setup</h2>"
        "<div class='info'>"
        "<strong>Access this page via:</strong><br>"
        "http://192.168.4.1"
        "</div>"
        "<form method='post' action='/save'>"
        "<input type='text' name='ssid' placeholder='Wi-Fi SSID' required><br>"
        "<input type='password' name='password' placeholder='Wi-Fi Password' required><br>"
        "<button type='submit'>Save & Connect</button>"
        "</form>"
        "</div>"
        "</body>"
        "</html>";
    
    httpd_resp_set_type(req, "text/html");
    return httpd_resp_send(req, html_form, strlen(html_form));
}

esp_err_t WiFiManager::save_post_handler(httpd_req_t *req) {
    //Метод, который вызывает другой метод, классека
    WiFiManager* instance = static_cast<WiFiManager*>(req->user_ctx);
    return instance->handle_save_post(req);
}

esp_err_t WiFiManager::handle_save_post(httpd_req_t *req) {
    char buffer[256];
    std::string form_data;
    int remaining = req->content_len;
    
    // Считываем все данные в буфер
    while (remaining > 0) {
        int to_read = std::min(remaining, static_cast<int>(sizeof(buffer)));
        int ret = httpd_req_recv(req, buffer, to_read);
        
        if (ret <= 0) {
            if (ret == HTTPD_SOCK_ERR_TIMEOUT) continue;
            return ESP_FAIL;
        }
        
        form_data.append(buffer, ret);
        remaining -= ret;
    }
    
    ESP_LOGI(TAG, "Получены данные из формы: %s", form_data.c_str());
    
    // Получаем логин/пароль из данных ии проверяем их на валидность
    WiFiCredentials creds = parse_form_data(form_data);
    // Пока что тут заглушка вместо проверки
    if (creds.is_valid()) {
        ESP_LOGI(TAG, "Сохранения данных по WiFi");
        save_credentials(creds);
        
        const char* response = 
            "<html><body><h2>Данные сохранены! Устройство перезапустится для их применени...</h2></body></html>";
        httpd_resp_send(req, response, strlen(response));
        
        vTaskDelay(2000 / portTICK_PERIOD_MS);
        esp_restart();
    } else {
        ESP_LOGE(TAG, "Ошибка! Проверьте введённые данные");
        httpd_resp_send_500(req);
        return ESP_FAIL;
    }
    
    return ESP_OK;
}

esp_err_t WiFiManager::api_handler(httpd_req_t* req) {
    WiFiManager* instance = static_cast<WiFiManager*>(req->user_ctx);
    char response[256];
    snprintf(response, sizeof(response),
            "{\"status\":\"success\",\"ip_address\":\"%s\",\"connected\":%s}",
            instance->get_ip_address().c_str(),
            instance->is_connected() ? "true" : "false");
    
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_send(req, response, strlen(response));
}

WiFiCredentials WiFiManager::load_credentials() {
    WiFiCredentials creds;
    nvs_handle_t nvs_handle;
    
    if (nvs_open("storage", NVS_READONLY, &nvs_handle) == ESP_OK) {
        char ssid[32] = {0};
        char password[64] = {0};
        size_t ssid_len = sizeof(ssid);
        size_t password_len = sizeof(password);
        
        if (nvs_get_str(nvs_handle, "wifi_ssid", ssid, &ssid_len) == ESP_OK &&
            nvs_get_str(nvs_handle, "wifi_password", password, &password_len) == ESP_OK) {
            creds.ssid = ssid;
            creds.password = password;
            ESP_LOGI(TAG, "Загружены данные по WiFi: %s", creds.ssid.c_str());
        } else {
            ESP_LOGI(TAG, "Не найдено сохранённых данных по WiFI в NVS");
        }
        nvs_close(nvs_handle);
    }
    return creds;
}

esp_err_t WiFiManager::save_credentials(const WiFiCredentials& creds) {
    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open("storage", NVS_READWRITE, &nvs_handle);
    if (err != ESP_OK) return err;
    
    err = nvs_set_str(nvs_handle, "wifi_ssid", creds.ssid.c_str());
    if (err == ESP_OK) {
        err = nvs_set_str(nvs_handle, "wifi_password", creds.password.c_str());
    }
    if (err == ESP_OK) {
        err = nvs_commit(nvs_handle);
    }
    
    nvs_close(nvs_handle);
    
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "Данные WiFi сохранены");
    } else {
        ESP_LOGE(TAG, "Ошибка сохранени данных WiFI: %s", esp_err_to_name(err));
    }
    
    return err;
}

std::string WiFiManager::url_decode(const std::string& str) {
    std::string result;
    result.reserve(str.length());
    
    for (size_t i = 0; i < str.length(); ++i) {
        if (str[i] == '%' && i + 2 < str.length()) {
            //тут с hex ситуация, %20 - это пробел, мы ищем такой и в символ преобразуем
            std::string hex = str.substr(i + 1, 2);
            char decoded_char = static_cast<char>(std::strtol(hex.c_str(), nullptr, 16));
            result += decoded_char;
            i += 2;
        } else if (str[i] == '+') {
            //Аналогично, но с плюсом
            result += ' ';
        } else {
            result += str[i];
        }
    }
    return result;
}

WiFiCredentials WiFiManager::parse_form_data(const std::string& data) {
    WiFiCredentials creds;
    
    size_t pos = 0;
    while (pos < data.length()) {
        size_t amp_pos = data.find('&', pos);
        std::string pair = data.substr(pos, amp_pos - pos);
        
        size_t eq_pos = pair.find('=');
        if (eq_pos != std::string::npos) {
            std::string key = pair.substr(0, eq_pos);
            std::string value = pair.substr(eq_pos + 1);
            
            //Данные поступают в закодированном виде(пробелы в + или %20 преобразуются) и мы должны расшифровать
            if (key == "ssid") {
                creds.ssid = url_decode(value);
            } else if (key == "password") {
                creds.password = url_decode(value);
            }
        }
        
        pos = (amp_pos == std::string::npos) ? data.length() : amp_pos + 1;
    }
    
    ESP_LOGI(TAG, "SSID: '%s', Password: '%s'", 
             creds.ssid.c_str(), creds.password.c_str());
    return creds;
}
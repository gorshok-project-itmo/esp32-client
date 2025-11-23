#pragma once

#include <string>
#include <functional>
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "esp_wifi.h"
#include "esp_http_server.h"
#include "esp_netif.h"

/**
 * @brief Структура для хранения данных о сети вифи
 * 
 */
struct WiFiCredentials {
        std::string ssid;
        std::string password;
        
        WiFiCredentials() = default;
        WiFiCredentials(const std::string& s, const std::string& p) : ssid(s), password(p) {}
        
        bool is_valid() const { return !ssid.empty() && !password.empty(); }
    };

/**
 * @brief Класс для создания своей точки доступа(получение данных о wifi) и подключению к wifi(далее вифи))))))
 * 
 */
class WiFiManager {
public:
    /**
     * @brief Бит успешного подключения в вифи
     * 
     */
    static constexpr BaseType_t WIFI_CONNECTED_BIT = BIT0;
        /**
     * @brief Бит неуспешного подключения в вифи
     * 
     */
    static constexpr BaseType_t WIFI_FAIL_BIT = BIT1;

    /**
     * @brief Callback на подключение к вифи
     * 
     */
    using WiFiEventCallback = std::function<void(bool connected)>;

    WiFiManager();
    ~WiFiManager();

    /**
     * @brief Инициализация модуля вифи(если нет сохранённых даннх о подключении, то их получение через точку доступа)
     * 
     */
    void initialize();
    /**
     * @brief Назначение callback на подключение к вифи
     * 
     * @param callback 
     */
    void set_event_callback(WiFiEventCallback callback) { wifi_event_callback = callback; }
    
    /**
     * @brief Get the ip address object
     * 
     * @return std::string - ip адрес или 0.0.0.0 в случае ошибки
     */
    std::string get_ip_address() const;
    bool is_connected() const { return wifi_connected; }

private:
    /**
     * @brief Тэг для обозначения текущего режима(подключён к вифи)
     * 
     */
    static constexpr const char* TAG = "WiFiManager";
    /**
     * @brief Тэг для обозначения текущего режима(точка доступа)
     * 
     */
    static constexpr const char* AP_TAG = "SoftAP";
    /**
     * @brief Максимальное количество попыток подключения к вифи, потом своя точка доступа и новые данные для вифи)
     * 
     */
    static constexpr int MAX_RETRY = 5;


    /**
     * @brief Механизм синхронизации FreeRTOS, помогает задачам ждать несколько событий одновременно.
     * Например, если ждём успех или неудачу при подключени. Похож на битовые флаги.
     * 
     */
    EventGroupHandle_t wifi_event_group;
    /**
     * @brief Текущая попытка при подключении к вифи 
     * 
     */
    int retry_num = 0;
    /**
     * @brief Дескриптор сервера (ТОЧКА ДОСТУПА)
     * 
     */
    httpd_handle_t server = nullptr;
    /**
     * @brief Подключен ли сейчас вифи))
     * 
     */
    bool wifi_connected = false;
    /**
     * @brief Callback для уведомления о событиях вифи(если вифи выключен, то точку доступа запускаем,
     * если вифи включен, значит веб-сервер нам уже нинада)
     * 
     */
    WiFiEventCallback wifi_event_callback;

    // Методы для точки доступа(веб-сервер одностраничный)
    /**
     * @brief Запуск веб-сервера
     * 
     */
    void start_webserver();
    /**
     * @brief Остановка веб-сервера
     * 
     */
    void stop_webserver();
    
    // Методы для запуска точки доступа
    /**
     * @brief Запуск точки доступа(также стартует веб-сервер)
     * 
     */
    void start_softap();
    /**
     * @brief Функция для подключения к вифи
     * 
     * @param creds - данные о вифи(логин там, пароль и мб что-то ещоооо)
     */
    void connect_to_wifi(const WiFiCredentials& creds);
    

    /* Тут есть дублирование, т.к. ESP32 работает с ванильным СИ, а там классов нееет
     * Поэтому, в статической версии берётся класс и возвращаем нестатический метод(для регистрации колбэка, например)
     */
    
    /**
     * @brief Управление событиями вифи, ip(отключение точек доступа, retry и тд)
     * 
     * @param event_base - вид события(вифи или ip)
     * @param event_id - само событие(статус, например, вифи подключён, вифи отключён)
     * @param event_data - доп инфа, например ip
     */
     void wifi_event_handler(esp_event_base_t event_base, int32_t event_id, void* event_data);
    /**
     * @brief Мост для wifi_event_handler
     * 
     * @param arg - объект класса WiFiManager
     * @param event_base - вид события(вифи или ip)
     * @param event_id - само событие(статус, например, вифи подключён, вифи отключён)
     * @param event_data - доп инфа, например ip
     */
    static void static_wifi_event_handler(void* arg, esp_event_base_t event_base, 
                                         int32_t event_id, void* event_data);
    

    //УПРАВЛЕНИЕ ДАННЫМИ О ВИФИ

    /**
     * @brief Загрузка данных о вифи(которые в памяти сохранили)
     * 
     * @return WiFiCredentials - данные о вифи
     */
    WiFiCredentials load_credentials();
    /**
     * @brief Сохранить данные о вифи
     * 
     * @param creds - данные о вифи
     * @return esp_err_t - успешно ли?
     */
    esp_err_t save_credentials(const WiFiCredentials& creds);
    /**
     * @brief Парсим данные из формы)
     * 
     * @param data - блок
     * @return WiFiCredentials 
     */
    WiFiCredentials parse_form_data(const std::string& data);
    std::string url_decode(const std::string& str);
    
    // Всё, что связано с точкой доступа
    /**
     * @brief Обработка сохранения данных о вифи
     * 
     * @param req - запрос
     * @return esp_err_t - успешно ли?
     */
    esp_err_t handle_save_post(httpd_req_t *req);
    /**
     * @brief Страничка для ввода логина/пароля
     * 
     * @param req - запрос
     * @return esp_err_t - успешно ли?
     */
    static esp_err_t root_get_handler(httpd_req_t *req);
    /**
     * @brief мост для handle_save_post
     * 
     * @param req - запрос
     * @return esp_err_t - успешно ли
     */
    static esp_err_t save_post_handler(httpd_req_t *req);
    //TODO:вырезать это
    /**
     * @brief статус(НАДО УБРАТЬ) 
     * 
     * @param req 
     * @return esp_err_t 
     */
    static esp_err_t api_handler(httpd_req_t *req);

    void initSNTP();
};
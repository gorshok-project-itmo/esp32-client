#pragma once

#include "WiFiManager.h"
#include "ConnectionManager.h"
#include "DeviceManager.h"


/**
 * @brief Главный класс приложения
 * 
 */
class Application {
public:
    Application();
    ~Application();

    void initialize();
    void run();

private:
    static constexpr const char* TAG = "Application";
    //TODO СКРЫТЬ ip, придумать, как его спрятать нормально
    //TODO сделать защищённое соединение, а не дефолтное
    static constexpr const char* WEBSOCKET_URI = "ws://192.168.3.158:8080/";

    /**
     * @brief Класс, отвечающий за подклчение к вифи
     * 
     */
    WiFiManager wifi_manager;
    /**
     * @brief Класс, отвечающий за работу с сервером
     * 
     */
    ConnectionManager connection_manager;
    /**
     * @brief Класс, отвечающий за работу с устройством
     * 
     */
    DeviceManager device_manager;

    //Функции для callback
    void on_wifi_connected(bool connected);
    void on_websocket_connected(bool connected);
    void on_server_command(const std::string& command, const std::string& data);
};
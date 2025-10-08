#pragma once

#include <string>
#include <functional>
#include <map>
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/**
 * @brief Класс, который управляет устройством, его портами и тд
 * 
 */
class DeviceManager {
public:
    /**
     * @brief Шаблон для функций-обработчиков комманд(команда и доп данные)
     * 
     */
    using CommandHandler = std::function<void(const std::string& command, const std::string& data)>;

    DeviceManager();
    ~DeviceManager();

    /**
     * @brief Инициализация портов
     * 
     */
    void initialize();
    /**
     * @brief Регистрируем CommandHandler(обработчика команд)
     * 
     * @param command Команда
     * @param handler Функция-обработчик
     */
    void register_command_handler(const std::string& command, CommandHandler handler);
    /**
     * @brief Обработка команды(поиск обработчика и обработка)
     * 
     * @param command Команда
     * @param data Функция-обработчик
     */
    void handle_command(const std::string& command, const std::string& data);
    
    std::string get_device_id() const { return device_id; }
    std::string get_device_info() const;

private:
    static constexpr const char* TAG = "DeviceManager";
    /**
     * @brief gpio для включения/выключения светодиода встроенного
     * 
     */
    static constexpr gpio_num_t STATUS_LED_GPIO = GPIO_NUM_2;

    std::string device_id;
    std::map<std::string, CommandHandler> command_handlers;

    /**
     * @brief Генерируем на основе Mac-адреса, потом
     * Желательно генерировать на сервере и записывать полученный ответ
     * 
     */
    void generate_device_id();
    //Сохранение и загрузка id устройства
    void save_device_id();
    bool load_device_id();
    
    //Регистрация стандартных обработчиков(для тестовых комманд)
    void setup_default_handlers();
    
    // Тестовые команды
    void handle_led_command(const std::string& data);
    void handle_restart_command();
    void handle_info_command();
    // Команда для heart bits (клиент-сервер)
    void handle_ping_command();
};
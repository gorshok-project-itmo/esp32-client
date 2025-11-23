#pragma once

#include <string>
#include <functional>
#include <map>
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "HumidityManager.h"
#include "PlantManager.h"
#include "nvs_flash.h"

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
    std::string get_humidity_info();
    bool add_plant(const std::string& data);//Добавление растения(слота под него)
    std::string get_humidity_plant_info(int number);//Получение влажности почвы определённого растения
    bool add_plant_schedules(std::string plantNumber,std::vector<WateringSchedule>& schedules);
    bool parse_and_add_schedules(const std::string& json_data);
    bool parse_schedule_command(const std::string& json_data, int& plant_number, std::vector<WateringSchedule>& schedules); 
    bool setPlantMode(int plantNumber,WateringMode mode);
    bool setMinEarthHumidity(int plantNumber, int minHearthHumidity);
    bool setMaxWateringTime(int plantNumber, int timeSecs);
    void initAdc1();

private:
    adc_oneshot_unit_handle_t adc1_handle;
    static constexpr const char* TAG = "DeviceManager";
    /**
     * @brief gpio для включения/выключения светодиода встроенного
     * 
     */
    static constexpr gpio_num_t STATUS_LED_GPIO = GPIO_NUM_2;
    /**
     * @brief Количество помп(максимальное)
     * 
     */
    static const int PUMPSIZE=8;
    /**
     * @brief gpio для включения/выключения помп(8 растений максимум)
     * GPIO_NUM_NC - ни к чему не подключён, свободен
     */
    static constexpr gpio_num_t PUMP_GPIO[PUMPSIZE] = {GPIO_NUM_23,GPIO_NUM_22,
    GPIO_NUM_NC,GPIO_NUM_NC,GPIO_NUM_NC,GPIO_NUM_NC,GPIO_NUM_NC,GPIO_NUM_NC};

    static constexpr gpio_num_t waterLevelPlant1 = GPIO_NUM_15;

    std::vector<PlantScheme> plantSchemes;

    std::string device_id;
    std::map<std::string, CommandHandler> command_handlers;

    HumidityManager manager;
    std::vector<PlantManager*> plants;
    std::vector<PlantScheme> localSchemes;

    
    nvs_handle_t nvs_handle;
    const char* NAMESPACE_PLANT_SCHEMES_STORAGE="plants";
    bool savePlantSchemes(const std::vector<PlantScheme>& schemes);
    std::vector<PlantScheme> loadPlantSchemes();
    void clearStorage();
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
    void handle_humidity_command();
    void handle_water_command(const std::string& data);
    // Команда для heart bits (клиент-сервер)
    void handle_ping_command();
};
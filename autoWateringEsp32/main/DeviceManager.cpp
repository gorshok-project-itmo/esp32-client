#include "DeviceManager.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_system.h"
#include "esp_mac.h"
#include <cstdio>
#include "cJSON.h"

DeviceManager::DeviceManager() {
    generate_device_id();
    setup_default_handlers();
    initAdc1();
     esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        // Если NVS поврежден, стираем и инициализируем заново
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
    localSchemes=loadPlantSchemes();
    ESP_LOGI(TAG,"i init local plantManagers");
    for(int i = 0;i < localSchemes.size();i++)
    {
        plants.push_back(new PlantManager(localSchemes[i],&adc1_handle));
    }
    ESP_LOGI(TAG,"i inited all local plantManagers");
    //Настраиваем конфиги
    plantSchemes = {
        // Растение 1
        {
            .plantName=1,                                        //Номер растения
            .channel_earth_humidity_level = ADC_CHANNEL_6,      // GPIO34
            .min_earth_humidity = 0,                            // Минимум 0% влажности
            .gpio_pump = GPIO_NUM_23,                           // Помпа на GPIO5
            .gpio_water_level = GPIO_NUM_15,                    // Общий датчик уровня воды
            .max_watering_time = 10,                            // Полив
        },
        
        // Растение 2  
        {
            .plantName=2,                                        //Номер растения
            .channel_earth_humidity_level = ADC_CHANNEL_7,      // GPIO35
            .min_earth_humidity = 40,                           // Минимум 0% влажности
            .gpio_pump = GPIO_NUM_22,                           // Помпа на GPIO18
            .gpio_water_level = GPIO_NUM_15,                    // Общий датчик уровня воды
            .max_watering_time = 10,                             // Полив
        },
        
        // Растение 3
        {
            .plantName=3,                                        //Номер растения
            .channel_earth_humidity_level = ADC_CHANNEL_4,      // GPIO32
            .min_earth_humidity = 25,                           // Минимум 0% влажности
            .gpio_pump = GPIO_NUM_NC,                           // Помпа на GPIO19
            .gpio_water_level = GPIO_NUM_15,                    // Общий датчик уровня воды
            .max_watering_time = 10                             // Полив
        }
    };
    manager=HumidityManager(GPIO_NUM_4,DHT_TYPE_DHT11);
}

DeviceManager::~DeviceManager() {
    for(int i = 0;i < plants.size();i++)
    {
        if(plants[i])
        {
            delete plants[i];
            plants[i]=nullptr;
        }
    }
    gpio_set_level(STATUS_LED_GPIO, 0);
    if (nvs_handle) {
        nvs_close(nvs_handle);
    }
}

void DeviceManager::initialize() {
    // Инициализация светодиода
    gpio_reset_pin(STATUS_LED_GPIO);
    gpio_set_direction(STATUS_LED_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_level(STATUS_LED_GPIO, 0);

    //Инициализация уровня воды
    gpio_set_direction(waterLevelPlant1, GPIO_MODE_INPUT);
    gpio_pullup_en(waterLevelPlant1); // Подтяжка к питанию
    
    
    //Инициализация помп
    for(int i = 0;i<PUMPSIZE;i++)
    {
        if(PUMP_GPIO[i]!=GPIO_NUM_NC)
        {
            gpio_reset_pin(PUMP_GPIO[i]);
            gpio_set_direction(PUMP_GPIO[i],GPIO_MODE_OUTPUT);
            gpio_set_level(PUMP_GPIO[i], 0);
        }
    }


    ESP_LOGI(TAG, "DeviceManager initialized with ID: %s", device_id.c_str());
}

void DeviceManager::initAdc1()
{
        adc_oneshot_unit_init_cfg_t init_config = {
        .unit_id = ADC_UNIT,
        .ulp_mode = ADC_ULP_MODE_DISABLE,
    };
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&init_config, &adc1_handle));
}

void DeviceManager::setup_default_handlers() {
    register_command_handler("led", [this](const std::string& cmd, const std::string& data) {
        handle_led_command(data);
    });
    
    register_command_handler("restart", [this](const std::string& cmd, const std::string& data) {
        handle_restart_command();
    });
    
    register_command_handler("info", [this](const std::string& cmd, const std::string& data) {
        handle_info_command();
    });
    
    register_command_handler("ping", [this](const std::string& cmd, const std::string& data) {
        handle_ping_command();
    });
    register_command_handler("water", [this](const std::string& cmd, const std::string& data) {
        handle_water_command(data);
    });
    register_command_handler("humidity", [this](const std::string& cmd, const std::string& data) {
        handle_humidity_command();
    });
    
    
    ESP_LOGI(TAG, "Default command handlers registered");
}

void DeviceManager::register_command_handler(const std::string& command, CommandHandler handler) {
    command_handlers[command] = handler;
    ESP_LOGI(TAG, "Registered command handler for: %s", command.c_str());
}

void DeviceManager::handle_command(const std::string& command, const std::string& data) {
    auto it = command_handlers.find(command);
    if (it != command_handlers.end()) {
        ESP_LOGI(TAG, "Executing command: %s with data: %s", command.c_str(), data.c_str());
        it->second(command, data);
    } else {
        ESP_LOGW(TAG, "Unknown command: %s", command.c_str());
    }
}

void DeviceManager::handle_led_command(const std::string& data) {
    ESP_LOGI(TAG, "LED command received: %s", data.c_str());
    if (data == "on" || data == "1") {
        gpio_set_level(STATUS_LED_GPIO, 1);
    } else if (data == "off" || data == "0") {
        gpio_set_level(STATUS_LED_GPIO, 0);
    }
}

void DeviceManager::handle_restart_command() {
    ESP_LOGI(TAG, "Restart command received");
    vTaskDelay(3000 / portTICK_PERIOD_MS);
    esp_restart();
}

void DeviceManager::handle_info_command() {
    ESP_LOGI(TAG, "Info request received");
    // Ответ обрабатывается get_device_info()
}

void DeviceManager::handle_humidity_command() {
    ESP_LOGI(TAG, "Info request received");
    // Ответ обрабатывается get_device_info()
}

void DeviceManager::handle_water_command(const std::string &data)
{
    ESP_LOGI(TAG, "Water command received %s", data.c_str());
    if(data.size()>0){
        int number = std::stoi(data);
        for(int i = 0;i < plants.size(); i++)
        {
            if(plants[i]->getPlantNumber()==number)
            {
                plants[i]->tryWater();
            }
        }
    }else{
        for(int i = 0;i < plants.size(); i++)
        {
            plants[i]->stopWatering();
        }
        // ESP_LOGI(TAG, "I SET 0");
        // for(int i = 0;i<PUMPSIZE;i++)
        // {
        //     if(PUMP_GPIO[i]!=GPIO_NUM_NC)
        //     {
        //         gpio_set_level(PUMP_GPIO[i],0);
        //     }
        // }
    }
}

bool DeviceManager::add_plant(const std::string& data)
{
    int number = std::stoi(data);
    for(int i = 0;i < plants.size(); i++)
    {
        if(plants[i]->getPlantNumber()==number) return false;
    }

    ESP_LOGI(TAG, "add plant command received %s",data.c_str());
    if(data == "1")
    {
        plants.push_back(new PlantManager(plantSchemes[0],&adc1_handle));
        localSchemes.push_back(plantSchemes[0]);
    }else if(data == "2")
    {
        plants.push_back(new PlantManager(plantSchemes[1],&adc1_handle));
        localSchemes.push_back(plantSchemes[1]);
    }else if(data == "3")
    {
        plants.push_back(new PlantManager(plantSchemes[2],&adc1_handle));
        localSchemes.push_back(plantSchemes[2]);
    }else{
        ESP_LOGE(TAG, "ERROR ADDING PLANT");
        return false;
    }
    savePlantSchemes(localSchemes);
    return true;
}

void DeviceManager::handle_ping_command() {
    ESP_LOGI(TAG, "Ping received");
    // Ответ обрабатывается ConnectionManager
}

std::string DeviceManager::get_device_info() const {
    char info[512];
    snprintf(info, sizeof(info),
            "{\"device_id\":\"%s\",\"free_heap\":%ld,\"min_free\":%ld,\"uptime\":%lu,\"sdk_version\":\"%s\"}",
            device_id.c_str(),
            esp_get_free_heap_size(),
            esp_get_minimum_free_heap_size(),
            xTaskGetTickCount() * portTICK_PERIOD_MS / 1000,
            esp_get_idf_version());
    return std::string(info);
}

std::string DeviceManager::get_humidity_info() {
    ESP_LOGI(TAG, "I try read humidity");
    HumidityStruct answ = manager.read();
    ESP_LOGI(TAG, "I already read humidity");
    char info[64];
    snprintf(info, sizeof(info),
            "{\"humidity\":\"%.1f\",\"temperature\":\"%.1f\"}",
            answ.humidity,
            answ.temperature);
            
    ESP_LOGI(TAG, "I try send humidity");
    return info;
}

std::string DeviceManager::get_humidity_plant_info(int number)
{
    for(int i = 0;i < plants.size(); i++)
    {
        if(plants[i]->getPlantNumber()==number)
        {
            int num = plants[i]->getEarthHumidity();
            ESP_LOGI(TAG, "I found plant %d",num);
            return std::to_string(number) + ":" + std::to_string(num);
        }
    }
    return "error";
}

void DeviceManager::generate_device_id() {
    if (!load_device_id()) {
        // на основе мак-адреса
        uint8_t mac[6];
        esp_efuse_mac_get_default(mac);
        
        char id[32];
        snprintf(id, sizeof(id), "esp32_%02x%02x%02x%02x%02x%02x", 
                mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
        device_id = id;
        
        save_device_id();
        ESP_LOGI(TAG, "Generated new device ID: %s", device_id.c_str());
    }
}

void DeviceManager::save_device_id() {
    nvs_handle_t nvs_handle;
    if (nvs_open("storage", NVS_READWRITE, &nvs_handle) == ESP_OK) {
        nvs_set_str(nvs_handle, "device_id", device_id.c_str());
        nvs_commit(nvs_handle);
        nvs_close(nvs_handle);
        ESP_LOGI(TAG, "Device ID saved to NVS: %s", device_id.c_str());
    } else {
        ESP_LOGE(TAG, "Failed to save device ID to NVS");
    }
}

bool DeviceManager::parse_and_add_schedules(const std::string& json_data) {
    int plant_number;
    std::vector<WateringSchedule> schedules;
    
    if (parse_schedule_command(json_data, plant_number, schedules)) {
        return add_plant_schedules(std::to_string(plant_number), schedules);
    }
    return false;
}

bool DeviceManager::parse_schedule_command(const std::string& json_data, int& plant_number, std::vector<WateringSchedule>& schedules) {
    ESP_LOGI(TAG, "parse_schedule_command received: %s", json_data.c_str());
    
    if (json_data.empty()) {
        ESP_LOGE(TAG, "Empty JSON data");
        return false;
    }
    
    cJSON* root = cJSON_Parse(json_data.c_str());
    if (!root) {
        ESP_LOGE(TAG, "cJSON parse failed");
        const char* error_ptr = cJSON_GetErrorPtr();
        if (error_ptr) {
            ESP_LOGE(TAG, "Error before: %s", error_ptr);
        }
        return false;
    }
    
    ESP_LOGI(TAG, "JSON parsed successfully");
    
    cJSON* plant_json = cJSON_GetObjectItem(root, "plantNumber");
    if (!plant_json || !cJSON_IsNumber(plant_json)) {
        ESP_LOGE(TAG, "plantNumber not found or not a number");
        cJSON_Delete(root);
        return false;
    }
    
    plant_number = plant_json->valueint;
    ESP_LOGI(TAG, "Plant number: %d", plant_number);
    
    cJSON* schedules_json = cJSON_GetObjectItem(root, "schedules");
    if (!schedules_json || !cJSON_IsArray(schedules_json)) {
        ESP_LOGE(TAG, "schedules not found or not an array");
        cJSON_Delete(root);
        return false;
    }
    
    int schedules_count = cJSON_GetArraySize(schedules_json);
    ESP_LOGI(TAG, "Found %d schedules", schedules_count);
    
    for (int i = 0; i < schedules_count; i++) {
        cJSON* item = cJSON_GetArrayItem(schedules_json, i);
        if (!item) continue;
        
        WateringSchedule schedule;
        
        cJSON* hour_json = cJSON_GetObjectItem(item, "hour");
        cJSON* minute_json = cJSON_GetObjectItem(item, "minute");
        cJSON* days_json = cJSON_GetObjectItem(item, "days");
        
        if (!hour_json || !minute_json || !days_json ||
            !cJSON_IsNumber(hour_json) || !cJSON_IsNumber(minute_json) || !cJSON_IsArray(days_json)) {
            ESP_LOGE(TAG, "Invalid schedule item %d", i);
            continue;
        }
        
        schedule.hour = hour_json->valueint;
        schedule.minute = minute_json->valueint;
        schedule.days_of_week = (DayOfWeek)0;
        
        ESP_LOGI(TAG, "Schedule %d: %02d:%02d", i, schedule.hour, schedule.minute);
        
        int days_count = cJSON_GetArraySize(days_json);
        for (int j = 0; j < days_count; j++) {
            cJSON* day_item = cJSON_GetArrayItem(days_json, j);
            if (!day_item) continue;
            
            if (cJSON_IsString(day_item)) {
                std::string day_str = day_item->valuestring;
                ESP_LOGI(TAG, "Day string: %s", day_str.c_str());
                
                if (day_str == "monday" || day_str == "mon") 
                    schedule.days_of_week = (DayOfWeek)(schedule.days_of_week | MONDAY);
                else if (day_str == "tuesday" || day_str == "tue") 
                    schedule.days_of_week = (DayOfWeek)(schedule.days_of_week | TUESDAY);
                else if (day_str == "wednesday" || day_str == "wed") 
                    schedule.days_of_week = (DayOfWeek)(schedule.days_of_week | WEDNESDAY);
                else if (day_str == "thursday" || day_str == "thu") 
                    schedule.days_of_week = (DayOfWeek)(schedule.days_of_week | THURSDAY);
                else if (day_str == "friday" || day_str == "fri") 
                    schedule.days_of_week = (DayOfWeek)(schedule.days_of_week | FRIDAY);
                else if (day_str == "saturday" || day_str == "sat") 
                    schedule.days_of_week = (DayOfWeek)(schedule.days_of_week | SATURDAY);
                else if (day_str == "sunday" || day_str == "sun") 
                    schedule.days_of_week = (DayOfWeek)(schedule.days_of_week | SUNDAY);
            }
            else if (cJSON_IsNumber(day_item)) {
                int day_num = day_item->valueint;
                ESP_LOGI(TAG, "Day number: %d", day_num);
                
                // 1=понедельник, 2=вторник, ..., 7=воскресенье
                if (day_num >= 1 && day_num <= 7) {
                    DayOfWeek day_flag = (DayOfWeek)(1 << (day_num - 1));
                    schedule.days_of_week = (DayOfWeek)(schedule.days_of_week | day_flag);
                }
            }
        }
        
        schedules.push_back(schedule);
        ESP_LOGI(TAG, "Added schedule with days mask: 0x%02X", schedule.days_of_week);
    }
    
    cJSON_Delete(root);
    
    bool success = !schedules.empty();
    ESP_LOGI(TAG, "parse_schedule_command %s, found %d schedules", 
             success ? "succeeded" : "failed", schedules.size());
    
    return success;
}

bool DeviceManager::setMinEarthHumidity(int plantNumber, int minHearthHumidity)
{
    bool isSuccess=false;
    if(plantNumber<0 || minHearthHumidity < 0 || minHearthHumidity>100) return false;
    for(int i = 0;i < plants.size(); i++)
    {
        if(plants[i]->getPlantNumber()==plantNumber)
        {
            plants[i]->setMinEarthHumidity(minHearthHumidity);
            isSuccess=true;
            break;
        }
    }
    if(isSuccess){
        for(int i = 0;i < localSchemes.size();i++)
        {
            if(localSchemes[i].plantName==plantNumber)
            {
                localSchemes[i].min_earth_humidity=minHearthHumidity;
            }
        }
        savePlantSchemes(localSchemes);
    }
    return isSuccess;
}

bool DeviceManager::setMaxWateringTime(int plantNumber, int timeSecs)
{
    bool isSuccess=false;
    if(plantNumber<0 || timeSecs <0 ) return false;
    for(int i = 0;i < plants.size(); i++)
    {
        if(plants[i]->getPlantNumber()==plantNumber)
        {
            plants[i]->setMaxWateringTime(timeSecs);
            isSuccess=true;
            break;
        }
    }
    if(isSuccess){
        for(int i = 0;i < localSchemes.size();i++)
        {
            if(localSchemes[i].plantName==plantNumber)
            {
                localSchemes[i].max_watering_time=timeSecs;
            }
        }
        savePlantSchemes(localSchemes);
    }
    return isSuccess;
}

bool DeviceManager::setPlantMode(int plantNumber,WateringMode mode)
{
    bool isSuccess=false;
    if(plantNumber<0 || (int) mode < 0) return false;
    for(int i = 0;i < plants.size(); i++)
    {
        if(plants[i]->getPlantNumber()==plantNumber)
        {
            plants[i]->setMode(mode);
            isSuccess=true;
            break;
        }
    }
    if(isSuccess){
        for(int i = 0;i < localSchemes.size();i++)
        {
            if(localSchemes[i].plantName==plantNumber)
            {
                localSchemes[i].mode=mode;
            }
        }
        savePlantSchemes(localSchemes);
    }
    return isSuccess;
}

bool DeviceManager::add_plant_schedules(std::string plantNumber,std::vector<WateringSchedule>& schedules)
{
    ESP_LOGI(TAG, "=== schedules ===");
    for (size_t i = 0; i < schedules.size(); i++) {
        ESP_LOGI(TAG, "Schedule %d: %02d:%02d, days: 0x%02X", 
                i, schedules[i].hour, schedules[i].minute, 
                schedules[i].days_of_week);
    }
    ESP_LOGI(TAG, "=== End schedules ===");
    bool isSuccess=false;
    for(int i = 0;i < plants.size(); i++)
    {
        if(plants[i]->getPlantNumber()==std::stoi(plantNumber))
        {
            plants[i]->clearSchedules();
            for(int k = 0;k < schedules.size();k++)
            {
                plants[i]->addSchedule(schedules[k]);
            }
            isSuccess=true;
            break;
        }
        
    }
    if(isSuccess){
    for(int i = 0;i < localSchemes.size();i++)
    {
        if(localSchemes[i].plantName==std::stoi(plantNumber))
        {
            localSchemes[i].schedules=schedules;
        }
    }
    savePlantSchemes(localSchemes);
}
    return isSuccess;

}

bool DeviceManager::load_device_id() {
    nvs_handle_t nvs_handle;
    char id[64] = {0};
    size_t id_len = sizeof(id);
    
    if (nvs_open("storage", NVS_READONLY, &nvs_handle) == ESP_OK) {
        if (nvs_get_str(nvs_handle, "device_id", id, &id_len) == ESP_OK) {
            device_id = id;
            nvs_close(nvs_handle);
            ESP_LOGI(TAG, "Loaded device ID from NVS: %s", device_id.c_str());
            return true;
        }
        nvs_close(nvs_handle);
    }
    return false;
}


bool DeviceManager::savePlantSchemes(const std::vector<PlantScheme>& schemes) {
    esp_err_t err = nvs_open(NAMESPACE_PLANT_SCHEMES_STORAGE, NVS_READWRITE, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error opening NVS namespace: %s", esp_err_to_name(err));
        return false;
    }
    
    // Сохраняем количество схем
    err = nvs_set_u32(nvs_handle, "count", schemes.size());
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error saving count: %s", esp_err_to_name(err));
        nvs_close(nvs_handle);
        return false;
    }
    
    // Сохраняем каждую схему
    for (size_t i = 0; i < schemes.size(); i++) {
        char key[20];
        int32_t value;
        
        // Базовые параметры
        snprintf(key, sizeof(key), "p%d_name", i);
        value = schemes[i].plantName;
        nvs_set_i32(nvs_handle, key, value);
        
        snprintf(key, sizeof(key), "p%d_channel", i);
        value = schemes[i].channel_earth_humidity_level;
        nvs_set_i32(nvs_handle, key, value);
        
        snprintf(key, sizeof(key), "p%d_min_hum", i);
        value = schemes[i].min_earth_humidity;
        nvs_set_i32(nvs_handle, key, value);
        
        snprintf(key, sizeof(key), "p%d_pump", i);
        value = schemes[i].gpio_pump;
        nvs_set_i32(nvs_handle, key, value);
        
        snprintf(key, sizeof(key), "p%d_water_lvl", i);
        value = schemes[i].gpio_water_level;
        nvs_set_i32(nvs_handle, key, value);
        
        snprintf(key, sizeof(key), "p%d_max_time", i);
        value = schemes[i].max_watering_time;
        nvs_set_i32(nvs_handle, key, value);
        
        snprintf(key, sizeof(key), "p%d_mode", i);
        value = static_cast<int32_t>(schemes[i].mode);
        nvs_set_i32(nvs_handle, key, value);
        
        // СОХРАНЯЕМ РАСПИСАНИЯ
        snprintf(key, sizeof(key), "p%d_sched_count", i);
        value = schemes[i].schedules.size();
        nvs_set_i32(nvs_handle, key, value);
        
        // Сохраняем каждое расписание
        for (size_t j = 0; j < schemes[i].schedules.size(); j++) {
            char sched_key[25];
            
            snprintf(sched_key, sizeof(sched_key), "p%d_s%d_hour", i, j);
            value = schemes[i].schedules[j].hour;
            nvs_set_i32(nvs_handle, sched_key, value);
            
            snprintf(sched_key, sizeof(sched_key), "p%d_s%d_min", i, j);
            value = schemes[i].schedules[j].minute;
            nvs_set_i32(nvs_handle, sched_key, value);
            
            snprintf(sched_key, sizeof(sched_key), "p%d_s%d_days", i, j);
            value = schemes[i].schedules[j].days_of_week;
            nvs_set_i32(nvs_handle, sched_key, value);
        }
    }
    
    err = nvs_commit(nvs_handle);
    nvs_close(nvs_handle);
    
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "Saved %d plant schemes with schedules to NVS", schemes.size());
        return true;
    } else {
        ESP_LOGE(TAG, "Error committing to NVS: %s", esp_err_to_name(err));
        return false;
    }
}

std::vector<PlantScheme> DeviceManager::loadPlantSchemes() {
    std::vector<PlantScheme> schemes;
    
    esp_err_t err = nvs_open(NAMESPACE_PLANT_SCHEMES_STORAGE, NVS_READONLY, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error opening NVS namespace: %s", esp_err_to_name(err));
        return schemes;
    }
    
    // Загружаем количество схем
    uint32_t count = 0;
    err = nvs_get_u32(nvs_handle, "count", &count);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "No plant schemes found in NVS");
        nvs_close(nvs_handle);
        return schemes;
    }
    
    // Загружаем каждую схему
    for (size_t i = 0; i < count; i++) {
        char key[20];
        PlantScheme scheme;
        int32_t value;
        
        snprintf(key, sizeof(key), "p%d_name", i);
        nvs_get_i32(nvs_handle, key, &value);
        scheme.plantName = value;
        
        snprintf(key, sizeof(key), "p%d_channel", i);
        nvs_get_i32(nvs_handle, key, &value);
        scheme.channel_earth_humidity_level = static_cast<adc_channel_t>(value);
        
        snprintf(key, sizeof(key), "p%d_min_hum", i);
        nvs_get_i32(nvs_handle, key, &value);
        scheme.min_earth_humidity = value;
        
        snprintf(key, sizeof(key), "p%d_pump", i);
        nvs_get_i32(nvs_handle, key, &value);
        scheme.gpio_pump = static_cast<gpio_num_t>(value);
        
        snprintf(key, sizeof(key), "p%d_water_lvl", i);
        nvs_get_i32(nvs_handle, key, &value);
        scheme.gpio_water_level = static_cast<gpio_num_t>(value);
        
        snprintf(key, sizeof(key), "p%d_max_time", i);
        nvs_get_i32(nvs_handle, key, &value);
        scheme.max_watering_time = value;
        
        snprintf(key, sizeof(key), "p%d_mode", i);
        nvs_get_i32(nvs_handle, key, &value);
        scheme.mode = static_cast<WateringMode>(value);

                // ЗАГРУЖАЕМ РАСПИСАНИЯ
        snprintf(key, sizeof(key), "p%d_sched_count", i);
        if (nvs_get_i32(nvs_handle, key, &value) == ESP_OK) {
            int sched_count = value;
            for (int j = 0; j < sched_count; j++) {
                char sched_key[25];
                WateringSchedule schedule;
                
                snprintf(sched_key, sizeof(sched_key), "p%d_s%d_hour", i, j);
                nvs_get_i32(nvs_handle, sched_key, &value);
                schedule.hour = value;
                
                snprintf(sched_key, sizeof(sched_key), "p%d_s%d_min", i, j);
                nvs_get_i32(nvs_handle, sched_key, &value);
                schedule.minute = value;
                
                snprintf(sched_key, sizeof(sched_key), "p%d_s%d_days", i, j);
                nvs_get_i32(nvs_handle, sched_key, &value);
                schedule.days_of_week = static_cast<DayOfWeek>(value);
                
                scheme.schedules.push_back(schedule);
            }
        }
        
        schemes.push_back(scheme);
    }
    
    nvs_close(nvs_handle);
    ESP_LOGI(TAG, "Loaded %d plant schemes with schedules from NVS", schemes.size());
    return schemes;
}

void DeviceManager::clearStorage() {
    esp_err_t err = nvs_open(NAMESPACE_PLANT_SCHEMES_STORAGE, NVS_READWRITE, &nvs_handle);
    if (err == ESP_OK) {
        nvs_erase_all(nvs_handle);
        nvs_commit(nvs_handle);
        nvs_close(nvs_handle);
        ESP_LOGI(TAG, "NVS storage cleared");
    }
}
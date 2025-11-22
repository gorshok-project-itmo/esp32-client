#include "DeviceManager.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_system.h"
#include "esp_mac.h"
#include <cstdio>

DeviceManager::DeviceManager() {
    generate_device_id();
    setup_default_handlers();
}

DeviceManager::~DeviceManager() {
    gpio_set_level(STATUS_LED_GPIO, 0);
}

void DeviceManager::initialize() {
    // Инициализация светодиода
    gpio_reset_pin(STATUS_LED_GPIO);
    gpio_set_direction(STATUS_LED_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_level(STATUS_LED_GPIO, 0);

        gpio_reset_pin(waterLevelPlant1);
    gpio_set_direction(waterLevelPlant1, GPIO_MODE_INPUT);
    gpio_set_level(waterLevelPlant1, 0);
    
    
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


    if(data == " 1" || data==" all")
    {
        ESP_LOGI(TAG, "I SET 1");
        gpio_set_level(PUMP_GPIO[0],1);
    }else if(data==" 2")
    {
        ESP_LOGI(TAG, "I SET 2");
        gpio_set_level(PUMP_GPIO[1],1);
    }else if(data =="INFO")
    {
        // waterLevelPlant1
    }
    else{
        ESP_LOGI(TAG, "I SET 0");
        for(int i = 0;i<PUMPSIZE;i++)
        {
            if(PUMP_GPIO[i]!=GPIO_NUM_NC)
            {
                gpio_set_level(PUMP_GPIO[i],0);
            }
        }
    }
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
    HumidityStruct answ = manager.read();
    char info[64];
    snprintf(info, sizeof(info),
            "{\"humidity\":\"%.1f\",\"temperature\":\"%.1f\"}",
            answ.humidity,
            answ.temperature);
    return info;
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
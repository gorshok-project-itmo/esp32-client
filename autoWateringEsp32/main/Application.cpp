#include "Application.h"
#include "esp_log.h"

Application::Application() {
    // настройка колбэков
    wifi_manager.set_event_callback([this](bool connected) {
        on_wifi_connected(connected);
    });
    
    connection_manager.set_connection_callback([this](bool connected) {
        on_websocket_connected(connected);
    });
}

Application::~Application() {
}

void Application::initialize() {
    ESP_LOGI(TAG, "Запуск...");
    
    device_manager.initialize();
    wifi_manager.initialize();
    connection_manager.initialize(device_manager.get_device_id());
    
    // регистрация обработчиков
    connection_manager.register_command_handler("led", [this](const std::string& cmd, const std::string& data) {
        on_server_command(cmd, data);
    });
    
    connection_manager.register_command_handler("restart", [this](const std::string& cmd, const std::string& data) {
        on_server_command(cmd, data);
    });
    
    connection_manager.register_command_handler("info", [this](const std::string& cmd, const std::string& data) {
        on_server_command(cmd, data);
    });
    
    connection_manager.register_command_handler("ping", [this](const std::string& cmd, const std::string& data) {
        on_server_command(cmd, data);
    });
    
    connection_manager.register_command_handler("welcome", [this](const std::string& cmd, const std::string& data) {
        on_server_command(cmd, data);
    });
    
    connection_manager.register_command_handler("device_info", [this](const std::string& cmd, const std::string& data) {
        on_server_command(cmd, data);
    });
    connection_manager.register_command_handler("water", [this](const std::string& cmd, const std::string& data) {
        on_server_command(cmd, data);
    });
    connection_manager.register_command_handler("humidity", [this](const std::string& cmd, const std::string& data) {
        on_server_command(cmd, data);
    });
    connection_manager.register_command_handler("addPlant", [this](const std::string& cmd, const std::string& data) {
        on_server_command(cmd,data);
    });
    connection_manager.register_command_handler("humidityPlant", [this](const std::string& cmd, const std::string& data) {
        on_server_command(cmd,data);
    });
    connection_manager.register_command_handler("addSchedules", [this](const std::string& cmd, const std::string& data) {
        on_server_command(cmd, data);
    });
    connection_manager.register_command_handler("setPlantMode", [this](const std::string& cmd, const std::string& data) {
        on_server_command(cmd, data);
    });
    connection_manager.register_command_handler("setMinEarthHumidity", [this](const std::string& cmd, const std::string& data) {
        on_server_command(cmd, data);
    });
    connection_manager.register_command_handler("setMaxWateringTime", [this](const std::string& cmd, const std::string& data) {
        on_server_command(cmd, data);
    });
    
    ESP_LOGI(TAG, "Приложение настроено");
}

void Application::run() {
    ESP_LOGI(TAG, "Запуск основного цикла...");
    
    while (true) {
        // тут периодическая проверка
        if (wifi_manager.is_connected() && connection_manager.is_websocket_connected()) {
            // можно что-то слать периодически серверу
            vTaskDelay(10000 / portTICK_PERIOD_MS); // 10 сек
        } else {
            vTaskDelay(5000 / portTICK_PERIOD_MS); // 5 сек
        }
    }
}

void Application::on_wifi_connected(bool connected) {
    if (connected) {
        ESP_LOGI(TAG, "WiFi подклюючен, запускаю WebSocket...");
        connection_manager.start_websocket(WEBSOCKET_URI);
    } else {
        ESP_LOGI(TAG, "WiFi отключен, останавливаю WebSocket...");
        connection_manager.stop_websocket();
    }
}

void Application::on_websocket_connected(bool connected) {
    if (connected) {
        ESP_LOGI(TAG, "WebSocket подключен, регистрируюсь...");
        std::string msg = connection_manager.create_command_json("register", "ESP32 connected");
        connection_manager.send_websocket_message(msg);
    } else {
        ESP_LOGI(TAG, "WebSocket отключён");
    }
}

void Application::on_server_command(const std::string& command, const std::string& data) {
    ESP_LOGI(TAG, "обработка команды сервера: %s, data: %s", command.c_str(), data.c_str());
    
    if (command == "device_info") {
        std::string info = device_manager.get_device_info();
        std::string response = connection_manager.create_command_json("device_info", info);
        connection_manager.send_websocket_message(response);
        return;
    }else if(command == "humidity")
    {
        std::string info = device_manager.get_humidity_info();
        std::string response = connection_manager.create_command_json("humidity", info);
        connection_manager.send_websocket_message(response);
        return;
    }else if(command == "addPlant")
    {
        bool isSuccess = device_manager.add_plant(data);
        std::string info = isSuccess?"true":"false";
        std::string response = connection_manager.create_command_json("addPlant", info);
        connection_manager.send_websocket_message(response);
        return;
    }else if(command == "humidityPlant")
    {
        std::string info = device_manager.get_humidity_plant_info(std::stoi(data));
        std::string response = connection_manager.create_command_json("humidityPlant", info);
        connection_manager.send_websocket_message(response);
        return;
    }else if(command == "addSchedules")
    {
        ESP_LOGI(TAG, "обработка команды сервера: %s, data: %s", command.c_str(), data.c_str());
    
        if (data.empty() || data.length() < 10) {
            ESP_LOGE(TAG, "Invalid data length");
            return;
        }
        
        size_t json_start = data.find('{');
        if (json_start == std::string::npos) {
            ESP_LOGE(TAG, "No JSON start found");
            return;
        }
        
        std::string clean_json = data.substr(json_start);
        ESP_LOGI(TAG, "Clean JSON: %s", clean_json.c_str());
        
        bool isSuccess = device_manager.parse_and_add_schedules(clean_json);
        std::string info = isSuccess ? "Schedules updated" : "Failed to update schedules";
        std::string response = connection_manager.create_command_json("addSchedules", info);
        connection_manager.send_websocket_message(response);
        return;
    }
    else if (command == "setPlantMode")
    {
        int plant_number=-1, mode=-1;

        cJSON *root = cJSON_Parse(data.c_str());
        if (root)
        {
            cJSON *plant_json = cJSON_GetObjectItem(root, "plantNumber");
            cJSON *mode_json = cJSON_GetObjectItem(root, "mode");

            if (plant_json && mode_json && cJSON_IsNumber(plant_json) && cJSON_IsNumber(mode_json))
            {
                plant_number = plant_json->valueint;
                mode = mode_json->valueint;
            }
            cJSON_Delete(root);
        }
        bool isSuccess = device_manager.setPlantMode(plant_number, (WateringMode)mode);
        std::string info = isSuccess ? "Mode updated" : "Failed to update Mode";
        std::string response = connection_manager.create_command_json("setPlantMode", info);
        connection_manager.send_websocket_message(response);
        return;
    }else if(command == "setMinEarthHumidity")
    {
        int plant_number=-1, humidity=-1;

        cJSON *root = cJSON_Parse(data.c_str());
        if (root)
        {
            cJSON *plant_json = cJSON_GetObjectItem(root, "plantNumber");
            cJSON *humidity_json = cJSON_GetObjectItem(root, "MinEarthHumidity");

            if (plant_json && humidity_json && cJSON_IsNumber(plant_json) && cJSON_IsNumber(humidity_json))
            {
                plant_number = plant_json->valueint;
                humidity = humidity_json->valueint;
            }
            cJSON_Delete(root);
        }
        bool isSuccess = device_manager.setMinEarthHumidity(plant_number, humidity);
        std::string info = isSuccess ? "Humidity updated" : "Failed to update Humidity";
        std::string response = connection_manager.create_command_json("setMinEarthHumidity", info);
        connection_manager.send_websocket_message(response);
        return;
    }else if(command == "setMaxWateringTime")
    {
        int plant_number=-1, time=-1;

        cJSON *root = cJSON_Parse(data.c_str());
        if (root)
        {
            cJSON *plant_json = cJSON_GetObjectItem(root, "plantNumber");
            cJSON *time_json = cJSON_GetObjectItem(root, "MaxWateringTime");

            if (plant_json && time_json && cJSON_IsNumber(plant_json) && cJSON_IsNumber(time_json))
            {
                plant_number = plant_json->valueint;
                time = time_json->valueint;
            }
            cJSON_Delete(root);
        }
        bool isSuccess = device_manager.setMaxWateringTime(plant_number, time);
        std::string info = isSuccess ? "MaxWateringTime updated" : "Failed to update MaxWateringTime";
        std::string response = connection_manager.create_command_json("setMaxWateringTime", info);
        connection_manager.send_websocket_message(response);
        return;
    }

    // остальные команды идут на проверку менеджеру устройства
    device_manager.handle_command(command, data);
    
    // шлём ответы на некоторые команды
    if (command == "led") {
        std::string response = connection_manager.create_command_json("led_status", 
            data == "on" ? "ON" : "OFF");
        connection_manager.send_websocket_message(response);
    } else if (command == "info") {
        std::string info = device_manager.get_device_info();
        std::string response = connection_manager.create_command_json("device_info", info);
        connection_manager.send_websocket_message(response);
    } else if (command == "welcome") {
        vTaskDelay(500 / portTICK_PERIOD_MS);
        connection_manager.send_websocket_message(
            connection_manager.create_command_json("welcome_ack", "Thanks for welcome!")
        );
    }
}
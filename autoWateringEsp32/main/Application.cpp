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
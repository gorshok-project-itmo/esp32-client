#include "Application.h"
#include "nvs_flash.h"
#include "esp_log.h"
#include "PlantManager.h"
/**
 * Тут существует система с тэгами, чтобы было понятно, откуда что пишется
 * 
 */
static const char *TAG = "XKC-Y25-V";

#define SENSOR_GPIO GPIO_NUM_15
extern "C" void app_main() {
    // Инициализация хранилища внутреннего NVS(для хранения всяких данных на внутреннюю память)
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // Создание и запуск экземпляра приложения
    Application app;
    app.initialize();
    app.run();
    
}

/*
Примеры команд
broadcast addPlant 1

broadcast addSchedules {\"plantNumber\":1,\"schedules\":[{\"hour\":06,\"minute\":55,\"days\":[\"tuesday\",\"saturday\"]}]} 

broadcast setPlantMode {\"plantNumber\":1,\"mode\":2}

broadcast setMinEarthHumidity {\"plantNumber\":1,\"MinEarthHumidity\":10}

broadcast setMaxWateringTime {\"plantNumber\":1,\"MaxWateringTime\":200}

broadcast addSchedules {\"plantNumber\":2,\"schedules\":[{\"hour\":7,\"minute\":10,\"days\":[\"sunday\",\"tuesday\"]}]}

broadcast water 2

*/
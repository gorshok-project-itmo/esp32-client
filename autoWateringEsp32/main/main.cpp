#include "Application.h"
#include "nvs_flash.h"
#include "esp_log.h"
#include "PlantManager.h"
#include "dht.h"
/**
 * Тут существует система с тэгами, чтобы было понятно, откуда что пишется
 * 
 */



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
    
    // PlantManager pm;
    // pm.adc_init();
    // while(1)
    // {
    //     pm.read();
    //     vTaskDelay(pdMS_TO_TICKS(1000)); // Read every 1 second
    // }

    
//  esp_err_t dht_read_float_data(dht_sensor_type_t sensor_type, gpio_num_t pin, float *humidity, float *temperature);
    // // Initialize the DHT sensor
    // if (dht_init(DHT_GPIO, DHT_TYPE) == ESP_OK) {
    //     printf("DHT sensor initialized successfully.\n");
    // } else {
    //     printf("Failed to initialize DHT sensor.\n");
    //     return;
    // }

    // Read temperature and humidity
    
}
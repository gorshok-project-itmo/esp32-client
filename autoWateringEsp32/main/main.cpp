#include "Application.h"
#include "nvs_flash.h"
#include "esp_log.h"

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
}
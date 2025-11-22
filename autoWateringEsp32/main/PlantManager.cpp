#include "PlantManager.h"

const char *PlantManager::TAG = "PLANT_MANAGER";

void PlantManager::adc_init()
{
    adc_oneshot_unit_init_cfg_t init_config1 = {
        .unit_id = ADC_UNIT,
        .ulp_mode = ADC_ULP_MODE_DISABLE,
    };
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&init_config1, &adc1_handle));
    ESP_LOGI(TAG, "ADC1 initialized, handle: %p", adc1_handle);

    adc_oneshot_chan_cfg_t config = {
        .atten = ADC_ATTEN,
        .bitwidth = ADC_BITWIDTH,
    };
    ESP_ERROR_CHECK(adc_oneshot_config_channel(adc1_handle, ADC_CHANNEL, &config));
    ESP_LOGI(TAG, "ADC1 Channel %d configured", ADC_CHANNEL);
}

void PlantManager::read()
{
    int adc_raw_reading;
    esp_err_t ret = adc_oneshot_read(adc1_handle, ADC_CHANNEL, &adc_raw_reading);

    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "ADC1 Channel[%d] Raw Data: %d", ADC_CHANNEL, adc_raw_reading);
    } else if (ret == ESP_ERR_TIMEOUT) {
        ESP_LOGW(TAG, "ADC Read Timeout!");
    } else {
        ESP_LOGE(TAG, "ADC Read Failed with error: %s", esp_err_to_name(ret));
    }
}
#pragma once

#include <string>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_adc/adc_oneshot.h"
#include "hal/adc_types.h"
#include "esp_log.h"

#define ADC_UNIT        ADC_UNIT_1 //ADC1. НЕ используем 2, т.к. если есть вифи, всё ломается
#define ADC_CHANNEL     ADC_CHANNEL_6 // D34 - порт
#define ADC_ATTEN       ADC_ATTEN_DB_11 // For 0-3.3V range approximately
#define ADC_BITWIDTH    ADC_BITWIDTH_DEFAULT

class PlantManager {
private:
    static const char *TAG;
    adc_oneshot_unit_handle_t adc1_handle;

public:
    void adc_init();
    void read();
};
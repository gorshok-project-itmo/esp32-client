#pragma once

#include "esp_log.h"
#include "dht.h"

/**
 * @brief Структура ответа от датчика влажности
 * 
 */
struct HumidityStruct{
    float temperature = 0.0f,   //Температура(в градусах цельсия)
    humidity = 0.0f;            //Влажность(в процентах)
};

class HumidityManager {
public:
    HumidityManager(gpio_num_t gpio_num=GPIO_NUM_4,dht_sensor_type_t type=DHT_TYPE_DHT11);
    HumidityStruct read();
private:
    gpio_num_t m_gpio_num;
    dht_sensor_type_t m_type;
};
#include "HumidityManager.h"

HumidityManager::HumidityManager(gpio_num_t gpio_num, dht_sensor_type_t type)
    : m_gpio_num(gpio_num), m_type(type)
{
}

HumidityStruct HumidityManager::read()
{
    printf("gpio %d, type %d",m_gpio_num, m_type); 
    HumidityStruct res;
    float temperature = 0.0f, humidity = 0.0f;
    if (dht_read_float_data(m_type, m_gpio_num, &humidity, &temperature) == ESP_OK)
    {
        printf("Temperature: %.1f°C, Humidity: %.1f%%\n", temperature, humidity);
        res.humidity=humidity;
        res.temperature=temperature;
    }
    else
    {
        printf("Failed to read data from DHT sensor.\n");
    }
    return res;
}
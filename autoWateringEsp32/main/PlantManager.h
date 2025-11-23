#pragma once

#include <string>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "esp_adc/adc_oneshot.h"
#include "hal/adc_types.h"
#include "esp_log.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include <vector>
#include "esp_sntp.h"
#include "time.h"

#define ADC_UNIT        ADC_UNIT_1
#define ADC_ATTEN       ADC_ATTEN_DB_11
#define ADC_BITWIDTH    ADC_BITWIDTH_DEFAULT

#define WET_VALUE 3767
#define DRY_VALUE 4095

enum class WateringMode {
    MANUAL = 0,
    SCHEDULE = 1,
    HUMIDITY = 2,
    MIXED = 3
};

enum DayOfWeek {
    MONDAY    = (1 << 0),
    TUESDAY   = (1 << 1),
    WEDNESDAY = (1 << 2),
    THURSDAY  = (1 << 3),
    FRIDAY    = (1 << 4),
    SATURDAY  = (1 << 5),
    SUNDAY    = (1 << 6),
    EVERYDAY  = (MONDAY | TUESDAY | WEDNESDAY | THURSDAY | FRIDAY | SATURDAY | SUNDAY)
};

struct WateringSchedule {
    int hour;
    int minute;
    DayOfWeek days_of_week;
};

struct PlantScheme {
    int plantName = 0;
    adc_channel_t channel_earth_humidity_level = ADC_CHANNEL_6;
    int min_earth_humidity = 0;
    gpio_num_t gpio_pump = GPIO_NUM_NC;
    gpio_num_t gpio_water_level = GPIO_NUM_15;
    int max_watering_time = 10;
    WateringMode mode = WateringMode::MANUAL;
    std::vector<WateringSchedule> schedules;
};

class PlantManager {
private:
    static const char *TAG;
    
    adc_oneshot_unit_handle_t *adc1_handle;
    esp_timer_handle_t pump_timer = nullptr;
    esp_timer_handle_t check_timer = nullptr;
    
    gpio_num_t m_water_level_gpio = GPIO_NUM_15;
    gpio_num_t m_gpio_pump = GPIO_NUM_NC;
    adc_channel_t m_channel_earth_humidity_level = ADC_CHANNEL_6;
    int m_min_earth_humidity = 0;
    int m_max_watering_time = 10;
    int m_plantName = 0;
    WateringMode m_mode = WateringMode::MANUAL;
    std::vector<WateringSchedule> m_schedules;
    time_t m_last_watered = 0;
    bool is_pump_running = false;

    void init();
    void earthHumidityInit();
    void checkAutoWatering();
    bool isScheduledTime();
    DayOfWeek convertToDayFlag(int day_of_week);
    
    static void pump_timer_callback(void* arg);
    static void check_timer_callback(void* arg);

public:
    PlantManager(PlantScheme plScheme,adc_oneshot_unit_handle_t* handle);
    ~PlantManager();

    int getEarthHumidity();
    bool isWaterLevelEnough();
    int tryWater();
    void stopWatering();
    int getPlantNumber() { return m_plantName; }

    void setMode(WateringMode mode);
    void setMinEarthHumidity(int humidity);
    void setMaxWateringTime(int timeSecs);
    WateringMode getMode();
    void addSchedule(const WateringSchedule& schedule);
    void clearSchedules();
    std::vector<WateringSchedule> getSchedules();
};
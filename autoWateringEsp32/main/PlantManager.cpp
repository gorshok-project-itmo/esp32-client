#include "PlantManager.h"

const char *PlantManager::TAG = "PLANT_MANAGER";

PlantManager::PlantManager(PlantScheme plScheme,adc_oneshot_unit_handle_t* handle) {
    adc1_handle=handle;
    // Базовые настройки
    m_water_level_gpio = plScheme.gpio_water_level;
    m_channel_earth_humidity_level = plScheme.channel_earth_humidity_level;
    m_min_earth_humidity = plScheme.min_earth_humidity;
    m_gpio_pump = plScheme.gpio_pump;
    m_max_watering_time = plScheme.max_watering_time;
    m_plantName = plScheme.plantName;

    // Защищенные настройки
    // if (takeMutex()) {
        m_mode = plScheme.mode;
        m_schedules = plScheme.schedules;
    //     giveMutex();
    // }

    ESP_LOGI(TAG, "=== PlantManager %d ===", m_plantName);
    ESP_LOGI(TAG, "Pump GPIO: %d, Mode: %d", m_gpio_pump, (int)m_mode);
    ESP_LOGI(TAG, "Schedules: %d", m_schedules.size());

    init();
    earthHumidityInit();

    // Pump timer
    if (m_gpio_pump != GPIO_NUM_NC) {
        esp_timer_create_args_t timer_args = {
            .callback = &PlantManager::pump_timer_callback,
            .arg = this,
            .name = "pump_timer"
        };
        if (esp_timer_create(&timer_args, &pump_timer) != ESP_OK) {
            ESP_LOGE(TAG, "Failed to create pump_timer");
        }
    }

    esp_timer_create_args_t check_timer_args = {
        .callback = &PlantManager::check_timer_callback,
        .arg = this,
        .name = "check_timer"
    };

    if (esp_timer_create(&check_timer_args, &check_timer) == ESP_OK) {
        ESP_LOGI(TAG, "Check timer created successfully: %p", check_timer);
        esp_err_t start_result = esp_timer_start_periodic(check_timer, 60 * 1000000); // 60 секунд
        if (start_result == ESP_OK) {
            ESP_LOGI(TAG, "Check timer STARTED with 10 second interval");
        } else {
            ESP_LOGE(TAG, "Check timer FAILED to start: %s", esp_err_to_name(start_result));
            esp_timer_delete(check_timer);
            check_timer = nullptr;
        }
    } else {
        ESP_LOGE(TAG, "Failed to create check_timer");
    }
    ESP_LOGI(TAG, "everything initied: %d", m_schedules.size());
}

PlantManager::~PlantManager() {
    ESP_LOGI(TAG, "Destructor PlantManager %d", m_plantName);

    if (check_timer) {
        esp_timer_stop(check_timer);
        esp_timer_delete(check_timer);
    }
    if (pump_timer) {
        esp_timer_stop(pump_timer);
        esp_timer_delete(pump_timer);
    }
    if (m_gpio_pump != GPIO_NUM_NC && is_pump_running) {
        gpio_set_level(m_gpio_pump, 0);
    }
}

void PlantManager::setMinEarthHumidity(int humidity)
{
    m_min_earth_humidity = humidity;
    ESP_LOGI(TAG, "Humidity set to %d", (int)humidity);
}

void PlantManager::setMaxWateringTime(int timeSecs)
{
    m_max_watering_time=timeSecs;
}

void PlantManager::init() {
    gpio_set_direction(m_water_level_gpio, GPIO_MODE_INPUT);
    gpio_pullup_en(m_water_level_gpio);

    if (m_gpio_pump != GPIO_NUM_NC) {
        gpio_reset_pin(m_gpio_pump);
        gpio_set_direction(m_gpio_pump, GPIO_MODE_OUTPUT);
        gpio_set_level(m_gpio_pump, 0);
    }
}

void PlantManager::earthHumidityInit() {
    adc_oneshot_chan_cfg_t config = {
        .atten = ADC_ATTEN,
        .bitwidth = ADC_BITWIDTH,
    };
    ESP_ERROR_CHECK(adc_oneshot_config_channel(*adc1_handle, m_channel_earth_humidity_level, &config));
}

DayOfWeek PlantManager::convertToDayFlag(int day_of_week) {
    switch(day_of_week) {
        case 0: return SUNDAY;
        case 1: return MONDAY;
        case 2: return TUESDAY;
        case 3: return WEDNESDAY;
        case 4: return THURSDAY;
        case 5: return FRIDAY;
        case 6: return SATURDAY;
        default: return MONDAY;
    }
}

bool PlantManager::isScheduledTime() {
    if (m_schedules.empty()) {
        return false;
    }

    // Получаем текущее время
    time_t now;
    time(&now);

    // Используем локальную структуру tm (локализация системного времени)
    struct tm timeinfo;
    localtime_r(&now, &timeinfo); // IMPORTANT: ensure SNTP synced!

    int current_day = timeinfo.tm_wday;   // 0..6 (Sun..Sat)
    int current_hour = timeinfo.tm_hour;
    int current_minute = timeinfo.tm_min;

    DayOfWeek current_day_flag = convertToDayFlag(current_day);

    ESP_LOGI(TAG, "isScheduledTime: now=%ld day=%d %02d:%02d flag=0x%02X", (long)now, current_day, current_hour, current_minute, (int)current_day_flag);

    for (const auto& schedule : m_schedules) {
        bool day_matches = (schedule.days_of_week & current_day_flag) != 0;
        if (!day_matches) {
            ESP_LOGD(TAG, "Schedule %02d:%02d days=0x%02X - day not match", schedule.hour, schedule.minute, (int)schedule.days_of_week);
            continue;
        }

        // Построим tm структуру для ПЛАНИРОВАННОГО времени в ТЕКУЩИЙ ДЕНЬ
        struct tm sched_tm = timeinfo; // копируем текущую дату (год/месяц/день)
        sched_tm.tm_hour = schedule.hour;
        sched_tm.tm_min  = schedule.minute;
        sched_tm.tm_sec  = 0;

        time_t sched_time = mktime(&sched_tm);
        if (sched_time == (time_t)-1) {
            ESP_LOGW(TAG, "isScheduledTime: mktime failed for schedule %02d:%02d", schedule.hour, schedule.minute);
            continue;
        }

        // Window: от scheduled_time (секунда 0) до scheduled_time + 59 секунд
        const time_t WINDOW = 59; // секунд
        if (now >= sched_time && now <= sched_time + WINDOW) {
            // Проверяем последний полив — больше часа?
            if (now - m_last_watered > 3600) {
                ESP_LOGI(TAG, "isScheduledTime: schedule matched (sched=%ld now=%ld), last_watered=%ld", (long)sched_time, (long)now, (long)m_last_watered);
                return true;
            } else {
                ESP_LOGI(TAG, "isScheduledTime: schedule time matched but recently watered (%ld seconds ago)", (long)(now - m_last_watered));
            }
        } else {
            ESP_LOGD(TAG, "isScheduledTime: schedule %02d:%02d not in window (sched=%ld now=%ld)", schedule.hour, schedule.minute, (long)sched_time, (long)now);
        }
    }

    return false;
}

void PlantManager::checkAutoWatering() {
    ESP_LOGI(TAG,"mode %d",(int)m_mode);
    ESP_LOGI(TAG,"isScheduledTime: %d",(int)isScheduledTime());
     if (m_mode == WateringMode::MANUAL) return;
    
    bool should_water = false;
    
    if (m_mode == WateringMode::SCHEDULE || m_mode == WateringMode::MIXED) {
        should_water = isScheduledTime();
    }
    
    if (m_mode == WateringMode::HUMIDITY || m_mode == WateringMode::MIXED) {
        int humidity = getEarthHumidity();
        if (humidity >= 0 && humidity < m_min_earth_humidity) {
            should_water = true;
        }
    }
    
    if (should_water) {
        int result = tryWater();
        ESP_LOGI(TAG,"try Water res %d",result);
        if (result == 0) {
            m_last_watered = time(nullptr);
        }
    }
}

void PlantManager::check_timer_callback(void* arg) {
    ESP_LOGI(TAG,"PlantManager STARTING");
    if (!arg) return;
    PlantManager* manager = static_cast<PlantManager*>(arg);
    manager->checkAutoWatering();
}

int PlantManager::getEarthHumidity() {
    int adc_raw_reading = -1;
    esp_err_t ret = adc_oneshot_read(*adc1_handle, m_channel_earth_humidity_level, &adc_raw_reading);

    if (ret == ESP_OK) {
        ESP_LOGI(TAG,"humidity %d",adc_raw_reading);
        // return adc_raw_reading;
        float humidity_float = 100.0f * (1.0f - (float)(adc_raw_reading - WET_VALUE) / (DRY_VALUE - WET_VALUE));
        int humidity = (int)(humidity_float + 0.5f);
        ESP_LOGI(TAG,"humidity in percentage %d",humidity);
        if (humidity < 0) humidity = 0;
        if (humidity > 100) humidity = 100;
        ESP_LOGI(TAG,"humidity res %d",humidity);
        return humidity;
    }
    return -1;
}

bool PlantManager::isWaterLevelEnough() {
    return gpio_get_level(m_water_level_gpio);
}

int PlantManager::tryWater() {
    int curHumidity=getEarthHumidity();
    ESP_LOGI(TAG,"I try water %d",curHumidity);
    if (!isWaterLevelEnough()) return -1;
    if(m_mode==WateringMode::HUMIDITY||m_mode==WateringMode::MIXED){
        if (curHumidity > m_min_earth_humidity || curHumidity == -1) return -2;
    }
    if (m_gpio_pump == GPIO_NUM_NC) return -3;
    if (is_pump_running) return -4;

    gpio_set_level(m_gpio_pump, 1);
    is_pump_running = true;
    ESP_LOGI(TAG,"I try water");
    if (pump_timer) {
        ESP_LOGI(TAG,"I start timer for %d",m_max_watering_time);
        esp_timer_start_once(pump_timer, m_max_watering_time * 1000000);
    }
    return 0;
}

void PlantManager::stopWatering() {
    if (is_pump_running && m_gpio_pump != GPIO_NUM_NC) {
        if (pump_timer) esp_timer_stop(pump_timer);
        gpio_set_level(m_gpio_pump, 0);
        is_pump_running = false;
    }
}

void PlantManager::pump_timer_callback(void* arg) {
    ESP_LOGI(TAG,"PUMP STARTING");
    if (!arg) return;
    PlantManager* manager = static_cast<PlantManager*>(arg);
    ESP_LOGI(TAG, "i set pump 0, GPIO %d",manager->m_gpio_pump);
    gpio_set_level(manager->m_gpio_pump, 0);
    manager->is_pump_running = false;
    manager->stopWatering();
    ESP_LOGI(TAG, "i set pump %d",(int)manager->is_pump_running);
}

void PlantManager::setMode(WateringMode mode) {
    m_mode = mode;
    ESP_LOGI(TAG, "Mode set to %d", (int)mode);
}

WateringMode PlantManager::getMode() {
    return m_mode;
}

void PlantManager::addSchedule(const WateringSchedule& schedule) {
    ESP_LOGI(TAG, "Adding schedule directly");
    m_schedules.push_back(schedule);
    ESP_LOGI(TAG, "Schedule added, total: %d", m_schedules.size());
}

void PlantManager::clearSchedules() {
    ESP_LOGI(TAG, "Clearing schedules directly");
    m_schedules.clear();
    ESP_LOGI(TAG, "Schedules cleared");
}

std::vector<WateringSchedule> PlantManager::getSchedules() {
    return m_schedules;
}
file(GLOB HEADERS "*.h")
file(GLOB SOURCES "*.cpp")

set(IDF_COMPONENT_REQUIRES ${IDF_COMPONENT_REQUIRES} esp_adc nvs_flash esp_wifi esp_netif lwip esp_http_server driver esp_http_client esp_websocket_client json)

idf_component_register(SRCS ${HEADERS} ${SOURCES}
                       PRIV_REQUIRES spi_flash 
                       REQUIRES ${IDF_COMPONENT_REQUIRES}
                       INCLUDE_DIRS "")

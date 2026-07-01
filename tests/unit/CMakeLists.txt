cmake_minimum_required(VERSION 3.16)

set(DOMAIN_DIR ${CMAKE_SOURCE_DIR}/components/domain)
set(PROTOCOL_DIR ${CMAKE_SOURCE_DIR}/components/protocol)
set(DRIVERS_DIR ${CMAKE_SOURCE_DIR}/components/drivers)
set(PLATFORM_DIR ${CMAKE_SOURCE_DIR}/components/platform/ra08h)

add_library(test_support STATIC
    ${DRIVERS_DIR}/board_gpio.c
    ${PLATFORM_DIR}/platform_tick.c
)
target_include_directories(test_support PUBLIC
    ${DRIVERS_DIR}
    ${PLATFORM_DIR}
    ${DOMAIN_DIR}
)
target_compile_definitions(test_support PUBLIC DP_LUMEN_PLATFORM_STUB=1)

function(add_domain_test name source)
    add_executable(${name} ${source})
    target_include_directories(${name} PRIVATE ${DOMAIN_DIR} ${DRIVERS_DIR})
    target_compile_definitions(${name} PRIVATE DP_LUMEN_PLATFORM_STUB=1)
    add_test(NAME ${name} COMMAND ${name})
endfunction()

add_domain_test(test_battery_band test_battery_band.c)
target_sources(test_battery_band PRIVATE ${DOMAIN_DIR}/battery_band.c)

add_domain_test(test_button_policy test_button_policy.c)
target_sources(test_button_policy PRIVATE ${DOMAIN_DIR}/button_policy.c)

add_executable(test_board_adc_mains_filter test_board_adc_mains_filter.c
    ${DRIVERS_DIR}/board_adc.c
)
target_link_libraries(test_board_adc_mains_filter PRIVATE test_support)
target_include_directories(test_board_adc_mains_filter PRIVATE ${DRIVERS_DIR} ${PLATFORM_DIR})
target_compile_definitions(test_board_adc_mains_filter PRIVATE DP_LUMEN_PLATFORM_STUB=1)
add_test(NAME test_board_adc_mains_filter COMMAND test_board_adc_mains_filter)

add_executable(test_board_adc_battery_outlier test_board_adc_battery_outlier.c
    ${DRIVERS_DIR}/board_adc.c
)
target_link_libraries(test_board_adc_battery_outlier PRIVATE test_support)
target_include_directories(test_board_adc_battery_outlier PRIVATE ${DRIVERS_DIR} ${PLATFORM_DIR})
target_compile_definitions(test_board_adc_battery_outlier PRIVATE DP_LUMEN_PLATFORM_STUB=1)
add_test(NAME test_board_adc_battery_outlier COMMAND test_board_adc_battery_outlier)

add_executable(test_luminaire_sm test_luminaire_sm.c
    ${DOMAIN_DIR}/luminaire_sm.c
    ${DOMAIN_DIR}/battery_band.c
    ${DOMAIN_DIR}/button_policy.c
)
target_link_libraries(test_luminaire_sm PRIVATE test_support)
target_include_directories(test_luminaire_sm PRIVATE ${DOMAIN_DIR} ${DRIVERS_DIR} ${PLATFORM_DIR})
target_compile_definitions(test_luminaire_sm PRIVATE DP_LUMEN_PLATFORM_STUB=1)
add_test(NAME test_luminaire_sm COMMAND test_luminaire_sm)

add_executable(test_battery_discharge_monitor test_battery_discharge_monitor.c
    ${DOMAIN_DIR}/battery_discharge_monitor.c
)
target_include_directories(test_battery_discharge_monitor PRIVATE ${DOMAIN_DIR})
target_compile_definitions(test_battery_discharge_monitor PRIVATE DP_LUMEN_PLATFORM_STUB=1)
add_test(NAME test_battery_discharge_monitor COMMAND test_battery_discharge_monitor)

add_executable(test_telemetry_codec test_telemetry_codec.c
    ${PROTOCOL_DIR}/telemetry_codec.c
    ${DOMAIN_DIR}/telemetry.c
    ${DOMAIN_DIR}/battery_band.c
)
target_include_directories(test_telemetry_codec PRIVATE ${PROTOCOL_DIR} ${DOMAIN_DIR})
target_compile_definitions(test_telemetry_codec PRIVATE DP_LUMEN_PLATFORM_STUB=1)
add_test(NAME test_telemetry_codec COMMAND test_telemetry_codec)

add_executable(test_lora_radio_busy test_lora_radio_busy.c
    ${CMAKE_SOURCE_DIR}/components/connectivity/lora_radio.c
    ${PLATFORM_DIR}/platform_tick.c
)
target_include_directories(test_lora_radio_busy PRIVATE
    ${CMAKE_SOURCE_DIR}/components/connectivity
    ${PLATFORM_DIR}
)
target_compile_definitions(test_lora_radio_busy PRIVATE DP_LUMEN_PLATFORM_STUB=1)
add_test(NAME test_lora_radio_busy COMMAND test_lora_radio_busy)

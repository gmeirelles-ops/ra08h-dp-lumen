add_library(dp_diag STATIC uart_diag.c loop_diag.c diag_trace.c battery_profile_log.c)
target_include_directories(dp_diag PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(dp_diag PUBLIC dp_domain dp_platform dp_drivers)

idf_component_register(
SRCS
    "adc.c"
    "i2c_bitaxe.c"
    "main.c"
    "log_buffer.c"
    "nvs_config.c"
    "display.c"
    "display_heartbeat.c"
    "display_oled.c"
    "display_st7789.c"
    "screen.c"
    "input.c"
    "ota_security.c"
    "filesystem.c"
    "system.c"
    "pool.c"
    "firmware_checksum.c"
    "lv_font_portfolio-6x8.c"
    "logo.c"
    "images/generated/bitaxe_background.c"
    "images/generated/bitaxe_logo_large.c"
    "images/fonts/ui_font_DigitalNumbers16.c"
    "images/fonts/ui_font_DigitalNumbers28.c"
    "images/fonts/ui_font_OpenSansBold13.c"
    "images/fonts/ui_font_OpenSansBold14.c"
    "images/fonts/ui_font_AngelWish40.c"
    "./bap/bap.c"
    "./bap/bap_protocol.c"
    "./bap/bap_uart.c"
    "./bap/bap_handlers.c"
    "./bap/bap_subscription.c"
    "device_pins.c"
    "device_config.c"
    "setup_ble.c"
    "task_monitor.c"
    "./http_server/http_server.c"
    "./http_server/http_auth.c"
    "./http_server/websocket.c"
    "./http_server/websocket_log.c"
    "./http_server/websocket_api.c"
    "./http_server/system_api_json.c"
    "./http_server/theme_api.c"
    "./http_server/ota_api.c"
    "./http_server/axe-os/api/system/asic_settings.c"
    "./self_test/self_test.c"
    "./bwg/bwg_boot_guard.c"
    "./bwg/bwg_cooling.c"
    "./bwg/bwg_core_dump.c"
    "./bwg/bwg_evidence.c"
    "./bwg/bwg_local_guard.c"
    "./bwg/bwg_gate.c"
    "./bwg/bwg_gate_budget.c"
    "./bwg/bwg_gate_ops.c"
    "./bwg/bwg_link_report.c"
    "./bwg/bwg_mark_valid.c"
    "./bwg/bwg_mining.c"
    "./bwg/bwg_onboarding_gate.c"
    "./bwg/bwg_unsafe_detail.c"
    "./bwg/bwg_owner_watchdog.c"
    "./bwg/bwg_panic_cutoff.c"
    "./bwg/bwg_preparation.c"
    "./bwg/bwg_settings_digest.c"
    "./bwg/bwg_store.c"
    "./bwg/bwg_stop.c"
    "./bwg/bwg_relay.c"
    "./bwg/bwg_telemetry_cadence.c"
    "./bwg/bwg_v2_gate.c"
    "./bwg/bwg_noise_gate.c"
    "./tasks/stratum_task.c"
    "./tasks/stratum_v1_client.c"
    "./tasks/stratum_v2_client.c"
    "./tasks/create_jobs_task.c"
    "./tasks/asic_result_task.c"
    "./tasks/power_management_task.c"
    "./tasks/statistics_task.c"
    "./tasks/scoreboard.c"
    "./tasks/hashrate_monitor_task.c"
    "./tasks/fan_controller_task.c"
    "./thermal/EMC2101.c"
    "./thermal/EMC2103.c"
    "./thermal/EMC2302.c"
    "./thermal/TMP1075.c"
    "./thermal/thermal.c"
    "./thermal/PID.c"
    "./power/TPS546.c"
    "./power/DS4432U.c"
    "./power/INA260.c"
    "./power/power.c"
    "./power/vcore.c"
    "./power/asic_reset.c"
    "./power/asic_init.c"
    "${CMAKE_CURRENT_BINARY_DIR}/embedded_web_ui.c"

INCLUDE_DIRS
    "."
    "tasks"
    "http_server"
    "http_server/axe-os/api/system"
    "self_test"
    "bap"
    "thermal"
    "power"
    "bwg"
    "${CMAKE_CURRENT_BINARY_DIR}"

REQUIRES
    "asic"
    "bwg_worker"
    "connect"
    "dns_server"
    "mining_job"
    "stratum"
    "stratum_v2"
    "yyjson"

PRIV_REQUIRES
    "app_update"
    "esp_adc"
    "esp_app_format"
    "bootloader_support"
    "esp_driver_gpio"
    "esp_event"
    "esp_http_server"
    "esp_lcd"
    "esp_netif"
    "esp_partition"
    "esp_psram"
    "esp_timer"
    "esp_wifi"
    "mbedtls"
    "nvs_flash"
    "spiffs"
    "vfs"
    "esp_driver_i2c"
    "esp_driver_uart"
    "esp_driver_usb_serial_jtag"
    "tcp_transport"
    "esp_mm"
    "bt"

EMBED_FILES "http_server/recovery_page.html"
)

# Pin the only relay an idle USB pairing may opt into. The default image has no relay.
if(BWG_RELAY_HOST)
    if(NOT DEFINED ENV{BWG_TRUST_DIR} OR "$ENV{BWG_TRUST_DIR}" STREQUAL "")
        message(FATAL_ERROR "Monitoring requires a provisioned Gate image")
    endif()
    string(LENGTH "${BWG_RELAY_HOST}" relay_host_length)
    if(relay_host_length GREATER 253 OR NOT BWG_RELAY_HOST MATCHES "^[a-z0-9.-]+[.][a-z0-9-]*[a-z][a-z0-9-]*$")
        message(FATAL_ERROR "BWG_RELAY_HOST must be a lowercase DNS hostname")
    endif()
    string(REPLACE "." ";" relay_labels "${BWG_RELAY_HOST}")
    foreach(label IN LISTS relay_labels)
        string(LENGTH "${label}" label_length)
        if(label_length GREATER 63 OR NOT label MATCHES "^[a-z0-9]([a-z0-9-]*[a-z0-9])?$")
            message(FATAL_ERROR "Invalid label in BWG_RELAY_HOST")
        endif()
    endforeach()
    target_compile_definitions(${COMPONENT_LIB} PRIVATE "BWG_RELAY_HOST=\"${BWG_RELAY_HOST}\"")
endif()

idf_build_set_property(COMPILE_OPTIONS "-DLV_CONF_INCLUDE_SIMPLE=1" APPEND)

# The Gate's fatal path: main/bwg/bwg_panic_cutoff.c and main/bwg/bwg_core_dump.c.
target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=esp_panic_handler")
if(CONFIG_ESP_COREDUMP_ENABLE_TO_FLASH)
    foreach(symbol esp_core_dump_write_elf esp_core_dump_write_init esp_core_dump_write_prepare esp_core_dump_write_start esp_core_dump_write_end)
        target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=${symbol}")
    endforeach()
endif()
idf_build_set_property(COMPILE_OPTIONS "-DLV_CONF_PATH=\"${CMAKE_SOURCE_DIR}/main/lv_conf.h\"" APPEND)

set(WEB_SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/http_server/axe-os")

if("$ENV{GITHUB_ACTIONS}" STREQUAL "true")
    message(STATUS "Running on GitHub Actions. Web ui will be prebuilt.")

    add_custom_command(
        OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/embedded_web_ui.c" "${CMAKE_CURRENT_BINARY_DIR}/embedded_web_ui.h"
        COMMAND ${PYTHON} "${CMAKE_SOURCE_DIR}/tools/embed_web_ui.py"
                "${WEB_SRC_DIR}/dist/axe-os"
                "${CMAKE_CURRENT_BINARY_DIR}/embedded_web_ui.c"
                "${CMAKE_CURRENT_BINARY_DIR}/embedded_web_ui.h"
        DEPENDS "${CMAKE_SOURCE_DIR}/tools/embed_web_ui.py"
        COMMENT "Generating embedded Web UI source files (CI)"
        VERBATIM
    )

    # Make the binary compile depend on the generated source file in CI
    add_custom_target(web_ui_gen DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/embedded_web_ui.c")
    add_dependencies(${COMPONENT_LIB} web_ui_gen)


else()
    find_program(NPM_EXECUTABLE npm)
    if(NOT NPM_EXECUTABLE AND NOT EXISTS ${WEB_SRC_DIR}/dist)
        message(FATAL_ERROR "npm is not found! Please install it to proceed.")
    endif()

    # Install exactly the lockfile's packages, only when it or package.json changes. npm writes
    # node_modules/.package-lock.json on every install, so it marks the install as done.
    set(NPM_INSTALL_STAMP "${WEB_SRC_DIR}/node_modules/.package-lock.json")
    add_custom_command(
        OUTPUT ${NPM_INSTALL_STAMP}
        COMMAND ${NPM_EXECUTABLE} ci
        WORKING_DIRECTORY ${WEB_SRC_DIR}
        DEPENDS "${WEB_SRC_DIR}/package.json" "${WEB_SRC_DIR}/package-lock.json"
        COMMENT "Installing Web UI dependencies (package-lock.json changed)"
        VERBATIM
        USES_TERMINAL
    )

    # OpenAPI generation - only when openapi.yaml changes
    set(OPENAPI_SPEC "${CMAKE_CURRENT_SOURCE_DIR}/http_server/openapi.yaml")
    set(OPENAPI_STAMP "${CMAKE_BINARY_DIR}/openapi_generate.stamp")

    add_custom_command(
        OUTPUT ${OPENAPI_STAMP}
        COMMAND ${NPM_EXECUTABLE} run generate:api
        COMMAND ${CMAKE_COMMAND} -E touch ${OPENAPI_STAMP}
        WORKING_DIRECTORY ${WEB_SRC_DIR}
        DEPENDS ${OPENAPI_SPEC} ${NPM_INSTALL_STAMP}
        COMMENT "Generating API client from OpenAPI spec (openapi.yaml changed)"
        VERBATIM
        USES_TERMINAL
    )

    # Collect all frontend source files to track dependencies (excluding auto-generated code)
    file(GLOB_RECURSE WEB_UI_SOURCES
        "${WEB_SRC_DIR}/src/*.*"
    )
    list(FILTER WEB_UI_SOURCES EXCLUDE REGEX "/generated/")

    # Also track build configuration files
    list(APPEND WEB_UI_SOURCES
        "${WEB_SRC_DIR}/package.json"
        "${WEB_SRC_DIR}/package-lock.json"
        "${WEB_SRC_DIR}/angular.json"
        "${WEB_SRC_DIR}/tsconfig.json"
        "${WEB_SRC_DIR}/tsconfig.app.json"
    )

    # Use a stamp file to track when the build was last done
    set(WEB_UI_STAMP "${CMAKE_BINARY_DIR}/web_ui_build.stamp")
    # Track index.html.gz which is generated as part of the build
    set(WEB_UI_OUTPUT "${WEB_SRC_DIR}/dist/axe-os/index.html.gz")

    # Custom command that only runs when source files change
    add_custom_command(
        OUTPUT ${WEB_UI_STAMP} ${WEB_UI_OUTPUT}
        COMMAND ${NPM_EXECUTABLE} run build:no-api-gen
        COMMAND ${CMAKE_COMMAND} -E touch ${WEB_UI_STAMP}
        WORKING_DIRECTORY ${WEB_SRC_DIR}
        DEPENDS ${WEB_UI_SOURCES} ${OPENAPI_STAMP} ${NPM_INSTALL_STAMP}
        COMMENT "Building Web UI (source files changed)"
        VERBATIM
        USES_TERMINAL
    )

    # Create a target for the web UI build
    add_custom_target(web_ui_dist ALL
        DEPENDS ${WEB_UI_STAMP} ${OPENAPI_STAMP}
    )

    add_dependencies(${COMPONENT_LIB} web_ui_dist)

    # Generate embedded C files from the build output directory
    add_custom_command(
        OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/embedded_web_ui.c" "${CMAKE_CURRENT_BINARY_DIR}/embedded_web_ui.h"
        COMMAND ${PYTHON} "${CMAKE_SOURCE_DIR}/tools/embed_web_ui.py"
                "${WEB_SRC_DIR}/dist/axe-os"
                "${CMAKE_CURRENT_BINARY_DIR}/embedded_web_ui.c"
                "${CMAKE_CURRENT_BINARY_DIR}/embedded_web_ui.h"
        DEPENDS ${WEB_UI_STAMP} "${CMAKE_SOURCE_DIR}/tools/embed_web_ui.py"
        COMMENT "Generating embedded Web UI source files"
        VERBATIM
    )

    # In local build, make the component depend on the generated file too
    add_custom_target(web_ui_gen DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/embedded_web_ui.c")
    add_dependencies(${COMPONENT_LIB} web_ui_gen)


endif()

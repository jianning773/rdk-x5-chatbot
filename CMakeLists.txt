##
# @file CMakeLists.txt
# @brief
#/

# APP_PATH
set(APP_PATH ${CMAKE_CURRENT_LIST_DIR})

# APP_NAME
get_filename_component(APP_NAME ${APP_PATH} NAME)

if (CONFIG_LVGL_PC_SIMULATOR STREQUAL "y")
########################################
# Simulator mode: display only
########################################
add_library(${EXAMPLE_LIB})

target_compile_definitions(${EXAMPLE_LIB}
    PRIVATE
        LVGL_PC_SIMULATOR
        ENABLE_CHAT_DISPLAY2=1
)

target_include_directories(${EXAMPLE_LIB}
    PRIVATE
        ${APP_PATH}/include
)

########################################
# Generate language config header
########################################
add_subdirectory(${APP_PATH}/src/display2 ${CMAKE_BINARY_DIR}/app_display2)


else()
########################################
# Embedded mode: full build (original)
########################################

# APP_SRCS
aux_source_directory(${APP_PATH}/src APP_SRCS)

# CES demo UI (not covered by aux_source_directory, which is not recursive)
file(GLOB CES_UI_SRCS ${APP_PATH}/src/ces_ui/*.c ${APP_PATH}/src/ces_ui/fonts/*.c)
list(APPEND APP_SRCS ${CES_UI_SRCS})

set(APP_INC ${APP_PATH}/include ${APP_PATH}/src/ces_ui ${APP_PATH}/src/x5)
list(APPEND APP_SRCS
    ${APP_PATH}/src/x5/x5_hardware.c
    ${APP_PATH}/src/x5/tdd_button_keyboard.c
    ${APP_PATH}/src/x5/tdd_disp_sdl.c
)
include(${APP_PATH}/cmake/x5_linux.cmake)

# Headers and macros for the CES demo UI
set(APP_DEFINES)
if (CONFIG_ENABLE_SDL_DISPLAY STREQUAL "y")
    set(APP_DEFINES ${APP_DEFINES} CES_SDL_DISPLAY=1)
    set(APP_INC ${APP_INC} ${X5_DRIVERS}/tkl_display/libs/${PLATFORM_CHIP}/SDL2/include/SDL2)
endif()

########################################
# Target Configure
########################################
add_library(${EXAMPLE_LIB})

target_sources(${EXAMPLE_LIB}
    PRIVATE
        ${APP_SRCS}
    )

target_include_directories(${EXAMPLE_LIB}
    PRIVATE
        ${APP_INC}
    )

target_compile_definitions(${EXAMPLE_LIB}
    PRIVATE
        ${APP_DEFINES}
    )

########################################
# Add subdirectory
########################################

if (CONFIG_ENABLE_BATTERY STREQUAL "y")
    add_subdirectory(${APP_PATH}/src/battery ${CMAKE_BINARY_DIR}/app_battery)
endif()


endif()

# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.2.0)
set(toolchainVersion 14_2_Rel1)
set(picotoolVersion 2.2.0-a4)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================

set(PICO_BOARD pico2 CACHE STRING "Board type")

cmake_minimum_required(VERSION 3.12)
include(pico_sdk_import.cmake)

project(pico_micro_ros_example C CXX ASM)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

# --- 1. DÉCLARATION DES SOURCES PIMORONI ---
# On récupère tous les fichiers .cpp et .c du dossier pimoroni_lib
file(GLOB_RECURSE PIMORONI_SOURCES 
    "pimoroni_lib/*.cpp"
    "pimoroni_lib/*.c"
)

# --- 2. DÉCLARATION DE L'EXÉCUTABLE ---
add_executable(pico_micro_ros_example
    src/main.cpp
    src/pico_usb_transport.c
    ${PIMORONI_SOURCES}
    # Ajoute ici tes autres fichiers .c si actions.c, periph.c existent encore
)

# --- 3. GÉNÉRATION PIO ---
pico_generate_pio_header(pico_micro_ros_example ${CMAKE_CURRENT_LIST_DIR}/uart_tx.pio)
pico_generate_pio_header(pico_micro_ros_example ${CMAKE_CURRENT_LIST_DIR}/uart_rx.pio)
# Ajout des PIO spécifiques à Pimoroni (Ecran 2.8" et Hub75)
pico_generate_pio_header(pico_micro_ros_example ${CMAKE_CURRENT_LIST_DIR}/pimoroni_lib/drivers/st7789/st7789_parallel.pio)
pico_generate_pio_header(pico_micro_ros_example ${CMAKE_CURRENT_LIST_DIR}/pimoroni_lib/drivers/hub75/hub75.pio)

# --- 4. INCLUDES ---
# --- 4. INCLUDES ---
target_include_directories(pico_micro_ros_example PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/libmicroros/include
    ${CMAKE_CURRENT_SOURCE_DIR}/pimoroni_lib             # Racine pour les chemins relatifs
    ${CMAKE_CURRENT_SOURCE_DIR}/pimoroni_lib/libraries   # Utile pour trouver bitmap_fonts
    ${CMAKE_CURRENT_SOURCE_DIR}/pimoroni_lib/common
    ${CMAKE_CURRENT_SOURCE_DIR}/pimoroni_lib/drivers/st7789
    ${CMAKE_CURRENT_SOURCE_DIR}/pimoroni_lib/libraries/pico_graphics
    ${CMAKE_CURRENT_SOURCE_DIR}/pimoroni_lib/libraries/pico_display_28
    ${CMAKE_CURRENT_SOURCE_DIR}/pimoroni_lib/libraries/rgbled
    ${CMAKE_CURRENT_SOURCE_DIR}/pimoroni_lib/libraries/button
    ${CMAKE_CURRENT_BINARY_DIR}
)

# --- 5. LINKAGE ---
target_link_libraries(pico_micro_ros_example
    pico_stdlib
    hardware_uart
    hardware_pio
    hardware_clocks
    hardware_spi    # Nécessaire pour l'écran
    hardware_pwm    # Nécessaire pour le rétroéclairage
    hardware_dma    # Nécessaire pour les transferts rapides vers l'écran
    hardware_i2c
    ${CMAKE_CURRENT_SOURCE_DIR}/libmicroros/libmicroros.a
)


pico_enable_stdio_usb(pico_micro_ros_example 1) # Activé pour le debug
pico_enable_stdio_uart(pico_micro_ros_example 0)

pico_add_extra_outputs(pico_micro_ros_example)
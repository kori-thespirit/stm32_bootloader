# -----------------------------------------------------------------------------
# PoCs (proof of concept): one small firmware per building block of the UART
# bootloader, to read and run before looking at the whole system.
#
# Enabled only when the root CMakeLists.txt is configured with POC_ENABLED=ON
# (see patch/root_cmakelists.patch). Pick the PoCs below or on the command line:
#
#   cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=./cmake/gcc-arm-none-eabi.cmake \
#         -G Ninja -DPOC_ENABLED=ON -DPOC_FLASH=ON
#   cmake --build build
#
# Image: build/test/poc/poc_<name>/poc_<name>.elf, linked at 0x08000000.
# -----------------------------------------------------------------------------

option(POC_UART_CRC32 "Transfer data with a Python host, checked by CRC32" OFF)
option(POC_FLASH      "Erase, program and read back the embedded flash"    OFF)
option(POC_BOOTLOADER "Jump from the bootloader to the application"        OFF)

set(POC_PROJ_DIR ${CMAKE_SOURCE_DIR})
set(POC_COMMON   ${CMAKE_CURRENT_SOURCE_DIR}/../unit_test/common)

# Board init (clock, UART, CRC, LED) and logger are shared with the unit tests
if(NOT TARGET logger)
    add_subdirectory(${POC_COMMON}/logger logger)
endif()
target_compile_definitions(logger PRIVATE LOG_LEVEL=LOG_LEVEL_INFO)

set(POC_BOARD_SRC
    ${POC_PROJ_DIR}/startup_stm32f446xx.s
    ${POC_PROJ_DIR}/Core/Src/stm32f4xx_it.c
    ${POC_PROJ_DIR}/Core/Src/stm32f4xx_hal_msp.c
    ${POC_PROJ_DIR}/Core/Src/syscalls.c
    ${POC_PROJ_DIR}/Core/Src/sysmem.c
    ${POC_COMMON}/ut_common.c
)

# poc_add_target(<name> <sources...>): one firmware image per PoC
function(poc_add_target name)
    add_executable(${name} ${ARGN} ${POC_BOARD_SRC})
    target_include_directories(${name} PRIVATE ${POC_COMMON})
    target_link_libraries(${name} logger stm32cubemx STM32_Drivers ${TOOLCHAIN_LINK_LIBRARIES})
    target_link_options(${name} PRIVATE -Wl,-Map=${name}.map)
    message(STATUS "PoC enabled: ${name}")
endfunction()

if(POC_UART_CRC32)
    add_subdirectory(poc_uart_crc32)
endif()
if(POC_FLASH)
    add_subdirectory(poc_flash)
endif()
if(POC_BOOTLOADER)
    add_subdirectory(poc_bootloader)
endif()

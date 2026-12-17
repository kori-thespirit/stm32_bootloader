# -----------------------------------------------------------------------------
# Unit tests for the F446 UART bootloader (on-target, Nucleo-F446RE).
#
# Enabled only when the root CMakeLists.txt is configured with UT_ENABLED=ON
# (see ut_*/patch/root_cmakelists.patch). Pick the tests to build either by
# editing the defaults below or on the command line, for example:
#
#   cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=./cmake/gcc-arm-none-eabi.cmake \
#         -G Ninja -DUT_ENABLED=ON -DUT_BOOTLOADER=ON
#   cmake --build build
#
# Note: CMake needs a value, so write -DUT_ENABLED=ON, not -DUT_ENABLED.
# Each test is its own firmware image (build/test/unit_test/ut_<name>/ut_<name>.elf)
# linked at 0x08000000 in place of the bootloader; none of them use Core/Src/main.c.
# -----------------------------------------------------------------------------

# Default selection: edit OFF -> ON here, or override with -DUT_<NAME>=ON/OFF
option(UT_BOOTLOADER "Bootloader update session and app check"     OFF)
option(UT_UART       "UART send/receive/timeout/drain with host"    OFF)
option(UT_FLASH      "Embedded flash sector map, erase and program" OFF)
option(UT_CRC        "Hardware CRC32 vs host CRC32"                 OFF)

set(UT_DIR      ${CMAKE_CURRENT_SOURCE_DIR})
set(UT_PROJ_DIR ${CMAKE_SOURCE_DIR})

# CubeMX-generated startup, interrupt and MSP files the test firmware needs.
# Core/Src/main.c is not used: board init lives in common/ut_common.c.
set(UT_BOARD_SRC
    ${UT_PROJ_DIR}/startup_stm32f446xx.s
    ${UT_PROJ_DIR}/Core/Src/stm32f4xx_it.c
    ${UT_PROJ_DIR}/Core/Src/stm32f4xx_hal_msp.c
    ${UT_PROJ_DIR}/Core/Src/syscalls.c
    ${UT_PROJ_DIR}/Core/Src/sysmem.c
    ${UT_DIR}/common/ut_common.c
)

# Text output of every unit test (PASS/FAIL/UT_END lines)
if(NOT TARGET logger)
    add_subdirectory(common/logger)
endif()

# ut_add_target(<name> <sources...>): one firmware image per unit test
function(ut_add_target name)
    add_executable(${name} ${ARGN} ${UT_BOARD_SRC})
    target_include_directories(${name} PRIVATE
        ${UT_DIR}/common
        ${UT_PROJ_DIR}/Core/Src   # unit under test is included as bootloader.c
    )
    target_link_libraries(${name} logger stm32cubemx STM32_Drivers ${TOOLCHAIN_LINK_LIBRARIES})
    target_link_options(${name} PRIVATE -Wl,-Map=${name}.map)
    add_custom_command(TARGET ${name} POST_BUILD
        COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:${name}> ${name}.bin)
    message(STATUS "Unit test enabled: ${name}")
endfunction()

if(UT_BOOTLOADER)
    add_subdirectory(ut_bootloader)
endif()
if(UT_UART)
    add_subdirectory(ut_uart)
endif()
if(UT_FLASH)
    add_subdirectory(ut_flash)
endif()
if(UT_CRC)
    add_subdirectory(ut_crc)
endif()

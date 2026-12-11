// SRIKANTA_26 LA-8 Rev 1.0. Also consumed by the boot-stage assembler.
// pico_cmake_set PICO_PLATFORM=rp2040
// pico_cmake_set_default PICO_FLASH_SIZE_BYTES = (2 * 1024 * 1024)
#ifndef LA8_BOARD_H
#define LA8_BOARD_H
#define LA8_FIRST_INPUT 2
#define LA8_INPUT_COUNT 8
#define LA8_BUFFER_OE_N 23
#define LA8_ACTIVITY_LED 25
#define PICO_BOOT_STAGE2_CHOOSE_W25Q080 1
#define PICO_FLASH_SPI_CLKDIV 4
#define PICO_FLASH_SIZE_BYTES (2 * 1024 * 1024)
#define PICO_XOSC_STARTUP_DELAY_MULTIPLIER 64
#endif

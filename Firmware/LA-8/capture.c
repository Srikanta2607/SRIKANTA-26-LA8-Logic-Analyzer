// SPDX-License-Identifier: GPL-3.0-or-later
// PIO IN/autopush and DREQ-paced words adapted from sigrok-pico's RP2040 sampler.
#include "backend.h"
#include "boards/la8.h"
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/gpio.h"
#include "hardware/pio.h"
#include "hardware/sync.h"
#include "pico/time.h"

uint32_t la8_words[LA8_DEPTH / 4];
static uint sm, program_offset, data_dma, stop_dma;
static uint32_t sm_bit;
static bool running;

void capture_init(void) {
    gpio_init(LA8_BUFFER_OE_N);
    gpio_put(LA8_BUFFER_OE_N, true);  // Preload the latch while the pin is still an input.
    gpio_set_dir(LA8_BUFFER_OE_N, GPIO_OUT);
    gpio_init(LA8_ACTIVITY_LED);
    gpio_put(LA8_ACTIVITY_LED, false);
    gpio_set_dir(LA8_ACTIVITY_LED, GPIO_OUT);
    sm = pio_claim_unused_sm(pio0, true);
    sm_bit = 1u << sm;
    data_dma = dma_claim_unused_channel(true);
    stop_dma = dma_claim_unused_channel(true);
    const uint16_t code[] = {pio_encode_nop(), pio_encode_nop(), pio_encode_in(pio_pins, 8)};
    const struct pio_program program = {.instructions = code, .length = 3, .origin = -1};
    program_offset = pio_add_program(pio0, &program);
    for (uint pin = LA8_FIRST_INPUT; pin < LA8_FIRST_INPUT + LA8_INPUT_COUNT; ++pin) {
        pio_gpio_init(pio0, pin);
        gpio_disable_pulls(pin);
        gpio_set_input_enabled(pin, false);
    }
    pio_sm_set_consecutive_pindirs(pio0, sm, LA8_FIRST_INPUT, LA8_INPUT_COUNT, false);
    set_sys_clock_48mhz();
}

void capture_start(const struct capture_setup *cfg) {
    set_sys_clock_khz(LA8_SYS_HZ / 1000u, true);
    gpio_put(LA8_BUFFER_OE_N, false);
    for (uint pin = LA8_FIRST_INPUT; pin < LA8_FIRST_INPUT + LA8_INPUT_COUNT; ++pin)
        gpio_set_input_enabled(pin, true);
    busy_wait_us_32(2);
    bool edge = cfg->trigger == RISING || cfg->trigger == FALLING;
    bool high = cfg->trigger == HIGH || cfg->trigger == RISING;
    pio0->instr_mem[program_offset] = edge ? pio_encode_wait_gpio(!high, cfg->trigger_gpio) : pio_encode_nop();
    pio0->instr_mem[program_offset+1] = cfg->trigger == IMMEDIATE ? pio_encode_nop() :
        pio_encode_wait_gpio(high, cfg->trigger_gpio);
    pio_sm_config c = pio_get_default_sm_config();
    sm_config_set_in_pins(&c, LA8_FIRST_INPUT);
    sm_config_set_wrap(&c, program_offset+2, program_offset+2);
    sm_config_set_clkdiv_int_frac(&c, LA8_SYS_HZ / cfg->rate, 0);
    sm_config_set_in_shift(&c, true, true, 32);  // earliest sample in least-significant byte
    sm_config_set_fifo_join(&c, PIO_FIFO_JOIN_RX);
    pio_sm_init(pio0, sm, program_offset, &c);
    pio0->fdebug = sm_bit << PIO_FDEBUG_RXSTALL_LSB;

    // Hardware stops the sampler as soon as the last word reaches SRAM.
    dma_channel_config stop = dma_channel_get_default_config(stop_dma);
    channel_config_set_transfer_data_size(&stop, DMA_SIZE_32);
    channel_config_set_read_increment(&stop, false);
    channel_config_set_write_increment(&stop, false);
    channel_config_set_high_priority(&stop, true);
    dma_channel_configure(stop_dma, &stop, &hw_clear_alias(pio0)->ctrl, &sm_bit, 1, false);

    dma_channel_config data = dma_channel_get_default_config(data_dma);
    channel_config_set_transfer_data_size(&data, DMA_SIZE_32);
    channel_config_set_read_increment(&data, false);
    channel_config_set_write_increment(&data, true);
    channel_config_set_high_priority(&data, true);
    channel_config_set_dreq(&data, pio_get_dreq(pio0, sm, false));
    channel_config_set_chain_to(&data, stop_dma);
    dma_channel_configure(data_dma, &data, la8_words, &pio0->rxf[sm], (cfg->count+3u)/4u, true);
    gpio_put(LA8_ACTIVITY_LED, true);
    running = true;
    pio_sm_set_enabled(pio0, sm, true);
}

enum capture_result capture_poll(void) {
    if (dma_channel_hw_addr(stop_dma)->transfer_count || (pio0->ctrl & sm_bit)) return WAITING;
    __dmb();
    return (pio0->fdebug & (sm_bit << PIO_FDEBUG_RXSTALL_LSB)) ? OVERRUN : COMPLETE;
}

void capture_stop(void) {
    gpio_put(LA8_BUFFER_OE_N, true);
    gpio_put(LA8_ACTIVITY_LED, false);
    if (!running) return;
    pio_sm_set_enabled(pio0, sm, false);
    dma_channel_abort(data_dma);
    dma_channel_abort(stop_dma);
    pio_sm_clear_fifos(pio0, sm);
    for (uint pin = LA8_FIRST_INPUT; pin < LA8_FIRST_INPUT + LA8_INPUT_COUNT; ++pin)
        gpio_set_input_enabled(pin, false);
    set_sys_clock_48mhz();
    running = false;
}

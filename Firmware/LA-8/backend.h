// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define LA8_DEPTH 65536u
#define LA8_SYS_HZ 120000000u
#define LA8_MAX_RATE 24000000u

enum trigger_kind { IMMEDIATE = -1, LOW, HIGH, RISING, FALLING };
struct capture_setup {
    uint32_t count, rate;
    uint8_t mask, trigger_gpio;
    enum trigger_kind trigger;
};
enum capture_result { WAITING, COMPLETE, OVERRUN };

// The backend owns the aligned sample buffer until another acquisition starts.
extern uint32_t la8_words[LA8_DEPTH / 4];
void capture_start(const struct capture_setup *setup);
enum capture_result capture_poll(void);
void capture_stop(void);
size_t transport_write(const uint8_t *bytes, size_t length);
void transport_clear(void);

void la8_reset(void);
void la8_report_abort(void);
void la8_input(uint8_t ch);
void la8_service(void);
bool la8_poll_needed(void);
bool la8_rx_ready(void);

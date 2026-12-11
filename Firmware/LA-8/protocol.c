// SPDX-License-Identifier: GPL-3.0-or-later
// Board-specific implementation of the sigrok-pico revision 02 protocol.
// Literal sample groups follow sigrok-pico's tx_d_samp() and D4 format.
#include "backend.h"
#include "boards/la8.h"
#include <stdio.h>
#include <string.h>

static enum { IDLE, ACQUIRING, SENDING, FOOTER } phase;
static struct capture_setup cfg;
static char command[24];
static size_t used;
static bool discard_line;
static uint8_t output[128];
static size_t length, offset;
static uint32_t sample_index, payload_bytes;

static void reply(const char *str) {
    length = strlen(str);
    memcpy(output, str, length);
    offset = 0;
}

void la8_report_abort(void) { reply("!"); }

void la8_reset(void) {
    capture_stop();
    transport_clear();
    cfg = (struct capture_setup){.count = LA8_DEPTH, .rate = LA8_MAX_RATE,
                                 .mask = 0xff, .trigger = IMMEDIATE};
    phase = IDLE;
    used = offset = length = sample_index = payload_bytes = 0;
    discard_line = false;
}

static bool decimal(const char *str, uint32_t *n) {
    uint32_t value = 0;
    if (!*str) return false;
    for (; *str; ++str) {
        unsigned digit = (unsigned)(*str - '0');
        if (digit > 9 || value > (UINT32_MAX - digit) / 10) return false;
        value = value * 10 + digit;
    }
    *n = value;
    return true;
}

static void execute(void) {
    uint32_t n;
    if (!strcmp(command, "i") || !strcmp(command, "iLA8")) {
        reply("SRPICO,A001D08,02");
    } else if (!strcmp(command, "v")) {
        reply("LA8R1");
    } else if (!strncmp(command, "nD", 2) && decimal(command+2, &n) && n < LA8_INPUT_COUNT) {
        char pin[8];
        snprintf(pin, sizeof pin, "GP%u", (unsigned)n + LA8_FIRST_INPUT);
        reply(pin);
    } else if (command[0] == 'D' && (command[1] == '0' || command[1] == '1') &&
               decimal(command+2, &n) && n < LA8_INPUT_COUNT) {
        uint8_t bit = 1u << n;
        if (command[1] == '1') cfg.mask |= bit;
        else cfg.mask &= (uint8_t)~bit;
        reply("*");
    } else if (command[0] == 'L' && decimal(command+1, &n) && n && n <= LA8_DEPTH) {
        cfg.count = n;
        reply("*");
    } else if (command[0] == 'R' && decimal(command+1, &n) && n >= 5000 &&
               n <= LA8_MAX_RATE && LA8_SYS_HZ % n == 0 && cfg.mask) {
        cfg.rate = n;
        reply("*");
    } else if (command[0] == 't' && strlen(command) == 4 &&
               command[1] >= '0' && command[1] <= '3' && decimal(command+2, &n) &&
               n >= LA8_FIRST_INPUT && n < LA8_FIRST_INPUT + LA8_INPUT_COUNT &&
               (cfg.mask & (1u << (n - LA8_FIRST_INPUT))) && cfg.trigger == IMMEDIATE) {
        cfg.trigger = (enum trigger_kind)(command[1] - '0');
        cfg.trigger_gpio = n;
        reply("*");
    } else if (!strcmp(command, "p0")) {
        reply("*");
    } else if (!strcmp(command, "F") && cfg.mask) {
        sample_index = payload_bytes = 0;
        capture_start(&cfg);
        phase = ACQUIRING;
    } else {
        reply("!");
    }
}

bool la8_rx_ready(void) {
    // Allow asynchronous cancellation during capture/data transfer. A command
    // reply must drain before accepting another command into its storage.
    return phase != IDLE || offset == length;
}

void la8_input(uint8_t ch) {
    if (ch == '*') {
        la8_reset();
        return;
    }
    if (ch == '+') {
        // The driver may send '+' after seeing the final sample but before
        // seeing its byte-count trailer. Always finish that trailer.
        if (phase == ACQUIRING || phase == SENDING) {
            capture_stop();
            offset = length = 0;
            phase = FOOTER;
        }
        used = 0;
        discard_line = false;
        return;
    }
    if (phase != IDLE) return;
    if (ch == '\n' || ch == '\r') {
        if (discard_line) reply("!");
        else if (used) {
            command[used] = 0;
            execute();
        }
        used = 0;
        discard_line = false;
    } else if (ch < 32 || ch > 126 || used == sizeof command - 1) {
        discard_line = true;
    } else if (!discard_line) {
        command[used++] = (char)ch;
    }
}

static void fill_payload(void) {
    const uint8_t *data = (const uint8_t *)la8_words;
    while (sample_index < cfg.count && length + 2 <= sizeof output) {
        uint8_t sample = data[sample_index++] & cfg.mask;
        if (cfg.mask & 0x7f) output[length++] = 0x80 | (sample & 0x7f);
        if (cfg.mask & 0x80) output[length++] = 0x80 | (sample >> 7);
    }
}

void la8_service(void) {
    if (phase == ACQUIRING) {
        enum capture_result result = capture_poll();
        if (result == WAITING) return;
        capture_stop();
        if (result == OVERRUN) {
            phase = IDLE;
            cfg.trigger = IMMEDIATE;
            la8_report_abort();
        } else {
            phase = SENDING;
        }
    }
    if (offset == length) {
        length = offset = 0;
        if (phase == SENDING) {
            fill_payload();
            if (!length) phase = FOOTER;
        }
        if (phase == FOOTER) {
            length = (size_t)snprintf((char *)output, sizeof output, "$%lu+", (unsigned long)payload_bytes);
            phase = IDLE;
            cfg.trigger = IMMEDIATE;
        }
    }
    if (offset < length) {
        size_t accepted = transport_write(output + offset, length - offset);
        offset += accepted;
        if (phase == SENDING) payload_bytes += accepted;
    }
}

bool la8_poll_needed(void) {
    return phase != IDLE || length != offset;
}

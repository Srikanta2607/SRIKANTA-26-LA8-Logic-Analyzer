// Native-only peripheral substitute. It never runs on the board.
#include "../backend.h"
#include <assert.h>
#include <string.h>
#include <unistd.h>

uint32_t la8_words[LA8_DEPTH / 4];
static struct capture_setup last;
static enum capture_result result;
static bool armed;
static uint8_t sink[2 * LA8_DEPTH + 128];
static size_t sink_len;
static size_t allowance = 128;

void capture_start(const struct capture_setup *cfg) {
    last = *cfg;
    armed = true;
    result = WAITING;
    uint8_t *p = (uint8_t *)la8_words;
    for (uint32_t i = 0; i < cfg->count; ++i)
        p[i] = (uint8_t)(i ^ (i >> 8) ^ (i >> 13));
}
void capture_stop(void) { armed = false; }
enum capture_result capture_poll(void) { return result; }
size_t transport_write(const uint8_t *p, size_t n) {
    if (n > allowance) n = allowance;
    assert(n <= sizeof sink - sink_len);
    memcpy(sink + sink_len, p, n);
    sink_len += n;
    return n;
}
void transport_clear(void) { sink_len = 0; }
size_t fixture_read(uint8_t *p) {
    size_t n = sink_len;
    memcpy(p, sink, n);
    sink_len = 0;
    return n;
}
void fixture_release(bool error) { result = error ? OVERRUN : COMPLETE; }
void fixture_credit(unsigned n) { allowance = n; }
bool fixture_armed(void) { return armed; }
int fixture_mode(void) { return last.trigger; }
unsigned fixture_pin(void) { return last.trigger_gpio; }

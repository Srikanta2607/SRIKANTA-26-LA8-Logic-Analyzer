// Drive the actual firmware event loop and USB callbacks on the host.
#include "../backend.h"
#include "mock/tusb.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void tud_mount_cb(void);
void tud_umount_cb(void);
void tud_suspend_cb(bool);
void tud_resume_cb(void);
bool fixture_armed(void);
void fixture_release(bool);
void fixture_credit(unsigned);
size_t fixture_read(uint8_t *);
static bool mounted, suspended;
static const char *rx = "";
static unsigned step, sleeps;
void capture_init(void) {}
void tusb_init(void) {}
bool tud_mounted(void) { return mounted; }
bool tud_ready(void) { return mounted && !suspended; }
unsigned tud_cdc_available(void) { return strlen(rx); }
int32_t tud_cdc_read_char(void) { return *rx ? *rx++ : -1; }
void tud_cdc_read_flush(void) { rx = ""; }
unsigned tud_cdc_write_available(void) { return CFG_TUD_CDC_TX_BUFSIZE; }
void __wfe(void) { ++sleeps; }
void __sev(void) {}
static void check_reply(const char *expected) {
    uint8_t data[512];
    size_t n = fixture_read(data);
    assert(n == strlen(expected) && !memcmp(data, expected, n));
}
void tud_task_ext(uint32_t timeout, bool isr) {
    assert(timeout == 0 && !isr);
    switch (++step) {
    case 1: rx = "F\n"; break;  // stale input before configuration
    case 2: assert(!fixture_armed() && sleeps); mounted = true; tud_mount_cb(); break;
    case 3: assert(!fixture_armed()); rx = "F\n"; break;
    case 4: assert(fixture_armed()); suspended = true; break;  // IRQ before callback
    case 5: tud_suspend_cb(false); assert(!fixture_armed()); rx = "F\n"; break;
    case 6: assert(!fixture_armed()); suspended = false; tud_resume_cb(); break;
    case 7: check_reply("!"); assert(!fixture_armed()); rx = "F\n"; break;
    case 8: assert(fixture_armed()); mounted = false; break;  // bus reset without callback
    case 9: assert(!fixture_armed()); mounted = true; tud_mount_cb(); rx = "L3\n"; break;
    case 10: check_reply("*"); rx = "F\n"; break;
    case 11: assert(fixture_armed()); fixture_credit(0); fixture_release(false); break;
    case 12: assert(!fixture_armed() && la8_poll_needed()); suspended = true; tud_suspend_cb(false); break;
    case 13: suspended = false; fixture_credit(128); tud_resume_cb(); break;
    case 14: check_reply("!"); rx = "F\n"; break;
    case 15: assert(fixture_armed()); mounted = false; tud_umount_cb(); break;
    case 16: assert(!fixture_armed()); mounted = true; tud_mount_cb(); break;
    case 17: suspended = true; tud_suspend_cb(false); break;
    case 18: suspended = false; tud_resume_cb(); break;
    case 19: check_reply(""); rx = "i\n"; break;
    case 20: check_reply("SRPICO,A001D08,02"); puts("PASS preconfiguration, USB suspend while armed or transmitting, abort notification, idle resume, bus reset, unmount and fresh re-arm."); exit(0);
    }
}

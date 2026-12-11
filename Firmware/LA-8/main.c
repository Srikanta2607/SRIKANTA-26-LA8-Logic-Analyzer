// SPDX-License-Identifier: GPL-3.0-or-later
#include "backend.h"
#include "hardware/sync.h"
#include "tusb.h"

void capture_init(void);
static bool session_ready;
static bool interrupted;

static void end_session(void) {
    session_ready = false;
    la8_reset();
    if (tud_mounted()) tud_cdc_read_flush();
}
void tud_mount_cb(void) {
    end_session();
    interrupted = false;
    session_ready = true;
}
void tud_umount_cb(void) {
    end_session();
    interrupted = false;
}
void tud_suspend_cb(bool remote_wakeup) {
    (void)remote_wakeup;
    if (session_ready) {
        interrupted = la8_poll_needed() || tud_cdc_write_available() < CFG_TUD_CDC_TX_BUFSIZE;
        end_session();
    }
}
void tud_resume_cb(void) {
    end_session();
    session_ready = tud_mounted();
    if (session_ready && interrupted) la8_report_abort();
    interrupted = false;
}

// TinyUSB queues bus events in IRQ context. Keep a wake token if one arrives between
// tud_task() and WFE. No application hardware or TinyUSB calls run in this hook.
void tud_event_hook_cb(uint8_t rhport, uint32_t eventid, bool in_isr) {
    (void)rhport; (void)eventid; (void)in_isr;
    __sev();
}

int main(void) {
    capture_init();
    tusb_init();
    la8_reset();
    for (;;) {
        tud_task_ext(0, false);
        if (!tud_ready()) {
            // A bus reset can clear the USB configuration without an unmount callback.
            if (session_ready && !tud_mounted()) end_session();
            __wfe();
            continue;
        }
        if (session_ready) {
            while (la8_rx_ready() && tud_cdc_available()) {
                int32_t c = tud_cdc_read_char();
                if (c < 0) break;
                la8_input((uint8_t)c);
            }
            la8_service();
        }
        if (!la8_poll_needed() && !tud_cdc_available()) __wfe();
    }
}

#pragma once
#include <stdbool.h>
#include <stdint.h>
#define CFG_TUD_CDC_TX_BUFSIZE 512
void tusb_init(void);
void tud_task_ext(uint32_t, bool);
bool tud_mounted(void);
bool tud_ready(void);
void tud_cdc_read_flush(void);
unsigned tud_cdc_available(void);
int32_t tud_cdc_read_char(void);
unsigned tud_cdc_write_available(void);

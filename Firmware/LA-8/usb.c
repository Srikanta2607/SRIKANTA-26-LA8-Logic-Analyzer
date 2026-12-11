// SPDX-License-Identifier: GPL-3.0-or-later
#include "backend.h"
#include "pico/unique_id.h"
#include "tusb.h"
#include <string.h>

static const tusb_desc_device_t device = {
    .bLength = sizeof(tusb_desc_device_t), .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = 0x0200, .bDeviceClass = TUSB_CLASS_MISC, .bDeviceSubClass = MISC_SUBCLASS_COMMON,
    .bDeviceProtocol = MISC_PROTOCOL_IAD, .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
    // Raspberry Pi SDK CDC identity. Device selection uses the protocol identity.
    .idVendor = 0x2e8a, .idProduct = 0x000a, .bcdDevice = 0x0100,
    .iManufacturer = 1, .iProduct = 2, .iSerialNumber = 3, .bNumConfigurations = 1
};
static const uint8_t config[] = {
    TUD_CONFIG_DESCRIPTOR(1, 2, 0, TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN, 0, 150),
    TUD_CDC_DESCRIPTOR(0, 0, 0x81, 8, 0x02, 0x82, 64)
};
const uint8_t *tud_descriptor_device_cb(void) { return (const uint8_t *)&device; }
const uint8_t *tud_descriptor_configuration_cb(uint8_t index) { return index == 0 ? config : NULL; }
const uint16_t *tud_descriptor_string_cb(uint8_t index, uint16_t lang) {
    (void)lang;
    static uint16_t result[32];
    static char serial[2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 1];
    const char *str;
    if (!index) {
        result[0] = (TUSB_DESC_STRING << 8) | 4;
        result[1] = 0x0409;
        return result;
    }
    switch (index) {
    case 1: str = "SRIKANTA_26"; break;
    case 2: str = "LA-8 Digital Logic Analyzer"; break;
    case 3:
        if (!serial[0]) pico_get_unique_board_id_string(serial, sizeof serial);
        str = serial;
        break;
    default: return NULL;
    }
    size_t len = strlen(str);
    for (size_t i = 0; i < len; ++i) result[i+1] = (uint8_t)str[i];
    result[0] = (TUSB_DESC_STRING << 8) | (2 + 2*len);
    return result;
}

size_t transport_write(const uint8_t *bytes, size_t length) {
    uint32_t space = tud_cdc_write_available();
    if (length > space) length = space;
    if (!length || !tud_ready()) return 0;
    uint32_t written = tud_cdc_write(bytes, length);
    tud_cdc_write_flush();
    return written;
}
void transport_clear(void) {
    if (tud_mounted()) tud_cdc_write_clear();
}

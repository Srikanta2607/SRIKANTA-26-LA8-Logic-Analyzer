// End-to-end check using the compiled public libsigrok API used by frontends.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <libsigrok/libsigrok.h>

static size_t samples;
static unsigned triggers;
static uint8_t mask = 0xff;
static const struct sr_output *archive;
static void packet(const struct sr_dev_inst *sdi, const struct sr_datafeed_packet *p, void *unused) {
    (void)sdi; (void)unused;
    if (p->type == SR_DF_TRIGGER) { assert(!samples); ++triggers; }
    if (p->type == SR_DF_LOGIC) {
        const struct sr_datafeed_logic *logic = p->payload;
        const uint8_t *data = logic->data;
        assert(logic->unitsize == 1);
        for (size_t j = 0; j < logic->length; ++j, ++samples)
            assert(data[j] == ((samples ^ (samples >> 8) ^ (samples >> 13)) & mask));
    }
    if (archive) {
        GString *text = NULL;
        assert(sr_output_send(archive, p, &text) == SR_OK);
        if (text) g_string_free(text, TRUE);
    }
}
int main(int argc, char **argv) {
    assert(argc == 4);
    if (!strcmp(argv[3], "highpin")) mask = 0x80;
    if (!strcmp(argv[3], "nibble")) mask = 0x05;
    struct sr_context *ctx;
    struct sr_session *session;
    assert(sr_init(&ctx) == SR_OK);
    struct sr_dev_driver *driver = NULL;
    for (struct sr_dev_driver **p = sr_driver_list(ctx); *p; ++p)
        if (!strcmp((*p)->name, "raspberrypi-pico")) driver = *p;
    assert(driver && sr_driver_init(ctx, driver) == SR_OK);
    struct sr_config conn = {.key = SR_CONF_CONN, .data = g_variant_new_string(argv[1])};
    GSList *options = g_slist_append(NULL, &conn);
    GSList *devices = sr_driver_scan(driver, options);
    assert(g_slist_length(devices) == 1);
    struct sr_dev_inst *sdi = devices->data;
    assert(!strcmp(sr_dev_inst_model_get(sdi),"LA-8") && !strcmp(sr_dev_inst_vendor_get(sdi),"SRIKANTA_26"));
    assert(sr_dev_open(sdi) == SR_OK);
    GVariant *rates;
    assert(sr_config_list(driver, sdi, NULL, SR_CONF_SAMPLERATE, &rates) == SR_OK);
    GVariant *values = g_variant_lookup_value(rates, "samplerates", G_VARIANT_TYPE("at"));
    gsize n;
    const guint64 *list = g_variant_get_fixed_array(values, &n, sizeof(*list));
    assert(n && list[n-1] == 24000000);
    g_variant_unref(values); g_variant_unref(rates);
    assert(sr_config_set(sdi, NULL, SR_CONF_SAMPLERATE, g_variant_new_uint64(25000000)) != SR_OK);
    assert(sr_config_set(sdi, NULL, SR_CONF_LIMIT_SAMPLES, g_variant_new_uint64(65537)) != SR_OK);
    assert(sr_config_set(sdi, NULL, SR_CONF_CAPTURE_RATIO, g_variant_new_uint64(1)) != SR_OK);
    assert(sr_config_set(sdi, NULL, SR_CONF_SAMPLERATE, g_variant_new_uint64(24000000)) == SR_OK);
    assert(sr_config_set(sdi, NULL, SR_CONF_LIMIT_SAMPLES, g_variant_new_uint64(65536)) == SR_OK);
    assert(sr_session_new(ctx, &session) == SR_OK && sr_session_dev_add(session, sdi) == SR_OK);
    GSList *channels = sr_dev_inst_channels_get(sdi);
    assert(g_slist_length(channels) == 8);
    for (GSList *c = channels; c; c = c->next) {
        struct sr_channel *ch = c->data;
        char label[24]; snprintf(label, sizeof label, "D%d", ch->index + 2);
        assert(!strcmp(label, ch->name));
        assert(sr_dev_channel_enable(ch, !!(mask & (1u << ch->index))) == SR_OK);
    }
    struct sr_trigger *trigger = NULL;
    if (!strcmp(argv[3], "rising")) {
        trigger = sr_trigger_new("D9 rising");
        assert(sr_trigger_match_add(sr_trigger_stage_add(trigger), g_slist_last(channels)->data,
                                    SR_TRIGGER_RISING, 0.0f) == SR_OK);
        assert(sr_session_trigger_set(session, trigger) == SR_OK);
    }
    archive = sr_output_new(sr_output_find("srzip"), NULL, sdi, argv[2]);
    assert(archive && sr_session_datafeed_callback_add(session, packet, NULL) == SR_OK);
    assert(sr_session_start(session) == SR_OK && sr_session_run(session) == SR_OK);
    assert(samples == 65536 && triggers == 1);
    assert(sr_output_free(archive) == SR_OK);
    archive = NULL;
    assert(sr_session_destroy(session) == SR_OK);
    sr_dev_close(sdi);
    if (trigger) sr_trigger_free(trigger);
    assert(sr_session_load(ctx, argv[2], &session) == SR_OK);
    samples = triggers = 0;
    assert(sr_session_datafeed_callback_add(session, packet, NULL) == SR_OK);
    assert(sr_session_start(session) == SR_OK && sr_session_run(session) == SR_OK && samples == 65536);
    assert(sr_session_destroy(session) == SR_OK);
    sr_exit(ctx);
    puts("PASS driver discovery, 24 MHz rate menu, D2-D9, 65536 ordered bytes, marker, srzip write and replay.");
    return 0;
}

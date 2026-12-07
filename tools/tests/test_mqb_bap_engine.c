/*
 * Standalone C11 unit tests for the MQB BAP Virtual Car Engine (rcd330_mqb_bap).
 *
 * Build & run:
 *   cc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined \
 *      -Iqemu/include tools/tests/test_mqb_bap_engine.c \
 *      qemu/hw/misc/rcd330_mqb_bap.c -o /tmp/test_mqb_bap_engine && \
 *      /tmp/test_mqb_bap_engine
 */

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "hw/misc/rcd330_mqb_bap.h"

typedef struct CapturedFrame {
    uint32_t can_id;
    uint8_t  dlc;
    uint8_t  data[8];
} CapturedFrame;

#define MAX_CAPTURED 1024

typedef struct CaptureLog {
    CapturedFrame frames[MAX_CAPTURED];
    int count;
} CaptureLog;

static void capture_cb(void *opaque, uint32_t can_id,
                       const uint8_t *data, uint8_t dlc)
{
    CaptureLog *log = (CaptureLog *)opaque;
    assert(log->count < MAX_CAPTURED);
    CapturedFrame *f = &log->frames[log->count++];
    f->can_id = can_id;
    f->dlc = dlc;
    memset(f->data, 0, sizeof(f->data));
    if (dlc > 0 && data) {
        memcpy(f->data, data, dlc > 8 ? 8 : dlc);
    }
}

typedef struct DecodedBapMsg {
    uint32_t can_id;
    uint8_t  lsg;
    uint8_t  op;
    uint8_t  fct;
    uint16_t len;
    uint8_t  payload[128];
} DecodedBapMsg;

/* Reassemble all BAP messages (single + segmented) from a capture log */
static int decode_all_bap(const CaptureLog *log, DecodedBapMsg *out, int max_out)
{
    int out_n = 0;
    struct {
        bool active;
        uint32_t can_id;
        uint8_t ch;
        uint16_t total;
        uint16_t got;
        uint8_t next_seq;
        uint8_t buf[140];
    } seg[8];
    memset(seg, 0, sizeof(seg));

    for (int i = 0; i < log->count; i++) {
        const CapturedFrame *f = &log->frames[i];
        assert(f->dlc >= 2);
        uint8_t b0 = f->data[0];
        if ((b0 & 0x80u) == 0) {
            /* Single-frame BAP */
            assert(out_n < max_out);
            DecodedBapMsg *m = &out[out_n++];
            m->can_id = f->can_id;
            m->op = (uint8_t)((b0 >> 4) & 0x07u);
            m->lsg = (uint8_t)(((b0 & 0x0fu) << 2) | ((f->data[1] >> 6) & 0x03u));
            m->fct = (uint8_t)(f->data[1] & 0x3fu);
            m->len = (uint16_t)(f->dlc - 2);
            memcpy(m->payload, f->data + 2, m->len);
        } else if ((b0 & 0xc0u) == 0x80u) {
            /* Segmented start frame: 12-bit length = BAP payload_len (excl. 2B header) */
            uint8_t ch = (uint8_t)((b0 >> 4) & 0x03u);
            uint16_t plen = (uint16_t)(((uint16_t)(b0 & 0x0fu) << 8) | f->data[1]);
            uint16_t tot = (uint16_t)(plen + 2u);
            assert(plen > 0 && tot <= sizeof(seg[0].buf));
            assert(f->dlc >= 4);
            int slot = -1;
            for (int s = 0; s < 8; s++) {
                if (!seg[s].active || (seg[s].can_id == f->can_id && seg[s].ch == ch)) {
                    slot = s;
                    break;
                }
            }
            assert(slot >= 0);
            seg[slot].active = true;
            seg[slot].can_id = f->can_id;
            seg[slot].ch = ch;
            seg[slot].total = tot;
            seg[slot].got = 0;
            seg[slot].next_seq = 0;
            uint16_t take = (uint16_t)(f->dlc - 2);
            if (take > tot) {
                take = tot;
            }
            memcpy(seg[slot].buf, f->data + 2, take);
            seg[slot].got = take;
            if (seg[slot].got == seg[slot].total) {
                assert(out_n < max_out);
                DecodedBapMsg *m = &out[out_n++];
                m->can_id = f->can_id;
                uint8_t h0 = seg[slot].buf[0];
                uint8_t h1 = seg[slot].buf[1];
                m->op = (uint8_t)((h0 >> 4) & 0x07u);
                m->lsg = (uint8_t)(((h0 & 0x0fu) << 2) | ((h1 >> 6) & 0x03u));
                m->fct = (uint8_t)(h1 & 0x3fu);
                m->len = (uint16_t)(seg[slot].total - 2);
                memcpy(m->payload, seg[slot].buf + 2, m->len);
                seg[slot].active = false;
            }
        } else {
            /* Segmented continuation frame */
            uint8_t ch = (uint8_t)((b0 >> 4) & 0x03u);
            uint8_t seq = (uint8_t)(b0 & 0x0fu);
            int slot = -1;
            for (int s = 0; s < 8; s++) {
                if (seg[s].active && seg[s].can_id == f->can_id && seg[s].ch == ch) {
                    slot = s;
                    break;
                }
            }
            assert(slot >= 0);
            assert(seq == seg[slot].next_seq);
            seg[slot].next_seq = (uint8_t)((seg[slot].next_seq + 1u) & 0x0fu);
            uint16_t rem = (uint16_t)(seg[slot].total - seg[slot].got);
            uint16_t take = (uint16_t)(f->dlc - 1);
            if (take > rem) {
                take = rem;
            }
            memcpy(seg[slot].buf + seg[slot].got, f->data + 1, take);
            seg[slot].got = (uint16_t)(seg[slot].got + take);
            if (seg[slot].got == seg[slot].total) {
                assert(out_n < max_out);
                DecodedBapMsg *m = &out[out_n++];
                m->can_id = f->can_id;
                uint8_t h0 = seg[slot].buf[0];
                uint8_t h1 = seg[slot].buf[1];
                m->op = (uint8_t)((h0 >> 4) & 0x07u);
                m->lsg = (uint8_t)(((h0 & 0x0fu) << 2) | ((h1 >> 6) & 0x03u));
                m->fct = (uint8_t)(h1 & 0x3fu);
                m->len = (uint16_t)(seg[slot].total - 2);
                memcpy(m->payload, seg[slot].buf + 2, m->len);
                seg[slot].active = false;
            }
        }
    }
    for (int s = 0; s < 8; s++) {
        assert(!seg[s].active);
    }
    return out_n;
}

static const DecodedBapMsg *find_msg(const DecodedBapMsg *msgs, int n,
                                     uint8_t lsg, uint8_t op, uint8_t fct)
{
    for (int i = n - 1; i >= 0; i--) {
        if (msgs[i].lsg == lsg && msgs[i].op == op && msgs[i].fct == fct) {
            return &msgs[i];
        }
    }
    return NULL;
}

static void send_asg_single(MqbBapState *st, uint8_t lsg, uint8_t op,
                            uint8_t fct, const uint8_t *payload, uint8_t len)
{
    uint32_t can_id = 0x17330000u | ((uint32_t)lsg << 8);
    uint8_t f[8] = {0};
    assert(len <= 6);
    f[0] = (uint8_t)(((op & 0x07u) << 4) | ((lsg >> 2) & 0x0fu));
    f[1] = (uint8_t)(((lsg & 0x03u) << 6) | (fct & 0x3fu));
    if (len > 0 && payload) {
        memcpy(f + 2, payload, len);
    }
    bool consumed = mqb_bap_on_can_tx(st, can_id, f, (uint8_t)(2 + len));
    assert(consumed);
}

static void test_0b3d_and_0b3c(void)
{
    uint8_t lo[32], hi[32], c0b3c[60];
    mqb_bap_fill_0b3d(true, lo, hi);
    assert(lo[0x00] == 0x00);
    assert(lo[0x1C] == 0x00);
    assert(lo[0x01] == 0x01);
    assert(lo[0x0A] == 0x01);
    assert(lo[0x0F] == 0x01);
    assert(lo[0x17] == 0x01);
    assert(hi[0x26 - 32] == 0x01);
    assert(hi[0x27 - 32] == 0x01);
    assert(hi[0x3A - 32] == 0x01);
    assert(hi[0x2D - 32] == 0xFC);

    /* ops_enabled = false disables 0x0A and 0x0B3C[2] */
    mqb_bap_fill_0b3d(false, lo, hi);
    assert(lo[0x0A] == 0xFC);
    assert(lo[0x0F] == 0x01);

    mqb_bap_fill_0b3c(true, c0b3c);
    static const uint8_t kIndices[26] = {
        0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
        0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F,
        0x11, 0x13, 0x14, 0x17, 0x1C, 0x21, 0x23, 0x26,
        0x27, 0x2F
    };
    for (size_t i = 0; i < sizeof(kIndices); i++) {
        assert(c0b3c[kIndices[i]] == 0x07);
    }

    mqb_bap_fill_0b3c(false, c0b3c);
    assert(c0b3c[0x02] == 0x00);
    assert(c0b3c[0x03] == 0x07);
}

static void test_handshake_and_rom_config(void)
{
    MqbBapState st;
    CaptureLog log = {0};
    mqb_bap_init(&st, capture_cb, &log);

    /* ASG sends Get(0x02) on LSG 0x0F (0x17330F00) */
    send_asg_single(&st, 0x0F, MQB_BAP_OP_GET, 0x02, NULL, 0);
    mqb_bap_drain_outbox(&st, 64);

    DecodedBapMsg msgs[64];
    int n = decode_all_bap(&log, msgs, 64);
    assert(n >= 5);

    const DecodedBapMsg *cfg = find_msg(msgs, n, 0x0F, MQB_BAP_OP_STATUS, 0x02);
    assert(cfg != NULL);
    assert(cfg->can_id == 0x17330F10u);
    static const uint8_t expect_cfg[6] = {0x03, 0x00, 0x0F, 0x00, 0x06, 0x04};
    assert(cfg->len == 6 && memcmp(cfg->payload, expect_cfg, 6) == 0);

    const DecodedBapMsg *flist = find_msg(msgs, n, 0x0F, MQB_BAP_OP_STATUS, 0x03);
    assert(flist != NULL);
    static const uint8_t expect_flist[8] = {0x38, 0x07, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xE0};
    assert(flist->len == 8 && memcmp(flist->payload, expect_flist, 8) == 0);

    const DecodedBapMsg *hb = find_msg(msgs, n, 0x0F, MQB_BAP_OP_STATUS, 0x04);
    assert(hb != NULL && hb->len >= 1);

    const DecodedBapMsg *setup = find_msg(msgs, n, 0x0F, MQB_BAP_OP_STATUS, 0x0E);
    assert(setup != NULL && setup->len == 3);
    assert(setup->payload[0] == 0xF1 && setup->payload[2] == 0x01);

    const DecodedBapMsg *opst = find_msg(msgs, n, 0x0F, MQB_BAP_OP_STATUS, 0x0F);
    assert(opst != NULL && opst->len == 1 && opst->payload[0] == 0x00);

    /* Non-BAP CAN IDs are ignored */
    uint8_t dummy[8] = {0};
    assert(!mqb_bap_on_can_tx(&st, 0x1B000073u, dummy, 8));
    assert(!mqb_bap_on_can_tx(&st, 0x17330A00u, dummy, 8)); /* OPS stays in rcd330_vip */
}

static void test_range_and_trip_encoding(void)
{
    MqbBapState st;
    CaptureLog log = {0};
    mqb_bap_init(&st, capture_cb, &log);

    mqb_bap_set_range(&st, 640);
    mqb_bap_set_trip(&st, 0, 1250, 95, 780, 64);
    mqb_bap_drain_outbox(&st, 64);

    DecodedBapMsg msgs[32];
    int n = decode_all_bap(&log, msgs, 32);

    const DecodedBapMsg *rng = find_msg(msgs, n, 0x0F, MQB_BAP_OP_STATUS, 0x16);
    assert(rng != NULL && rng->len == 6);
    assert(rng->payload[0] == 0x80 && rng->payload[1] == 0x02); /* LE16 640 */
    assert(rng->payload[2] == 0x00);                            /* km */
    assert(rng->payload[3] == 0xFF && rng->payload[4] == 0xFF);

    const DecodedBapMsg *trip = find_msg(msgs, n, 0x0F, MQB_BAP_OP_STATUS, 0x18);
    assert(trip != NULL && trip->len == 18);
    /* Verified 5532 0x5e806 offsets */
    uint16_t avg_cons = (uint16_t)(trip->payload[0] | (trip->payload[1] << 8));
    uint32_t dist = (uint32_t)trip->payload[6] | ((uint32_t)trip->payload[7] << 8) |
                    ((uint32_t)trip->payload[8] << 16) | ((uint32_t)trip->payload[9] << 24);
    uint32_t tmin = (uint32_t)trip->payload[11] | ((uint32_t)trip->payload[12] << 8) |
                    ((uint32_t)trip->payload[13] << 16) | ((uint32_t)trip->payload[14] << 24);
    uint16_t avg_spd = (uint16_t)(trip->payload[15] | (trip->payload[16] << 8));
    assert(avg_cons == 64);
    assert(trip->payload[3] == 0xFF && trip->payload[4] == 0xFF);
    assert(dist == 1250);
    assert(tmin == 95);
    assert(avg_spd == 780);
}

static void test_generic_setget_and_segmented_rx(void)
{
    MqbBapState st;
    CaptureLog log = {0};
    mqb_bap_init(&st, capture_cb, &log);

    /* Single-frame SetGet(0x09, 0x10, [0x01, 0x1E]) */
    uint8_t ext_val[2] = {0x01, 0x1E};
    send_asg_single(&st, 0x09, MQB_BAP_OP_SETGET, 0x10, ext_val, 2);
    mqb_bap_drain_outbox(&st, 32);

    DecodedBapMsg msgs[32];
    int n = decode_all_bap(&log, msgs, 32);
    const DecodedBapMsg *m = find_msg(msgs, n, 0x09, MQB_BAP_OP_STATUS, 0x10);
    assert(m != NULL && m->len == 2 && m->payload[0] == 0x01 && m->payload[1] == 0x1E);

    /* Subsequent Get(0x09, 0x10) returns persisted bytes */
    log.count = 0;
    send_asg_single(&st, 0x09, MQB_BAP_OP_GET, 0x10, NULL, 0);
    mqb_bap_drain_outbox(&st, 32);
    n = decode_all_bap(&log, msgs, 32);
    m = find_msg(msgs, n, 0x09, MQB_BAP_OP_STATUS, 0x10);
    assert(m != NULL && m->len == 2 && m->payload[0] == 0x01 && m->payload[1] == 0x1E);

    /* Multi-frame SetGet(0x0F, 0x10, 7 bytes) across 2 CAN frames */
    log.count = 0;
    uint8_t seg0[8] = {
        0x80, 0x07, /* ch 0, BAP payload_len = 7 */
        (uint8_t)((MQB_BAP_OP_SETGET << 4) | (0x0F >> 2)),
        (uint8_t)(((0x0F & 3) << 6) | 0x10),
        0xAA, 0xBB, 0xCC, 0xDD
    };
    uint8_t seg1[8] = { 0xC0, 0xEE, 0x11, 0x22, 0x00, 0x00, 0x00, 0x00 };
    assert(mqb_bap_on_can_tx(&st, 0x17330F00u, seg0, 8));
    assert(mqb_bap_on_can_tx(&st, 0x17330F00u, seg1, 4));
    mqb_bap_drain_outbox(&st, 32);
    n = decode_all_bap(&log, msgs, 32);
    m = find_msg(msgs, n, 0x0F, MQB_BAP_OP_STATUS, 0x10);
    static const uint8_t expect7[7] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0x11, 0x22};
    assert(m != NULL && m->len == 7 && memcmp(m->payload, expect7, 7) == 0);
}

static void test_malformed_segmented_rx_safety(void)
{
    MqbBapState st;
    CaptureLog log = {0};
    mqb_bap_init(&st, capture_cb, &log);

    /* 1. Oversized length 0x0FFF */
    uint8_t bad_big[8] = { 0x8F, 0xFF, 0x23, 0xD0, 1, 2, 3, 4 };
    assert(mqb_bap_on_can_tx(&st, 0x17330F00u, bad_big, 8));
    mqb_bap_drain_outbox(&st, 32);
    assert(log.count == 0);

    /* 2. Truncated start frame (dlc < 4) */
    uint8_t bad_short[2] = { 0x80, 0x09 };
    assert(mqb_bap_on_can_tx(&st, 0x17330F00u, bad_short, 2));
    assert(log.count == 0);

    /* 3. Bad continuation sequence nibble (skip seq 0, send seq 2) */
    uint8_t good_start[8] = {
        0x80, 0x07,
        (uint8_t)((MQB_BAP_OP_SETGET << 4) | (0x0F >> 2)),
        (uint8_t)(((0x0F & 3) << 6) | 0x10),
        1, 2, 3, 4
    };
    uint8_t bad_seq[8] = { 0xC2, 5, 6, 7, 0, 0, 0, 0 };
    assert(mqb_bap_on_can_tx(&st, 0x17330F00u, good_start, 8));
    assert(mqb_bap_on_can_tx(&st, 0x17330F00u, bad_seq, 4));
    mqb_bap_drain_outbox(&st, 32);
    assert(log.count == 0);

    /* 4. Stray continuation without active start */
    uint8_t stray[8] = { 0xD0, 1, 2, 3, 4, 5, 6, 7 };
    assert(mqb_bap_on_can_tx(&st, 0x17330F00u, stray, 8));
    mqb_bap_drain_outbox(&st, 32);
    assert(log.count == 0);

    /* 5. Subsequent valid segmented transfer still works cleanly */
    uint8_t ok_cont[8] = { 0xC0, 5, 6, 7, 0, 0, 0, 0 };
    assert(mqb_bap_on_can_tx(&st, 0x17330F00u, good_start, 8));
    assert(mqb_bap_on_can_tx(&st, 0x17330F00u, ok_cont, 4));
    mqb_bap_drain_outbox(&st, 32);
    DecodedBapMsg msgs[16];
    int n = decode_all_bap(&log, msgs, 16);
    const DecodedBapMsg *m = find_msg(msgs, n, 0x0F, MQB_BAP_OP_STATUS, 0x10);
    assert(m != NULL && m->len == 7 && m->payload[0] == 1 && m->payload[6] == 7);
}

static bool g_clock_called = false;
static uint8_t g_clk[6];
static void clock_cb(void *opaque, uint8_t y, uint8_t mo, uint8_t d,
                     uint8_t h, uint8_t mi, uint8_t s)
{
    (void)opaque;
    g_clock_called = true;
    g_clk[0] = y; g_clk[1] = mo; g_clk[2] = d;
    g_clk[3] = h; g_clk[4] = mi; g_clk[5] = s;
}

static void test_special_handlers_and_arrays(void)
{
    MqbBapState st;
    CaptureLog log = {0};
    mqb_bap_init(&st, capture_cb, &log);
    mqb_bap_set_clock_cb(&st, clock_cb, NULL);

    /* Trip reset: StartResult(0x0F, 0x11, [0x02]) zeroes Since Start (0x18) */
    mqb_bap_set_trip(&st, 0, 1250, 95, 780, 64);
    mqb_bap_drain_outbox(&st, 64);
    log.count = 0;

    uint8_t rst_mask[1] = {0x02};
    send_asg_single(&st, 0x0F, MQB_BAP_OP_SETGET, 0x11, rst_mask, 1);
    mqb_bap_drain_outbox(&st, 64);

    DecodedBapMsg msgs[32];
    int n = decode_all_bap(&log, msgs, 32);
    const DecodedBapMsg *res = find_msg(msgs, n, 0x0F, MQB_BAP_OP_STATUS, 0x11);
    assert(res != NULL && res->len == 1 && res->payload[0] == 0x02);
    const DecodedBapMsg *t0 = find_msg(msgs, n, 0x0F, MQB_BAP_OP_STATUS, 0x18);
    assert(t0 != NULL && t0->len == 18);
    assert(t0->payload[6] == 0 && t0->payload[7] == 0 && t0->payload[11] == 0);

    /* LSG 0x0E FctID 0x10 is Exterior Mirrors (sync/lower/fold): SetGet persists value */
    log.count = 0;
    uint8_t mir_set[1] = {0x05};
    send_asg_single(&st, 0x0E, MQB_BAP_OP_SETGET, 0x10, mir_set, 1);
    mqb_bap_drain_outbox(&st, 32);
    n = decode_all_bap(&log, msgs, 32);
    const DecodedBapMsg *mir = find_msg(msgs, n, 0x0E, MQB_BAP_OP_STATUS, 0x10);
    assert(mir != NULL && mir->len == 1 && mir->payload[0] == 0x05);

    /* LSG 0x0F FctID 0x20 OutdoorTemperature (0.1 C/F, unit, validity=1) + LSG 0x13:0x11 unit flip */
    log.count = 0;
    mqb_bap_set_outside_temp(&st, 28, 0);
    mqb_bap_drain_outbox(&st, 32);
    n = decode_all_bap(&log, msgs, 32);
    const DecodedBapMsg *ot = find_msg(msgs, n, 0x0F, MQB_BAP_OP_STATUS, 0x20);
    assert(ot != NULL && ot->len == 4);
    assert((int16_t)(ot->payload[0] | (ot->payload[1] << 8)) == 280);
    assert(ot->payload[2] == 0 && ot->payload[3] == 1);

    /* Negative temp in C */
    log.count = 0;
    mqb_bap_set_outside_temp(&st, -5, 0);
    mqb_bap_drain_outbox(&st, 32);
    n = decode_all_bap(&log, msgs, 32);
    ot = find_msg(msgs, n, 0x0F, MQB_BAP_OP_STATUS, 0x20);
    assert(ot != NULL && ot->len == 4);
    assert((int16_t)(ot->payload[0] | (ot->payload[1] << 8)) == -50);
    assert(ot->payload[2] == 0 && ot->payload[3] == 1);

    /* HMI switches TemperatureUnit (LSG 0x13:0x11 = 1 -> F) -> re-emits 0x0F:0x20 in 0.1 F */
    log.count = 0;
    uint8_t unit_f[1] = {0x01};
    send_asg_single(&st, 0x13, MQB_BAP_OP_SETGET, 0x11, unit_f, 1);
    mqb_bap_drain_outbox(&st, 32);
    n = decode_all_bap(&log, msgs, 32);
    ot = find_msg(msgs, n, 0x0F, MQB_BAP_OP_STATUS, 0x20);
    assert(ot != NULL && ot->len == 4);
    /* -5 C == 23.0 F == 230 tenths */
    assert((int16_t)(ot->payload[0] | (ot->payload[1] << 8)) == 230);
    assert(ot->payload[2] == 1 && ot->payload[3] == 1);
    /* Reset back to C for subsequent tests */
    mqb_bap_set_outside_temp(&st, 21, 0);
    mqb_bap_drain_outbox(&st, 32);

    /* GetArray on Start-Stop (0x27:0x10) & Personalization (0x0D:0x24):
     * 5532 0x5bd62 requires 5-byte header [asg_taid, total, mode, start, elements]
     * (7-byte when mode & 0x80 = 16-bit indexing). */
    log.count = 0;
    mqb_bap_set_start_stop(&st, 4, 0x34); /* Power consumption high */
    mqb_bap_drain_outbox(&st, 64);
    n = decode_all_bap(&log, msgs, 32);
    /* Must emit ChangedArray (op=5) on 0x27:0x10 so RH850 fetches updated reasons */
    assert(find_msg(msgs, n, 0x27, MQB_BAP_OP_STATUS_ACK, 0x10) != NULL);

    log.count = 0;
    uint8_t ga1[4] = {0x25, 0x00, 0x00, 0x04}; /* ASG=2, TAID=5, 8-bit mode */
    send_asg_single(&st, 0x27, MQB_BAP_OP_GET, 0x10, ga1, 4);
    uint8_t ga2[4] = {0x1A, 0x00, 0x00, 0x04}; /* ASG=1, TAID=A, 8-bit mode */
    send_asg_single(&st, 0x0D, MQB_BAP_OP_GET, 0x24, ga2, 4);
    uint8_t ga16[6] = {0x31, 0x80, 0x00, 0x00, 0x04, 0x00}; /* 16-bit indexing */
    send_asg_single(&st, 0x27, MQB_BAP_OP_GET, 0x11, ga16, 6);
    mqb_bap_drain_outbox(&st, 64);
    n = decode_all_bap(&log, msgs, 32);
    const DecodedBapMsg *sa1 = find_msg(msgs, n, 0x27, MQB_BAP_OP_STATUS, 0x10);
    const DecodedBapMsg *sa2 = find_msg(msgs, n, 0x0D, MQB_BAP_OP_STATUS, 0x24);
    const DecodedBapMsg *sa16 = find_msg(msgs, n, 0x27, MQB_BAP_OP_STATUS, 0x11);
    assert(sa1 != NULL && sa1->len == 7);
    assert(sa1->payload[0] == 0x25 && sa1->payload[1] == 1 && sa1->payload[2] == 0x00 &&
           sa1->payload[3] == 0x00 && sa1->payload[4] == 1 &&
           sa1->payload[5] == 0x01 && sa1->payload[6] == 0x34);
    assert(sa2 != NULL && sa2->len == 5 + 27);
    assert(sa2->payload[0] == 0x1A && sa2->payload[1] == 3 && sa2->payload[4] == 3);
    assert(memcmp(sa2->payload + 7, "Driver 1", 8) == 0);
    assert(sa16 != NULL && sa16->len >= 7 && sa16->payload[0] == 0x31 && sa16->payload[2] == 0x80);

    /* Clock SetGet: 0x11:0x10 = Date [year_2k, month, day], 0x11:0x11 = Time [hour, min, sec] */
    g_clock_called = false;
    uint8_t d_set[3] = {26, 12, 7};
    send_asg_single(&st, 0x11, MQB_BAP_OP_SETGET, 0x10, d_set, 3);
    assert(g_clock_called && g_clk[0] == 26 && g_clk[1] == 12 && g_clk[2] == 7);
    g_clock_called = false;
    uint8_t t_set[3] = {14, 35, 22};
    send_asg_single(&st, 0x11, MQB_BAP_OP_SETGET, 0x11, t_set, 3);
    assert(g_clock_called && g_clk[3] == 14 && g_clk[4] == 35 && g_clk[5] == 22);

    /* Verify FPA FSG_Setup bits [7:1] enabled, Climate s01[0] bit4 (0x10), Service status 2/3 & days clamp */
    log.count = 0;
    send_asg_single(&st, 0x17, MQB_BAP_OP_GET, 0x0E, NULL, 0);
    send_asg_single(&st, 0x01, MQB_BAP_OP_GET, 0x0E, NULL, 0);
    mqb_bap_set_service(&st, 15000, 3000, 0, 0); /* 3000 days clamped to 0x7ff; 0 -> status 3 */
    mqb_bap_set_climate(&st, 43, 44, 4, 0x0B, 2, 1); /* bit3 = Aux Heat -> LSG 0x03:0x14 */
    mqb_bap_drain_outbox(&st, 64);
    n = decode_all_bap(&log, msgs, 32);
    const DecodedBapMsg *fpa_s = find_msg(msgs, n, 0x17, MQB_BAP_OP_STATUS, 0x0E);
    assert(fpa_s != NULL && (fpa_s->payload[0] & 0xFEu) == 0xFEu);
    const DecodedBapMsg *c01_s = find_msg(msgs, n, 0x01, MQB_BAP_OP_STATUS, 0x0E);
    assert(c01_s != NULL && (c01_s->payload[0] & 0x10u) != 0 && (c01_s->payload[0] & 0x0fu) == 2);
    const DecodedBapMsg *svc_od = find_msg(msgs, n, 0x12, MQB_BAP_OP_STATUS, 0x13);
    const DecodedBapMsg *svc_ok = find_msg(msgs, n, 0x12, MQB_BAP_OP_STATUS, 0x12);
    const DecodedBapMsg *svc_ik = find_msg(msgs, n, 0x12, MQB_BAP_OP_STATUS, 0x10);
    assert(svc_ok != NULL && svc_ok->payload[0] == 0x20); /* status=2 regular */
    assert(svc_od != NULL && svc_od->payload[0] == 0x02 &&
           (uint16_t)(svc_od->payload[1] | (svc_od->payload[2] << 8)) == 0x7ffu);
    assert(svc_ik != NULL && svc_ik->payload[0] == 0x30); /* status=3 overdue */
    const DecodedBapMsg *aux_h = find_msg(msgs, n, 0x03, MQB_BAP_OP_STATUS, 0x14);
    assert(aux_h != NULL && aux_h->len == 1 && aux_h->payload[0] == 0x01);

    /* CAR_WARN validation and TPMS clear on NONE */
    assert(!mqb_bap_set_warning_preset(&st, "bogus_preset"));
    assert(mqb_bap_set_warning_preset(&st, "tpms"));
    assert(st.tpms_status == 1);
    assert(mqb_bap_set_warning_preset(&st, "NONE"));
    assert(st.tpms_status == 0);

    /* Factory Reset (0x07:0x17 StartResult) restores modified setting to default */
    uint8_t custom[2] = {0x01, 0x77};
    send_asg_single(&st, 0x09, MQB_BAP_OP_SETGET, 0x10, custom, 2);
    mqb_bap_drain_outbox(&st, 32);
    log.count = 0;
    uint8_t fr[2] = {0x00, 0x00};
    send_asg_single(&st, 0x07, MQB_BAP_OP_SETGET, 0x17, fr, 2);
    mqb_bap_drain_outbox(&st, 64);
    n = decode_all_bap(&log, msgs, 32);
    const DecodedBapMsg *fr_res = find_msg(msgs, n, 0x07, MQB_BAP_OP_STATUS, 0x17);
    assert(fr_res != NULL && fr_res->len == 2);

    log.count = 0;
    send_asg_single(&st, 0x09, MQB_BAP_OP_GET, 0x10, NULL, 0);
    mqb_bap_drain_outbox(&st, 32);
    n = decode_all_bap(&log, msgs, 32);
    const DecodedBapMsg *ext_after = find_msg(msgs, n, 0x09, MQB_BAP_OP_STATUS, 0x10);
    assert(ext_after != NULL && ext_after->payload[1] != 0x77);
}

static void test_live_drive_and_outbox_pacing(void)
{
    MqbBapState st;
    CaptureLog log = {0};
    mqb_bap_init(&st, capture_cb, &log);

    /* Startup handshake across 24 LSGs generates > 12 frames; verify pacing */
    mqb_bap_start_all(&st);
    int sent1 = mqb_bap_drain_outbox(&st, 12);
    assert(sent1 == 12);
    assert(log.count == 12);
    int total = sent1;
    while (true) {
        int k = mqb_bap_drain_outbox(&st, 12);
        if (k == 0) {
            break;
        }
        assert(k <= 12);
        total += k;
    }
    assert(total > 50);

    /* Live drive integrator */
    mqb_bap_set_range(&st, 500);
    mqb_bap_set_trip(&st, 0, 100, 10, 600, 65);
    mqb_bap_drain_outbox(&st, 64);
    log.count = 0;

    mqb_bap_set_live_drive(&st, true);
    /* 8 ticks * 0.5s = 4s at 180 km/h => 0.2 km = 2 tenths of km */
    for (int i = 0; i < 8; i++) {
        mqb_bap_tick_500ms(&st, 180, 3200, 21);
    }
    mqb_bap_drain_outbox(&st, 128);
    DecodedBapMsg msgs[64];
    int n = decode_all_bap(&log, msgs, 64);
    const DecodedBapMsg *t0 = find_msg(msgs, n, 0x0F, MQB_BAP_OP_STATUS, 0x18);
    assert(t0 != NULL && t0->len == 18);
    uint32_t dist = (uint32_t)t0->payload[6] | ((uint32_t)t0->payload[7] << 8) |
                    ((uint32_t)t0->payload[8] << 16) | ((uint32_t)t0->payload[9] << 24);
    assert(dist > 100);

    /* High-level setters produce expected frames */
    log.count = 0;
    mqb_bap_set_warning_preset(&st, "low_fuel");
    mqb_bap_set_start_stop(&st, 2, 1);
    mqb_bap_set_service(&st, 14500, 320, 29500, 680);
    mqb_bap_set_climate(&st, 43, 44, 4, 0x03, 2, 1);
    mqb_bap_set_fpa(&st, 3);
    mqb_bap_drain_outbox(&st, 128);
    n = decode_all_bap(&log, msgs, 64);
    assert(find_msg(msgs, n, 0x07, MQB_BAP_OP_STATUS, 0x10) != NULL);
    assert(find_msg(msgs, n, 0x27, MQB_BAP_OP_STATUS, 0x13) != NULL);
    assert(find_msg(msgs, n, 0x12, MQB_BAP_OP_STATUS, 0x12) != NULL);
    assert(find_msg(msgs, n, 0x01, MQB_BAP_OP_STATUS, 0x1B) != NULL);
    assert(find_msg(msgs, n, 0x17, MQB_BAP_OP_STATUS, 0x11) != NULL);
}

int main(void)
{
    test_0b3d_and_0b3c();
    test_handshake_and_rom_config();
    test_range_and_trip_encoding();
    test_generic_setget_and_segmented_rx();
    test_malformed_segmented_rx_safety();
    test_special_handlers_and_arrays();
    test_live_drive_and_outbox_pacing();
    printf("ALL MQB BAP ENGINE TESTS PASSED\n");
    return 0;
}

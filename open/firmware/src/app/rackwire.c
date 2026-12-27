/* SPDX-License-Identifier: GPL-3.0-only */
/* The rack protocol's two wires on the FM-1, USB (usb.c) and Bluetooth (ble_fm1.c): a reply goes where its request
 * came from (rk_from), a push to every link that subscribed (rk_subs). After rackproto.c. */
static void rk_wire_reply(const uint8_t *p, uint32_t n)
{
    if (rk_from)
        (void)bt_sysex(p, n, 0);                   /* (ed_service left room for it) */
    else
        (void)ota_wire_send(p, n);
}

/* never waits. Both links have room or neither gets it (a frame sent again would reach one of them twice); one that
 * has had none for a second while the other listens is let go: its app subscribes again */
static int rk_wire_push(const uint8_t *p, uint32_t n)
{
    static uint32_t since[2];
    static uint8_t full[2];
    int on[2], room[2], k;
    on[0] = rk_subs[0] && usb.config && !usb.suspended;
    on[1] = rk_subs[1] && bt_midi;
    room[0] = SXQ - (so_w - so_r) >= (n + 2u) / 3u;
    room[1] = BSQ - (bs_w - bs_r) >= (n + 2u) / 3u + BS_REPLY;
    if (!on[0] && !on[1])
        return -1;
    for (k = 0; k < 2; k++) {
        if (!on[k] || room[k]) {
            full[k] = 0;
            continue;
        }
        if (!full[k]) {
            full[k] = 1;
            since[k] = fm1_ms;
        } else if (on[!k] && fm1_ms - since[k] > 1000u)
            rk_drop((uint32_t)k);
    }
    if (full[0] || full[1])
        return -1;
    if (on[0])
        (void)ota_wire_send(p, n);
    if (on[1])
        (void)bt_sysex(p, n, BS_REPLY);
    return 0;
}

static void bt_rack_service(void)                 /* the main loop: Bluetooth's requests, in the order they came */
{
    const uint8_t *q;
    uint32_t n, i;
    if (bt_gone) {
        bt_gone = 0;
        rk_drop(1);
    }
    while (bt_reply_room() && (q = bt_request(&n)) != 0) {
        uint8_t f[BRQ_LEN];
        for (i = 0; i < n; i++)
            f[i] = q[i];
        bt_request_done();
        rk_from = 1;
        rk_handle(f, n);
        rk_from = 0;
    }
}

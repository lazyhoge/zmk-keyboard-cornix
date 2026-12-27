/*
 * Copyright (c) 2026 The Cornix keymap authors
 * SPDX-License-Identifier: MIT
 *
 * Keep ZMK advertising for the active profile's host after some other host connects.
 *
 * ZMK advertises while the active profile's host is not connected. The advertising is undirected, so any
 * bonded host in range may answer it. When the one that connects is not the active profile's host (a phone
 * on another profile, typically), ZMK starts advertising again from inside its connected callback
 * (app/src/ble.c, connected() -> update_advertising()).
 *
 * With CONFIG_BT_EXT_ADV and a controller that has extended advertising, that call is too early. Zephyr
 * clears the advertiser's "enabled" flag only when it handles the controller's Advertising Set Terminated
 * event, which comes after the connection event whose callbacks we are in (subsys/bluetooth/host/hci_core.c
 * clears it at connection time only for legacy advertising). bt_le_adv_start() therefore returns -EALREADY,
 * ZMK logs "Advertising failed to start (err -120)" and does not try again until a profile is selected or a
 * host connects or disconnects. Until then the active profile's host cannot find the keyboard: after the
 * computer reboots, the phone connects first and the computer's login screen gets no keyboard.
 *
 * So, a moment after every host connection, ask ZMK to bring its advertising in line again. By then the
 * flag is cleared. update_advertising() does nothing when the state is already what ZMK wants.
 *
 * Remove this when ZMK retries by itself (or defers the restart until the advertising set has terminated).
 */

#include <errno.h>

#include <zephyr/bluetooth/addr.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

/* Defined in ZMK's app/src/ble.c without a declaration in any header. If ZMK makes it static or renames
 * it, the link fails here, which is the signal to revisit this file. */
int update_advertising(void);

/* The Advertising Set Terminated event follows the connection event immediately; this only has to be
 * longer than the time the Bluetooth RX thread needs to get to it. */
#define REARM_DELAY K_MSEC(200)
#define REARM_TRIES 5

static uint8_t tries_left;

static void rearm_work_cb(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(rearm_work, rearm_work_cb);

static void rearm_work_cb(struct k_work *work) {
    ARG_UNUSED(work);

    int err = update_advertising();
    if (err == -EALREADY && tries_left > 0) {
        tries_left--;
        k_work_reschedule(&rearm_work, REARM_DELAY);
    } else if (err) {
        LOG_WRN("Advertising not restored after a host connected (err %d)", err);
    }
}

static void connected(struct bt_conn *conn, uint8_t conn_err) {
    struct bt_conn_info info;

    if (conn_err || bt_conn_get_info(conn, &info) || info.role != BT_CONN_ROLE_PERIPHERAL) {
        return;
    }

    char addr[BT_ADDR_LE_STR_LEN];
    bt_addr_le_to_str(bt_conn_get_dst(conn), addr, sizeof(addr));
    LOG_INF("Host connected: %s", addr);

    tries_left = REARM_TRIES;
    k_work_reschedule(&rearm_work, REARM_DELAY);
}

BT_CONN_CB_DEFINE(cornix_adv_rearm_conn_cb) = {
    .connected = connected,
};

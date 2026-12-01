/*
 * SPDX-License-Identifier: MIT
 *
 * Sends LANG2 (eisu) whenever the output endpoint changes: another Bluetooth profile is selected,
 * the host reconnects, or the output moves between USB and Bluetooth. Input therefore always
 * starts in alphanumeric mode.
 *
 * This is a listener rather than a key in the bt_ble macro, because a key sent while the host is
 * still connecting is dropped.
 */

#include <zephyr/kernel.h>
#include <zephyr/bluetooth/conn.h>

#include <dt-bindings/zmk/keys.h>
#include <zmk/ble.h>
#include <zmk/endpoints.h>
#include <zmk/event_manager.h>
#include <zmk/events/endpoint_changed.h>
#include <zmk/events/keycode_state_changed.h>
#include <zmk/events/usb_conn_state_changed.h>

// Lets a chain of changes (bt_ble: OUT_BLE, then BT_SEL) settle into one key press.
#define SETTLE_MS 200
// Time a host needs after encryption / USB enumeration before it accepts key input. A guess.
#define HOST_READY_MS 1500
#define POLL_MS 200
#define TAP_MS 30

// Everything below runs on the system work queue, so no locking is needed.
static bool fresh_link; // the BLE link was seen before it was encrypted
static bool pressed;
static int64_t usb_changed_at;

static void eisu_work_cb(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(eisu_work, eisu_work_cb);

static bool ble_is_encrypted(void) {
    struct bt_conn *conn = zmk_ble_active_profile_conn();
    if (conn == NULL) {
        return false;
    }
    bool encrypted = bt_conn_get_security(conn) >= BT_SECURITY_L2;
    bt_conn_unref(conn);
    return encrypted;
}

static void set_eisu(bool state) {
    pressed = state;
    raise_zmk_keycode_state_changed_from_encoded(LANG2, state, k_uptime_get());
}

static void eisu_work_cb(struct k_work *work) {
    if (pressed) {
        set_eisu(false);
        return;
    }

    switch (zmk_endpoint_get_selected().transport) {
    case ZMK_TRANSPORT_NONE:
        return;

    case ZMK_TRANSPORT_BLE:
        if (!ble_is_encrypted()) {
            fresh_link = true;
            k_work_reschedule(&eisu_work, K_MSEC(POLL_MS));
            return;
        }
        if (fresh_link) {
            fresh_link = false;
            k_work_reschedule(&eisu_work, K_MSEC(HOST_READY_MS));
            return;
        }
        break;

    case ZMK_TRANSPORT_USB: {
        int64_t remaining = usb_changed_at + HOST_READY_MS - k_uptime_get();
        if (remaining > 0) {
            k_work_reschedule(&eisu_work, K_MSEC(remaining));
            return;
        }
        break;
    }
    }

    set_eisu(true);
    k_work_reschedule(&eisu_work, K_MSEC(TAP_MS));
}

static int eisu_listener(const zmk_event_t *eh) {
    if (as_zmk_usb_conn_state_changed(eh) != NULL) {
        usb_changed_at = k_uptime_get();
        return ZMK_EV_EVENT_BUBBLE;
    }

    const struct zmk_endpoint_changed *ev = as_zmk_endpoint_changed(eh);
    if (ev == NULL) {
        return ZMK_EV_EVENT_BUBBLE;
    }

    if (pressed) {
        set_eisu(false);
    }
    fresh_link = ev->endpoint.transport == ZMK_TRANSPORT_BLE && !ble_is_encrypted();

    if (ev->endpoint.transport == ZMK_TRANSPORT_NONE) {
        k_work_cancel_delayable(&eisu_work);
    } else {
        k_work_reschedule(&eisu_work, K_MSEC(SETTLE_MS));
    }
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(eisu_on_endpoint_change, eisu_listener);
ZMK_SUBSCRIPTION(eisu_on_endpoint_change, zmk_endpoint_changed);
ZMK_SUBSCRIPTION(eisu_on_endpoint_change, zmk_usb_conn_state_changed);

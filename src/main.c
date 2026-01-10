/*
 * Blank Zephyr application entrypoint.
 *
 * Start small; build up drivers/threads as needed.
 */

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/hci.h>

#include <string.h>

static void on_connected(struct bt_conn *conn, uint8_t err)
{
	if (err) {
		printk("BLE: connection failed (err %u)\n", err);
		return;
	}

	printk("BLE: connected\n");
}

static void on_disconnected(struct bt_conn *conn, uint8_t reason)
{
	ARG_UNUSED(conn);
	printk("BLE: disconnected (reason %u)\n", reason);
}

static struct bt_conn_cb conn_callbacks = {
	.connected = on_connected,
	.disconnected = on_disconnected,
};

int main(void)
{
	int err;

	printk("dorn-driver-application: booted\n");

	bt_conn_cb_register(&conn_callbacks);

	printk("BLE: enabling...\n");
	err = bt_enable(NULL);
	if (err) {
		printk("BLE: bt_enable failed (err %d)\n", err);
		return 0;
	}
	printk("BLE: ready\n");

	/* Minimal advertising data: general discoverable + BR/EDR not supported. */
	const struct bt_data ad[] = {
		BT_DATA_BYTES(BT_DATA_FLAGS, (BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR)),
	};

	/* Put the device name in scan response so centrals can display it. */
	const char *name = bt_get_name();
	const struct bt_data sd[] = {
		BT_DATA(BT_DATA_NAME_COMPLETE, name, strlen(name)),
	};

	/* Start connectable advertising using the configured device name. */
	printk("BLE: advertising (connectable, name)\n");
	static const struct bt_le_adv_param adv_param[] =
		BT_LE_ADV_PARAM(BT_LE_ADV_OPT_CONN,
				BT_GAP_ADV_FAST_INT_MIN_2,
				BT_GAP_ADV_FAST_INT_MAX_2,
				NULL);

	err = bt_le_adv_start(adv_param, ad, ARRAY_SIZE(ad), sd, ARRAY_SIZE(sd));
	if (err) {
		printk("BLE: advertising failed to start (err %d)\n", err);
		return 0;
	}

	while (true) {
		k_sleep(K_SECONDS(1));
	}

	return 0;
}



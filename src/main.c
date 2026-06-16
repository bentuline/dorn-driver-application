/*
 * Blank Zephyr application entrypoint.
 *
 * Start small; build up drivers/threads as needed.
 */

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/hci.h>
#include <zephyr/bluetooth/uuid.h>

#include <stdio.h>
#include <string.h>

#include "command.h"
#include "protocol.h"

/*
 * Custom GATT service:
 * - Command characteristic: Write + Notify
 * - Response characteristic: Read + Notify
 *
 * UUIDs are arbitrary 128-bit values; change as desired.
 */
#define BT_UUID_DORN_SERVICE_VAL \
	BT_UUID_128_ENCODE(0x6f9a3f20, 0x3f2e, 0x4b0e, 0x9b62, 0x6e2c11a2b9d1)
#define BT_UUID_DORN_CMD_VAL \
	BT_UUID_128_ENCODE(0x6f9a3f21, 0x3f2e, 0x4b0e, 0x9b62, 0x6e2c11a2b9d1)
#define BT_UUID_DORN_RSP_VAL \
	BT_UUID_128_ENCODE(0x6f9a3f22, 0x3f2e, 0x4b0e, 0x9b62, 0x6e2c11a2b9d1)

static struct bt_uuid_128 dorn_service_uuid = BT_UUID_INIT_128(BT_UUID_DORN_SERVICE_VAL);
static struct bt_uuid_128 dorn_cmd_uuid = BT_UUID_INIT_128(BT_UUID_DORN_CMD_VAL);
static struct bt_uuid_128 dorn_rsp_uuid = BT_UUID_INIT_128(BT_UUID_DORN_RSP_VAL);

static uint8_t rsp_buf[64] = "READY";
static size_t rsp_len = 5;

enum dorn_attr_index {
	DORN_ATTR_SVC = 0,
	DORN_ATTR_CMD_CHRC,
	DORN_ATTR_CMD_VAL,
	DORN_ATTR_CMD_CCC,
	DORN_ATTR_RSP_CHRC,
	DORN_ATTR_RSP_VAL,
	DORN_ATTR_RSP_CCC,
};

static ssize_t rsp_read(struct bt_conn *conn, const struct bt_gatt_attr *attr, void *buf,
			uint16_t len, uint16_t offset);
static ssize_t cmd_write(struct bt_conn *conn, const struct bt_gatt_attr *attr,
			 const void *buf, uint16_t len, uint16_t offset, uint8_t flags);

BT_GATT_SERVICE_DEFINE(dorn_svc,
	BT_GATT_PRIMARY_SERVICE(&dorn_service_uuid),

	BT_GATT_CHARACTERISTIC(&dorn_cmd_uuid.uuid,
			       BT_GATT_CHRC_WRITE | BT_GATT_CHRC_NOTIFY,
			       BT_GATT_PERM_WRITE,
			       NULL, cmd_write, NULL),
	BT_GATT_CCC(NULL, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),

	BT_GATT_CHARACTERISTIC(&dorn_rsp_uuid.uuid,
			       BT_GATT_CHRC_READ | BT_GATT_CHRC_NOTIFY,
			       BT_GATT_PERM_READ,
			       rsp_read, NULL, NULL),
	BT_GATT_CCC(NULL, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE)
);

static ssize_t rsp_read(struct bt_conn *conn, const struct bt_gatt_attr *attr, void *buf,
			uint16_t len, uint16_t offset)
{
	return bt_gatt_attr_read(conn, attr, buf, len, offset, rsp_buf, rsp_len);
}

static ssize_t cmd_write(struct bt_conn *conn, const struct bt_gatt_attr *attr,
			 const void *buf, uint16_t len, uint16_t offset, uint8_t flags)
{
	ARG_UNUSED(conn);
	ARG_UNUSED(attr);
	ARG_UNUSED(flags);

	if (offset != 0U) {
		return BT_GATT_ERR(BT_ATT_ERR_INVALID_OFFSET);
	}

	/* Decode + execute the command; serialise the response for clients. */
	DornResponse response = {0};
	(void)Command_Process(buf, len, &response);

	size_t out_len = 0;
	Error error = Protocol_EncodeResponse(&response, rsp_buf, sizeof(rsp_buf), &out_len);

	if (error != Error_None) {
		return BT_GATT_ERR(BT_ATT_ERR_UNLIKELY);
	}
	rsp_len = out_len;

	printk("BLE: cmd op=0x%02x (%u bytes) -> status=0x%02x\n", response.opcode, len,
	       response.status);

	/* Notify subscribers of the new response value. */
	(void)bt_gatt_notify(NULL, &dorn_svc.attrs[DORN_ATTR_RSP_VAL], rsp_buf, rsp_len);

	return len;
}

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

	/* Failsafe: never leave the motor running without a controlling link. */
	if (Command_Stop() != Error_None) {
		printk("BLE: failsafe stop failed\n");
	}
}

static struct bt_conn_cb conn_callbacks = {
	.connected = on_connected,
	.disconnected = on_disconnected,
};

int main(void)
{
	int err;

	printk("dorn-driver-application: booted\n");

	/* Bring up the motor (stopped) and command dispatch before advertising. */
	if (Command_Initialize() != Error_None) {
		printk("command init failed\n");
	}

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
		BT_DATA_BYTES(BT_DATA_UUID128_ALL, BT_UUID_DORN_SERVICE_VAL),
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



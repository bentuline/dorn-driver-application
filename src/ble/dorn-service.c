/**
 * @file dorn-service.c
 * @brief Implementation of the dorn BLE GATT transport.
 */

#include <string.h>

#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/hci.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/util.h>

#include "dorn-command.h"
#include "dorn-service.h"
#include "dorn-protocol.h"

/** @brief 128-bit UUID for the dorn primary service. */
#define BT_UUID_DORN_SERVICE_VAL \
	BT_UUID_128_ENCODE(0x6f9a3f20, 0x3f2e, 0x4b0e, 0x9b62, 0x6e2c11a2b9d1)

/** @brief 128-bit UUID for the command (write) characteristic. */
#define BT_UUID_DORN_COMMAND_VAL \
	BT_UUID_128_ENCODE(0x6f9a3f21, 0x3f2e, 0x4b0e, 0x9b62, 0x6e2c11a2b9d1)

/** @brief 128-bit UUID for the response (read/notify) characteristic. */
#define BT_UUID_DORN_RESPONSE_VAL \
	BT_UUID_128_ENCODE(0x6f9a3f22, 0x3f2e, 0x4b0e, 0x9b62, 0x6e2c11a2b9d1)

/** @brief Response buffer capacity (a full protocol response plus headroom). */
#define DORN_SERVICE_RESPONSE_BYTES PROTOCOL_RESPONSE_MAX_BYTES

/** @brief Indices of attributes within the GATT service definition. */
typedef enum {

	DornAttr_Service = 0,
	DornAttr_CommandCharacteristic,
	DornAttr_CommandValue,
	DornAttr_CommandCcc,
	DornAttr_ResponseCharacteristic,
	DornAttr_ResponseValue,
	DornAttr_ResponseCcc,
	DORN_ATTR_COUNT

} DornServiceAttr;

/** @brief Service UUID storage. */
static struct bt_uuid_128 _serviceUuid = BT_UUID_INIT_128(BT_UUID_DORN_SERVICE_VAL);

/** @brief Command characteristic UUID storage. */
static struct bt_uuid_128 _commandUuid = BT_UUID_INIT_128(BT_UUID_DORN_COMMAND_VAL);

/** @brief Response characteristic UUID storage. */
static struct bt_uuid_128 _responseUuid = BT_UUID_INIT_128(BT_UUID_DORN_RESPONSE_VAL);

/** @brief Latest serialised response, returned on read and via notify. */
static uint8_t _responseBuffer[DORN_SERVICE_RESPONSE_BYTES] = "READY";

/** @brief Valid length of @ref _responseBuffer. */
static size_t _responseLength = sizeof("READY") - 1U;

static ssize_t DornService_ResponseRead(struct bt_conn *conn,
	const struct bt_gatt_attr *attr,
	void *buffer,
	uint16_t length,
	uint16_t offset);

static ssize_t DornService_CommandWrite(struct bt_conn *conn,
	const struct bt_gatt_attr *attr,
	const void *buffer,
	uint16_t length,
	uint16_t offset,
	uint8_t flags);

BT_GATT_SERVICE_DEFINE(_dornService,
	BT_GATT_PRIMARY_SERVICE(&_serviceUuid),

	BT_GATT_CHARACTERISTIC(&_commandUuid.uuid,
			       BT_GATT_CHRC_WRITE | BT_GATT_CHRC_NOTIFY,
			       BT_GATT_PERM_WRITE,
			       NULL, DornService_CommandWrite, NULL),
	BT_GATT_CCC(NULL, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),

	BT_GATT_CHARACTERISTIC(&_responseUuid.uuid,
			       BT_GATT_CHRC_READ | BT_GATT_CHRC_NOTIFY,
			       BT_GATT_PERM_READ,
			       DornService_ResponseRead, NULL, NULL),
	BT_GATT_CCC(NULL, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE)
);

/**
 * @brief GATT read handler for the response characteristic.
 * @param conn The connection.
 * @param attr The attribute being read.
 * @param buffer Destination for the read.
 * @param length Maximum bytes to read.
 * @param offset Read offset.
 * @return ssize_t Number of bytes read, or a negative GATT error.
 */
static ssize_t DornService_ResponseRead(struct bt_conn *conn,
	const struct bt_gatt_attr *attr,
	void *buffer,
	uint16_t length,
	uint16_t offset)
{
	return bt_gatt_attr_read(conn, attr, buffer, length, offset, _responseBuffer,
				 _responseLength);
}

/**
 * @brief GATT write handler for the command characteristic.
 *
 * Forwards the written bytes to the command layer, serialises the response,
 * and notifies subscribers.
 *
 * @param conn The connection (unused).
 * @param attr The attribute being written (unused).
 * @param buffer The written command bytes.
 * @param length Number of bytes written.
 * @param offset Write offset (only 0 is accepted).
 * @param flags Write flags (unused).
 * @return ssize_t Number of bytes consumed, or a negative GATT error.
 */
static ssize_t DornService_CommandWrite(struct bt_conn *conn,
	const struct bt_gatt_attr *attr,
	const void *buffer,
	uint16_t length,
	uint16_t offset,
	uint8_t flags)
{
	(void)conn;
	(void)attr;
	(void)flags;

	if (offset != 0U) {
		return BT_GATT_ERR(BT_ATT_ERR_INVALID_OFFSET);
	}

	DornResponse response = {0};

	(void)DornCommand_Process(buffer, length, &response);

	size_t responseLength = 0;
	DornError error =
		DornProtocol_EncodeResponse(&response, _responseBuffer, sizeof(_responseBuffer),
					&responseLength);

	if (error != DornError_None) {
		return BT_GATT_ERR(BT_ATT_ERR_UNLIKELY);
	}

	_responseLength = responseLength;

	printk("BLE: cmd op=0x%02x (%u bytes) -> status=0x%02x\n", response.opcode, length,
	       response.status);

	(void)bt_gatt_notify(NULL, &_dornService.attrs[DornAttr_ResponseValue], _responseBuffer,
			     _responseLength);

	return length;
}

/**
 * @brief Connection-established callback.
 * @param conn The connection (unused).
 * @param connectionError 0 on success, otherwise an HCI error.
 */
static void DornService_OnConnected(struct bt_conn *conn, uint8_t connectionError)
{
	(void)conn;

	if (connectionError != 0U) {
		printk("BLE: connection failed (err %u)\n", connectionError);
		return;
	}

	printk("BLE: connected\n");
}

/**
 * @brief Disconnection callback; stops the motor as a failsafe.
 * @param conn The connection (unused).
 * @param reason The HCI disconnect reason.
 */
static void DornService_OnDisconnected(struct bt_conn *conn, uint8_t reason)
{
	(void)conn;

	printk("BLE: disconnected (reason %u)\n", reason);

	/* Failsafe: never leave the motor running without a controlling link. */
	if (DornCommand_Stop() != DornError_None) {
		printk("BLE: failsafe stop failed\n");
	}
}

/** @brief Connection callback registration. */
static struct bt_conn_cb _connectionCallbacks = {
	.connected = DornService_OnConnected,
	.disconnected = DornService_OnDisconnected,
};

DornError DornService_Start(void)
{
	bt_conn_cb_register(&_connectionCallbacks);

	printk("BLE: enabling...\n");

	int enableResult = bt_enable(NULL);

	if (enableResult != 0) {
		printk("BLE: bt_enable failed (err %d)\n", enableResult);
		return DornError_Hardware;
	}

	printk("BLE: ready\n");

	/* General discoverable, BR/EDR not supported, advertise the service UUID. */
	const struct bt_data advertisingData[] = {
		BT_DATA_BYTES(BT_DATA_FLAGS, (BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR)),
		BT_DATA_BYTES(BT_DATA_UUID128_ALL, BT_UUID_DORN_SERVICE_VAL),
	};

	/* Device name in scan response so centrals can display it. */
	const char *deviceName = bt_get_name();
	const struct bt_data scanResponse[] = {
		BT_DATA(BT_DATA_NAME_COMPLETE, deviceName, strlen(deviceName)),
	};

	static const struct bt_le_adv_param advertisingParameters[] =
		BT_LE_ADV_PARAM(BT_LE_ADV_OPT_CONN,
				BT_GAP_ADV_FAST_INT_MIN_2,
				BT_GAP_ADV_FAST_INT_MAX_2,
				NULL);

	printk("BLE: advertising (connectable, name)\n");

	int advertisingResult = bt_le_adv_start(advertisingParameters, advertisingData,
						ARRAY_SIZE(advertisingData), scanResponse,
						ARRAY_SIZE(scanResponse));

	if (advertisingResult != 0) {
		printk("BLE: advertising failed to start (err %d)\n", advertisingResult);
		return DornError_Hardware;
	}

	return DornError_None;
}

/**
 * @file dorn-service.h
 * @brief BLE GATT transport for the dorn motor driver.
 *
 * Owns the custom GATT service (command + response characteristics),
 * connection callbacks, and advertising. Incoming command writes are forwarded
 * to the command layer; responses are serialised back and notified.
 */

#ifndef DORN_SERVICE_H
#define DORN_SERVICE_H

#include "dorn-error.h"

/**
 * @brief Enable Bluetooth, register callbacks, and start connectable advertising.
 *
 * The GATT service is registered statically at link time; this brings the link
 * up. Call once after DornCommand_Initialize().
 *
 * @return DornError_None on success, DornError_Hardware if the BLE stack or advertising
 *         fails to start.
 */
DornError DornService_Start(void);

#endif /* DORN_SERVICE_H */

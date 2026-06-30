/**
 * @file main.c
 * @brief dorn-driver-application entry point.
 *
 * Brings up the motor (stopped) and command dispatch, then starts the BLE GATT
 * transport and idles. All behaviour lives in the dorn modules; main() only
 * wires them together.
 */

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

#include "dorn-command.h"
#include "dorn-service.h"

/** @brief Idle heartbeat period, in seconds. */
#define MAIN_IDLE_PERIOD_SECONDS 1

int main(void)
{
	printk("dorn-driver-application: booted\n");

	/* Bring up the motor (stopped) and command dispatch before advertising. */
	if (DornCommand_Initialize() != DornError_None) {
		printk("command init failed\n");
	}

	if (DornService_Start() != DornError_None) {
		printk("BLE service failed to start\n");
		return 0;
	}

	while (true) {
		k_sleep(K_SECONDS(MAIN_IDLE_PERIOD_SECONDS));
	}

	return 0;
}

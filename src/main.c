/*
 * Blank Zephyr application entrypoint.
 *
 * Start small; build up drivers/threads as needed.
 */

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

int main(void)
{
	printk("dorn-driver-application: booted\n");

	while (true) {
		k_sleep(K_SECONDS(1));
	}

	return 0;
}



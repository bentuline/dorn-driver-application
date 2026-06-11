/*
 * dorn command dispatch.
 *
 * Bridges the wire protocol to the motor: decodes a request, performs the
 * action (driving the motor, scheduling a timed auto-stop, reporting status)
 * and fills in the response. This is where MOVE_DISTANCE is rejected as
 * unsupported until the encoder lands.
 */

#ifndef DORN_COMMAND_H_
#define DORN_COMMAND_H_

#include <stddef.h>
#include <stdint.h>

#include "protocol.h"

/* Initialise dispatch state (config defaults, run timer, stop work). */
void command_init(void);

/*
 * Decode and execute a raw request, always producing a response.
 * Decode failures are reflected as the corresponding error status.
 */
void command_process(const uint8_t *req, size_t req_len, struct dorn_rsp *rsp);

/*
 * Immediately stop the motor and cancel any pending timed run. Safe to call
 * from connection callbacks; used as the BLE-disconnect failsafe.
 */
void command_stop(void);

#endif /* DORN_COMMAND_H_ */

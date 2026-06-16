/**
 * @file command.h
 * @brief dorn command dispatch.
 *
 * Bridges the wire protocol to the motor: decodes a request, performs the
 * action (driving the motor, scheduling a timed auto-stop, reporting status)
 * and fills in the response. MoveDistance is rejected as unsupported until the
 * encoder lands.
 */

#ifndef COMMAND_H
#define COMMAND_H

#include <stddef.h>
#include <stdint.h>

#include "dorn-error.h"
#include "protocol.h"

/**
 * @brief Initialise dispatch state (config defaults, run timer, persistence).
 * @return Error_None on success, otherwise a motor initialisation error.
 */
Error Command_Initialize(void);

/**
 * @brief Decode and execute a raw request, producing a response.
 *
 * Decode failures are reflected as the corresponding error status in the
 * response.
 *
 * @param request The raw request bytes (may be NULL only if requestLength 0).
 * @param requestLength Number of request bytes.
 * @param response Output response (must not be NULL).
 * @return Error_None on success, Error_BadParameter if @p response is NULL.
 */
Error Command_Process(const uint8_t *request,
	size_t requestLength,
	DornResponse *response);

/**
 * @brief Immediately stop the motor and cancel any pending timed run.
 *
 * Safe to call from connection callbacks; used as the BLE-disconnect failsafe.
 *
 * @return Error_None on success, Error_Hardware on a motor failure.
 */
Error Command_Stop(void);

#endif /* COMMAND_H */

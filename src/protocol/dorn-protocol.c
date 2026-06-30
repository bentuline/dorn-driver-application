/**
 * @file dorn-protocol.c
 * @brief Implementation of the dorn binary protocol codec.
 */

#include <zephyr/sys/byteorder.h>

#include "dorn-protocol.h"
#include "dorn-motor-logic.h" /* MOTOR_DUTY_MAX_PERMILLE */

/** @brief Request lengths in bytes (opcode + payload). */
#define PROTOCOL_LENGTH_OPCODE_ONLY   1U
#define PROTOCOL_LENGTH_SET_DUTY      3U
#define PROTOCOL_LENGTH_RUN           4U
#define PROTOCOL_LENGTH_SET_MAX_DUTY  3U
#define PROTOCOL_LENGTH_MOVE_DISTANCE 5U

/** @brief Request payload byte offsets. */
#define PROTOCOL_OFFSET_PAYLOAD      1U
#define PROTOCOL_OFFSET_RUN_DIR      1U
#define PROTOCOL_OFFSET_RUN_DURATION 2U

/** @brief Response byte offsets and header size. */
#define PROTOCOL_LENGTH_RESPONSE_HEADER     2U
#define PROTOCOL_OFFSET_STATUS              0U
#define PROTOCOL_OFFSET_OPCODE              1U
#define PROTOCOL_OFFSET_SNAPSHOT_DIR        2U
#define PROTOCOL_OFFSET_SNAPSHOT_CURRENT    3U
#define PROTOCOL_OFFSET_SNAPSHOT_CONFIGURED 5U
#define PROTOCOL_OFFSET_SNAPSHOT_MAX        7U
#define PROTOCOL_OFFSET_SNAPSHOT_FAULT      9U

/** @brief Valid run-direction range. */
#define PROTOCOL_DIRECTION_MIN (-1)
#define PROTOCOL_DIRECTION_MAX (1)

DornStatus DornProtocol_Decode(const uint8_t *buffer,
	size_t length,
	DornCommand *command)
{
	if (command == NULL) {
		return DornStatus_BadParam;
	}

	if (buffer == NULL || length < PROTOCOL_LENGTH_OPCODE_ONLY) {
		return DornStatus_BadParam;
	}

	command->opcode = buffer[PROTOCOL_OFFSET_STATUS];

	switch (command->opcode) {

	case DornOpcode_SetDuty:
	{
		if (length != PROTOCOL_LENGTH_SET_DUTY) {
			return DornStatus_BadParam;
		}

		command->setDuty.dutyPermille = sys_get_le16(&buffer[PROTOCOL_OFFSET_PAYLOAD]);

		if (command->setDuty.dutyPermille > MOTOR_DUTY_MAX_PERMILLE) {
			return DornStatus_BadParam;
		}

		return DornStatus_Ok;
	}

	case DornOpcode_Run:
	{
		if (length != PROTOCOL_LENGTH_RUN) {
			return DornStatus_BadParam;
		}

		command->run.dir = (int8_t)buffer[PROTOCOL_OFFSET_RUN_DIR];
		command->run.durationMs = sys_get_le16(&buffer[PROTOCOL_OFFSET_RUN_DURATION]);

		if (command->run.dir < PROTOCOL_DIRECTION_MIN ||
		    command->run.dir > PROTOCOL_DIRECTION_MAX) {
			return DornStatus_BadParam;
		}

		return DornStatus_Ok;
	}

	case DornOpcode_Stop:
	case DornOpcode_GetStatus:
	{
		if (length != PROTOCOL_LENGTH_OPCODE_ONLY) {
			return DornStatus_BadParam;
		}

		return DornStatus_Ok;
	}

	case DornOpcode_SetMaxDuty:
	{
		if (length != PROTOCOL_LENGTH_SET_MAX_DUTY) {
			return DornStatus_BadParam;
		}

		command->setMaxDuty.maxPermille = sys_get_le16(&buffer[PROTOCOL_OFFSET_PAYLOAD]);

		if (command->setMaxDuty.maxPermille > MOTOR_DUTY_MAX_PERMILLE) {
			return DornStatus_BadParam;
		}

		return DornStatus_Ok;
	}

	case DornOpcode_MoveDistance:
	{
		if (length != PROTOCOL_LENGTH_MOVE_DISTANCE) {
			return DornStatus_BadParam;
		}

		command->moveDistance.distance =
			(int32_t)sys_get_le32(&buffer[PROTOCOL_OFFSET_PAYLOAD]);

		return DornStatus_Ok;
	}

	default:
		return DornStatus_BadOpcode;
	}
}

DornError DornProtocol_EncodeResponse(const DornResponse *response,
	uint8_t *buffer,
	size_t capacity,
	size_t *length)
{
	if (response == NULL || buffer == NULL || length == NULL) {
		return DornError_BadParameter;
	}

	size_t needed = response->hasSnapshot ? PROTOCOL_RESPONSE_MAX_BYTES
					      : PROTOCOL_LENGTH_RESPONSE_HEADER;

	if (capacity < needed) {
		return DornError_NoMemory;
	}

	buffer[PROTOCOL_OFFSET_STATUS] = response->status;
	buffer[PROTOCOL_OFFSET_OPCODE] = response->opcode;

	if (response->hasSnapshot) {
		buffer[PROTOCOL_OFFSET_SNAPSHOT_DIR] = (uint8_t)response->snapshot.runningDir;
		sys_put_le16(response->snapshot.currentDuty,
			     &buffer[PROTOCOL_OFFSET_SNAPSHOT_CURRENT]);
		sys_put_le16(response->snapshot.configuredDuty,
			     &buffer[PROTOCOL_OFFSET_SNAPSHOT_CONFIGURED]);
		sys_put_le16(response->snapshot.maxDuty, &buffer[PROTOCOL_OFFSET_SNAPSHOT_MAX]);
		buffer[PROTOCOL_OFFSET_SNAPSHOT_FAULT] = response->snapshot.faultFlags;
	}

	*length = needed;
	return DornError_None;
}

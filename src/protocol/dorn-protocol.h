/**
 * @file dorn-protocol.h
 * @brief dorn binary command protocol (pure codec).
 *
 * Wire format (little-endian):
 *   Request : [opcode][payload...]
 *   Response: [status][opcode][payload...]
 *
 * This unit only encodes/decodes bytes and validates lengths/ranges; it has no
 * hardware dependencies and is unit-tested on native_sim. Deciding what an
 * action does (and whether it is supported) belongs to the command layer.
 */

#ifndef DORN_PROTOCOL_H
#define DORN_PROTOCOL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "dorn-error.h"

/** @brief Largest response this protocol can emit: status + opcode + snapshot. */
#define PROTOCOL_RESPONSE_MAX_BYTES 10U

/**
 * @brief Request opcodes. Values are fixed wire codes (intentionally
 * non-contiguous), so they are not zero-based.
 */
typedef enum {
	DornOpcode_SetDuty = 0x01,      /**< u16 dutyPermille */
	DornOpcode_Run = 0x02,          /**< i8 dir, u16 durationMs */
	DornOpcode_Stop = 0x03,         /**< no payload */
	DornOpcode_SetMaxDuty = 0x04,   /**< u16 maxPermille */
	DornOpcode_GetStatus = 0x05,    /**< no payload */
	DornOpcode_MoveDistance = 0x10, /**< i32 distance (reserved) */
} DornOpcode;

/** @brief Response status codes (fixed wire values). */
typedef enum {
	DornStatus_Ok = 0x00,
	DornStatus_BadOpcode = 0x01,
	DornStatus_BadParam = 0x02,
	DornStatus_NotSupported = 0x03,
	DornStatus_Fault = 0x04,
} DornStatus;

/** @brief A decoded request. The active union member is selected by opcode. */
typedef struct {
	uint8_t opcode;
	union {
		struct {
			uint16_t dutyPermille;
		} setDuty;
		struct {
			int8_t dir; /**< +1 fwd, -1 rev, 0 stop */
			uint16_t durationMs;
		} run;
		struct {
			uint16_t maxPermille;
		} setMaxDuty;
		struct {
			int32_t distance;
		} moveDistance;
	};
} DornCommand;

/** @brief Snapshot reported in a GET_STATUS response. */
typedef struct {
	int8_t runningDir;       /**< -1 reverse, 0 stopped, +1 forward */
	uint16_t currentDuty;    /**< per-mille currently applied */
	uint16_t configuredDuty; /**< per-mille configured speed */
	uint16_t maxDuty;        /**< per-mille cap */
	uint8_t faultFlags;
} DornStatusSnapshot;

/** @brief A response to serialise. snapshot is appended only when hasSnapshot. */
typedef struct {
	uint8_t status;
	uint8_t opcode;
	bool hasSnapshot;
	DornStatusSnapshot snapshot;
} DornResponse;

/**
 * @brief Decode raw request bytes into a typed command.
 *
 * MoveDistance decodes successfully here; whether it is supported is decided
 * by the caller.
 *
 * @param buffer The raw request bytes.
 * @param length Number of bytes in @p buffer.
 * @param command Output decoded command (must not be NULL).
 * @return DornStatus_Ok on success; DornStatus_BadOpcode for an unknown opcode;
 *         DornStatus_BadParam for an empty buffer, wrong length, out-of-range
 *         field, or a NULL output pointer.
 */
DornStatus DornProtocol_Decode(const uint8_t *buffer,
	size_t length,
	DornCommand *command);

/**
 * @brief Serialise a response into a buffer.
 * @param response The response to serialise (must not be NULL).
 * @param buffer Destination buffer (must not be NULL).
 * @param capacity Size of @p buffer in bytes.
 * @param length Output number of bytes written (must not be NULL).
 * @return DornError_None on success, DornError_NoMemory if the buffer is too small,
 *         DornError_BadParameter on a NULL argument.
 */
DornError DornProtocol_EncodeResponse(const DornResponse *response,
	uint8_t *buffer,
	size_t capacity,
	size_t *length);

#endif /* DORN_PROTOCOL_H */

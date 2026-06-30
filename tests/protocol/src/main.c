/**
 * @file main.c
 * @brief Unit tests for the dorn binary protocol codec (decode + encode).
 *
 * Pure byte-level tests, no hardware; run on native_sim.
 */

#include <zephyr/ztest.h>

#include "dorn-protocol.h"

ZTEST_SUITE(protocol, NULL, NULL, NULL, NULL, NULL);

/* ---- decode: SetDuty ----------------------------------------------------- */

ZTEST(protocol, test_decode_set_duty_ok)
{
	/* opcode 0x01, duty = 750 (0x02EE) little-endian */
	const uint8_t buffer[] = {0x01, 0xEE, 0x02};
	DornCommand command = {0};

	zassert_equal(DornProtocol_Decode(buffer, sizeof(buffer), &command), DornStatus_Ok);
	zassert_equal(command.opcode, DornOpcode_SetDuty);
	zassert_equal(command.setDuty.dutyPermille, 750);
}

ZTEST(protocol, test_decode_set_duty_wrong_length)
{
	const uint8_t buffer[] = {0x01, 0xEE}; /* missing a byte */
	DornCommand command = {0};

	zassert_equal(DornProtocol_Decode(buffer, sizeof(buffer), &command), DornStatus_BadParam);
}

ZTEST(protocol, test_decode_set_duty_out_of_range)
{
	/* duty = 1001 (> full scale) */
	const uint8_t buffer[] = {0x01, 0xE9, 0x03};
	DornCommand command = {0};

	zassert_equal(DornProtocol_Decode(buffer, sizeof(buffer), &command), DornStatus_BadParam);
}

/* ---- decode: Run --------------------------------------------------------- */

ZTEST(protocol, test_decode_run_forward_ok)
{
	/* opcode 0x02, dir = +1, duration = 500 (0x01F4) */
	const uint8_t buffer[] = {0x02, 0x01, 0xF4, 0x01};
	DornCommand command = {0};

	zassert_equal(DornProtocol_Decode(buffer, sizeof(buffer), &command), DornStatus_Ok);
	zassert_equal(command.opcode, DornOpcode_Run);
	zassert_equal(command.run.dir, 1);
	zassert_equal(command.run.durationMs, 500);
}

ZTEST(protocol, test_decode_run_reverse_ok)
{
	/* dir = -1 (0xFF as int8), duration = 0 (run until STOP) */
	const uint8_t buffer[] = {0x02, 0xFF, 0x00, 0x00};
	DornCommand command = {0};

	zassert_equal(DornProtocol_Decode(buffer, sizeof(buffer), &command), DornStatus_Ok);
	zassert_equal(command.run.dir, -1);
	zassert_equal(command.run.durationMs, 0);
}

ZTEST(protocol, test_decode_run_bad_direction)
{
	/* dir = 2 is not a valid direction */
	const uint8_t buffer[] = {0x02, 0x02, 0x00, 0x00};
	DornCommand command = {0};

	zassert_equal(DornProtocol_Decode(buffer, sizeof(buffer), &command), DornStatus_BadParam);
}

ZTEST(protocol, test_decode_run_wrong_length)
{
	const uint8_t buffer[] = {0x02, 0x01, 0xF4}; /* missing high byte of duration */
	DornCommand command = {0};

	zassert_equal(DornProtocol_Decode(buffer, sizeof(buffer), &command), DornStatus_BadParam);
}

/* ---- decode: Stop / GetStatus (no payload) ------------------------------- */

ZTEST(protocol, test_decode_stop_ok)
{
	const uint8_t buffer[] = {0x03};
	DornCommand command = {0};

	zassert_equal(DornProtocol_Decode(buffer, sizeof(buffer), &command), DornStatus_Ok);
	zassert_equal(command.opcode, DornOpcode_Stop);
}

ZTEST(protocol, test_decode_stop_rejects_payload)
{
	const uint8_t buffer[] = {0x03, 0x00}; /* STOP takes no payload */
	DornCommand command = {0};

	zassert_equal(DornProtocol_Decode(buffer, sizeof(buffer), &command), DornStatus_BadParam);
}

ZTEST(protocol, test_decode_get_status_ok)
{
	const uint8_t buffer[] = {0x05};
	DornCommand command = {0};

	zassert_equal(DornProtocol_Decode(buffer, sizeof(buffer), &command), DornStatus_Ok);
	zassert_equal(command.opcode, DornOpcode_GetStatus);
}

/* ---- decode: SetMaxDuty -------------------------------------------------- */

ZTEST(protocol, test_decode_set_max_duty_ok)
{
	const uint8_t buffer[] = {0x04, 0xE8, 0x03}; /* 1000 */
	DornCommand command = {0};

	zassert_equal(DornProtocol_Decode(buffer, sizeof(buffer), &command), DornStatus_Ok);
	zassert_equal(command.setMaxDuty.maxPermille, 1000);
}

ZTEST(protocol, test_decode_set_max_duty_out_of_range)
{
	const uint8_t buffer[] = {0x04, 0xE9, 0x03}; /* 1001 */
	DornCommand command = {0};

	zassert_equal(DornProtocol_Decode(buffer, sizeof(buffer), &command), DornStatus_BadParam);
}

/* ---- decode: MoveDistance (reserved; decodes, support decided upstream) --- */

ZTEST(protocol, test_decode_move_distance_parses)
{
	/* distance = -1000 (0xFFFFFC18) little-endian */
	const uint8_t buffer[] = {0x10, 0x18, 0xFC, 0xFF, 0xFF};
	DornCommand command = {0};

	zassert_equal(DornProtocol_Decode(buffer, sizeof(buffer), &command), DornStatus_Ok);
	zassert_equal(command.opcode, DornOpcode_MoveDistance);
	zassert_equal(command.moveDistance.distance, -1000);
}

/* ---- decode: errors ------------------------------------------------------ */

ZTEST(protocol, test_decode_unknown_opcode)
{
	const uint8_t buffer[] = {0x7F};
	DornCommand command = {0};

	zassert_equal(DornProtocol_Decode(buffer, sizeof(buffer), &command), DornStatus_BadOpcode);
}

ZTEST(protocol, test_decode_empty_buffer)
{
	DornCommand command = {0};

	zassert_equal(DornProtocol_Decode(NULL, 0, &command), DornStatus_BadParam);
}

ZTEST(protocol, test_decode_null_output_rejected)
{
	const uint8_t buffer[] = {0x03};

	zassert_equal(DornProtocol_Decode(buffer, sizeof(buffer), NULL), DornStatus_BadParam);
}

/* ---- encode -------------------------------------------------------------- */

ZTEST(protocol, test_encode_simple_response)
{
	const DornResponse response = {
		.status = DornStatus_Ok,
		.opcode = DornOpcode_Stop,
		.hasSnapshot = false,
	};
	uint8_t buffer[PROTOCOL_RESPONSE_MAX_BYTES];
	size_t length = 0;

	zassert_equal(DornProtocol_EncodeResponse(&response, buffer, sizeof(buffer), &length),
		      DornError_None);
	zassert_equal(length, 2);
	zassert_equal(buffer[0], DornStatus_Ok);
	zassert_equal(buffer[1], DornOpcode_Stop);
}

ZTEST(protocol, test_encode_status_snapshot)
{
	const DornResponse response = {
		.status = DornStatus_Ok,
		.opcode = DornOpcode_GetStatus,
		.hasSnapshot = true,
		.snapshot = {
			.runningDir = -1,
			.currentDuty = 300,
			.configuredDuty = 750,
			.maxDuty = 1000,
			.faultFlags = 0,
		},
	};
	uint8_t buffer[PROTOCOL_RESPONSE_MAX_BYTES];
	size_t length = 0;

	zassert_equal(DornProtocol_EncodeResponse(&response, buffer, sizeof(buffer), &length),
		      DornError_None);
	zassert_equal(length, PROTOCOL_RESPONSE_MAX_BYTES);
	zassert_equal(buffer[0], DornStatus_Ok);
	zassert_equal(buffer[1], DornOpcode_GetStatus);
	zassert_equal((int8_t)buffer[2], -1);          /* runningDir */
	zassert_equal(buffer[3] | (buffer[4] << 8), 300);  /* currentDuty LE */
	zassert_equal(buffer[5] | (buffer[6] << 8), 750);  /* configuredDuty LE */
	zassert_equal(buffer[7] | (buffer[8] << 8), 1000); /* maxDuty LE */
	zassert_equal(buffer[9], 0);                   /* faultFlags */
}

ZTEST(protocol, test_encode_buffer_too_small)
{
	const DornResponse response = {
		.status = DornStatus_Ok,
		.opcode = DornOpcode_GetStatus,
		.hasSnapshot = true,
	};
	uint8_t buffer[3]; /* too small for a 10-byte snapshot response */
	size_t length = 0;

	zassert_equal(DornProtocol_EncodeResponse(&response, buffer, sizeof(buffer), &length),
		      DornError_NoMemory);
}

ZTEST(protocol, test_encode_null_args_rejected)
{
	const DornResponse response = {.status = DornStatus_Ok, .opcode = DornOpcode_Stop};
	uint8_t buffer[PROTOCOL_RESPONSE_MAX_BYTES];
	size_t length = 0;

	zassert_equal(DornProtocol_EncodeResponse(NULL, buffer, sizeof(buffer), &length),
		      DornError_BadParameter);
	zassert_equal(DornProtocol_EncodeResponse(&response, NULL, sizeof(buffer), &length),
		      DornError_BadParameter);
	zassert_equal(DornProtocol_EncodeResponse(&response, buffer, sizeof(buffer), NULL),
		      DornError_BadParameter);
}

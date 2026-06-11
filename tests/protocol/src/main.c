/*
 * Unit tests for the dorn binary protocol codec (decode + encode).
 * Pure byte-level tests, no hardware; run on native_sim.
 */

#include <errno.h>

#include <zephyr/ztest.h>

#include "protocol.h"

ZTEST_SUITE(protocol, NULL, NULL, NULL, NULL, NULL);

/* ---- decode: SET_DUTY ---------------------------------------------------- */

ZTEST(protocol, test_decode_set_duty_ok)
{
	/* opcode 0x01, duty = 750 (0x02EE) little-endian */
	const uint8_t buf[] = {0x01, 0xEE, 0x02};
	struct dorn_cmd cmd;

	zassert_equal(protocol_decode(buf, sizeof(buf), &cmd), DORN_ST_OK);
	zassert_equal(cmd.opcode, DORN_OP_SET_DUTY);
	zassert_equal(cmd.set_duty.duty_permille, 750);
}

ZTEST(protocol, test_decode_set_duty_wrong_length)
{
	const uint8_t buf[] = {0x01, 0xEE}; /* missing a byte */
	struct dorn_cmd cmd;

	zassert_equal(protocol_decode(buf, sizeof(buf), &cmd), DORN_ST_BAD_PARAM);
}

ZTEST(protocol, test_decode_set_duty_out_of_range)
{
	/* duty = 1001 (> full scale) */
	const uint8_t buf[] = {0x01, 0xE9, 0x03};
	struct dorn_cmd cmd;

	zassert_equal(protocol_decode(buf, sizeof(buf), &cmd), DORN_ST_BAD_PARAM);
}

/* ---- decode: RUN --------------------------------------------------------- */

ZTEST(protocol, test_decode_run_forward_ok)
{
	/* opcode 0x02, dir = +1, duration = 500 (0x01F4) */
	const uint8_t buf[] = {0x02, 0x01, 0xF4, 0x01};
	struct dorn_cmd cmd;

	zassert_equal(protocol_decode(buf, sizeof(buf), &cmd), DORN_ST_OK);
	zassert_equal(cmd.opcode, DORN_OP_RUN);
	zassert_equal(cmd.run.dir, 1);
	zassert_equal(cmd.run.duration_ms, 500);
}

ZTEST(protocol, test_decode_run_reverse_ok)
{
	/* dir = -1 (0xFF as int8), duration = 0 (run until STOP) */
	const uint8_t buf[] = {0x02, 0xFF, 0x00, 0x00};
	struct dorn_cmd cmd;

	zassert_equal(protocol_decode(buf, sizeof(buf), &cmd), DORN_ST_OK);
	zassert_equal(cmd.run.dir, -1);
	zassert_equal(cmd.run.duration_ms, 0);
}

ZTEST(protocol, test_decode_run_bad_direction)
{
	/* dir = 2 is not a valid direction */
	const uint8_t buf[] = {0x02, 0x02, 0x00, 0x00};
	struct dorn_cmd cmd;

	zassert_equal(protocol_decode(buf, sizeof(buf), &cmd), DORN_ST_BAD_PARAM);
}

ZTEST(protocol, test_decode_run_wrong_length)
{
	const uint8_t buf[] = {0x02, 0x01, 0xF4}; /* missing high byte of duration */
	struct dorn_cmd cmd;

	zassert_equal(protocol_decode(buf, sizeof(buf), &cmd), DORN_ST_BAD_PARAM);
}

/* ---- decode: STOP / GET_STATUS (no payload) ------------------------------ */

ZTEST(protocol, test_decode_stop_ok)
{
	const uint8_t buf[] = {0x03};
	struct dorn_cmd cmd;

	zassert_equal(protocol_decode(buf, sizeof(buf), &cmd), DORN_ST_OK);
	zassert_equal(cmd.opcode, DORN_OP_STOP);
}

ZTEST(protocol, test_decode_stop_rejects_payload)
{
	const uint8_t buf[] = {0x03, 0x00}; /* STOP takes no payload */
	struct dorn_cmd cmd;

	zassert_equal(protocol_decode(buf, sizeof(buf), &cmd), DORN_ST_BAD_PARAM);
}

ZTEST(protocol, test_decode_get_status_ok)
{
	const uint8_t buf[] = {0x05};
	struct dorn_cmd cmd;

	zassert_equal(protocol_decode(buf, sizeof(buf), &cmd), DORN_ST_OK);
	zassert_equal(cmd.opcode, DORN_OP_GET_STATUS);
}

/* ---- decode: SET_MAX_DUTY ------------------------------------------------ */

ZTEST(protocol, test_decode_set_max_duty_ok)
{
	const uint8_t buf[] = {0x04, 0xE8, 0x03}; /* 1000 */
	struct dorn_cmd cmd;

	zassert_equal(protocol_decode(buf, sizeof(buf), &cmd), DORN_ST_OK);
	zassert_equal(cmd.set_max_duty.max_permille, 1000);
}

ZTEST(protocol, test_decode_set_max_duty_out_of_range)
{
	const uint8_t buf[] = {0x04, 0xE9, 0x03}; /* 1001 */
	struct dorn_cmd cmd;

	zassert_equal(protocol_decode(buf, sizeof(buf), &cmd), DORN_ST_BAD_PARAM);
}

/* ---- decode: MOVE_DISTANCE (reserved; decodes, support decided upstream) - */

ZTEST(protocol, test_decode_move_distance_parses)
{
	/* distance = -1000 (0xFFFFFC18) little-endian */
	const uint8_t buf[] = {0x10, 0x18, 0xFC, 0xFF, 0xFF};
	struct dorn_cmd cmd;

	zassert_equal(protocol_decode(buf, sizeof(buf), &cmd), DORN_ST_OK);
	zassert_equal(cmd.opcode, DORN_OP_MOVE_DISTANCE);
	zassert_equal(cmd.move_distance.distance, -1000);
}

/* ---- decode: errors ------------------------------------------------------ */

ZTEST(protocol, test_decode_unknown_opcode)
{
	const uint8_t buf[] = {0x7F};
	struct dorn_cmd cmd;

	zassert_equal(protocol_decode(buf, sizeof(buf), &cmd), DORN_ST_BAD_OPCODE);
}

ZTEST(protocol, test_decode_empty_buffer)
{
	struct dorn_cmd cmd;

	zassert_equal(protocol_decode(NULL, 0, &cmd), DORN_ST_BAD_PARAM);
}

/* ---- encode -------------------------------------------------------------- */

ZTEST(protocol, test_encode_simple_response)
{
	const struct dorn_rsp rsp = {
		.status = DORN_ST_OK,
		.opcode = DORN_OP_STOP,
		.has_snapshot = false,
	};
	uint8_t buf[DORN_RSP_MAX_LEN];
	size_t len = 0;

	zassert_equal(protocol_encode_response(&rsp, buf, sizeof(buf), &len), 0);
	zassert_equal(len, 2);
	zassert_equal(buf[0], DORN_ST_OK);
	zassert_equal(buf[1], DORN_OP_STOP);
}

ZTEST(protocol, test_encode_status_snapshot)
{
	const struct dorn_rsp rsp = {
		.status = DORN_ST_OK,
		.opcode = DORN_OP_GET_STATUS,
		.has_snapshot = true,
		.snapshot = {
			.running_dir = -1,
			.current_duty = 300,
			.configured_duty = 750,
			.max_duty = 1000,
			.fault_flags = 0,
		},
	};
	uint8_t buf[DORN_RSP_MAX_LEN];
	size_t len = 0;

	zassert_equal(protocol_encode_response(&rsp, buf, sizeof(buf), &len), 0);
	zassert_equal(len, DORN_RSP_MAX_LEN);
	zassert_equal(buf[0], DORN_ST_OK);
	zassert_equal(buf[1], DORN_OP_GET_STATUS);
	zassert_equal((int8_t)buf[2], -1);                  /* running_dir */
	zassert_equal(buf[3] | (buf[4] << 8), 300);         /* current_duty LE */
	zassert_equal(buf[5] | (buf[6] << 8), 750);         /* configured_duty LE */
	zassert_equal(buf[7] | (buf[8] << 8), 1000);        /* max_duty LE */
	zassert_equal(buf[9], 0);                           /* fault_flags */
}

ZTEST(protocol, test_encode_buffer_too_small)
{
	const struct dorn_rsp rsp = {
		.status = DORN_ST_OK,
		.opcode = DORN_OP_GET_STATUS,
		.has_snapshot = true,
	};
	uint8_t buf[3]; /* too small for a 10-byte snapshot response */
	size_t len = 0;

	zassert_equal(protocol_encode_response(&rsp, buf, sizeof(buf), &len), -ENOMEM);
}

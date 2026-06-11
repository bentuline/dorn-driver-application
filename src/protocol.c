#include <errno.h>

#include <zephyr/sys/byteorder.h>

#include "protocol.h"
#include "motor_logic.h" /* MOTOR_DUTY_MAX */

enum dorn_status protocol_decode(const uint8_t *buf, size_t len, struct dorn_cmd *out)
{
	if (buf == NULL || len < 1U) {
		return DORN_ST_BAD_PARAM;
	}

	out->opcode = buf[0];

	switch (out->opcode) {
	case DORN_OP_SET_DUTY:
		if (len != 3U) {
			return DORN_ST_BAD_PARAM;
		}
		out->set_duty.duty_permille = sys_get_le16(&buf[1]);
		if (out->set_duty.duty_permille > MOTOR_DUTY_MAX) {
			return DORN_ST_BAD_PARAM;
		}
		return DORN_ST_OK;

	case DORN_OP_RUN:
		if (len != 4U) {
			return DORN_ST_BAD_PARAM;
		}
		out->run.dir = (int8_t)buf[1];
		out->run.duration_ms = sys_get_le16(&buf[2]);
		if (out->run.dir < -1 || out->run.dir > 1) {
			return DORN_ST_BAD_PARAM;
		}
		return DORN_ST_OK;

	case DORN_OP_STOP:
	case DORN_OP_GET_STATUS:
		if (len != 1U) {
			return DORN_ST_BAD_PARAM;
		}
		return DORN_ST_OK;

	case DORN_OP_SET_MAX_DUTY:
		if (len != 3U) {
			return DORN_ST_BAD_PARAM;
		}
		out->set_max_duty.max_permille = sys_get_le16(&buf[1]);
		if (out->set_max_duty.max_permille > MOTOR_DUTY_MAX) {
			return DORN_ST_BAD_PARAM;
		}
		return DORN_ST_OK;

	case DORN_OP_MOVE_DISTANCE:
		if (len != 5U) {
			return DORN_ST_BAD_PARAM;
		}
		out->move_distance.distance = (int32_t)sys_get_le32(&buf[1]);
		return DORN_ST_OK;

	default:
		return DORN_ST_BAD_OPCODE;
	}
}

int protocol_encode_response(const struct dorn_rsp *rsp, uint8_t *buf, size_t cap,
			     size_t *out_len)
{
	size_t need = rsp->has_snapshot ? DORN_RSP_MAX_LEN : 2U;

	if (cap < need) {
		return -ENOMEM;
	}

	buf[0] = rsp->status;
	buf[1] = rsp->opcode;

	if (rsp->has_snapshot) {
		buf[2] = (uint8_t)rsp->snapshot.running_dir;
		sys_put_le16(rsp->snapshot.current_duty, &buf[3]);
		sys_put_le16(rsp->snapshot.configured_duty, &buf[5]);
		sys_put_le16(rsp->snapshot.max_duty, &buf[7]);
		buf[9] = rsp->snapshot.fault_flags;
	}

	*out_len = need;
	return 0;
}

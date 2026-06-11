/*
 * dorn binary command protocol (pure codec).
 *
 * Wire format (little-endian):
 *   Request : [opcode][payload...]
 *   Response: [status][opcode][payload...]
 *
 * This unit only encodes/decodes bytes and validates lengths/ranges; it has no
 * hardware dependencies and is unit-tested on native_sim. Deciding what an
 * action *does* (and whether it is supported) belongs to the command layer.
 */

#ifndef DORN_PROTOCOL_H_
#define DORN_PROTOCOL_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum dorn_opcode {
	DORN_OP_SET_DUTY = 0x01,      /* u16 duty_permille */
	DORN_OP_RUN = 0x02,           /* i8 dir, u16 duration_ms */
	DORN_OP_STOP = 0x03,          /* (no payload) */
	DORN_OP_SET_MAX_DUTY = 0x04,  /* u16 max_permille */
	DORN_OP_GET_STATUS = 0x05,    /* (no payload) */
	DORN_OP_MOVE_DISTANCE = 0x10, /* i32 distance (reserved) */
};

enum dorn_status {
	DORN_ST_OK = 0x00,
	DORN_ST_BAD_OPCODE = 0x01,
	DORN_ST_BAD_PARAM = 0x02,
	DORN_ST_NOT_SUPPORTED = 0x03,
	DORN_ST_FAULT = 0x04,
};

/* A decoded request. The active union member is selected by `opcode`. */
struct dorn_cmd {
	uint8_t opcode;
	union {
		struct {
			uint16_t duty_permille;
		} set_duty;
		struct {
			int8_t dir; /* +1 fwd, -1 rev, 0 stop */
			uint16_t duration_ms;
		} run;
		struct {
			uint16_t max_permille;
		} set_max_duty;
		struct {
			int32_t distance;
		} move_distance;
	};
};

/* Snapshot reported in a GET_STATUS response. */
struct dorn_status_snapshot {
	int8_t running_dir;       /* -1 reverse, 0 stopped, +1 forward */
	uint16_t current_duty;    /* per-mille currently applied */
	uint16_t configured_duty; /* per-mille configured speed */
	uint16_t max_duty;        /* per-mille cap */
	uint8_t fault_flags;
};

/* A response to serialise. `snapshot` is appended only when `has_snapshot`. */
struct dorn_rsp {
	uint8_t status;
	uint8_t opcode;
	bool has_snapshot;
	struct dorn_status_snapshot snapshot;
};

/* Largest response this protocol can emit: status + opcode + snapshot. */
#define DORN_RSP_MAX_LEN 10U

/*
 * Decode raw request bytes into a typed command.
 *   DORN_ST_OK          - decoded; `out` is populated
 *   DORN_ST_BAD_OPCODE  - unknown opcode
 *   DORN_ST_BAD_PARAM   - empty buffer, wrong length, or out-of-range field
 * MOVE_DISTANCE decodes successfully here; support is decided by the caller.
 */
enum dorn_status protocol_decode(const uint8_t *buf, size_t len, struct dorn_cmd *out);

/*
 * Serialise a response into `buf` (capacity `cap`), writing the length to
 * `*out_len`. Returns 0 on success or -ENOMEM if the buffer is too small.
 */
int protocol_encode_response(const struct dorn_rsp *rsp, uint8_t *buf, size_t cap,
			     size_t *out_len);

#endif /* DORN_PROTOCOL_H_ */

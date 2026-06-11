/*
 * Tests for command dispatch against a fake motor backend (native_sim).
 * Verifies the protocol -> motor mapping, max-duty clamping, status snapshot,
 * timed auto-stop, and unsupported/unknown handling.
 */

#include <zephyr/ztest.h>

#include "command.h"
#include "motor_logic.h"
#include "protocol.h"
#include "fake_motor.h"

static void *command_setup(void)
{
	return NULL;
}

static void command_before(void *fixture)
{
	ARG_UNUSED(fixture);
	command_init();      /* resets config + run timer; calls motor_init() */
	fake_motor_reset();  /* clear counters after init */
}

ZTEST_SUITE(command, NULL, command_setup, command_before, NULL, NULL);

/* Helpers ------------------------------------------------------------------ */

static void process(const uint8_t *req, size_t len, struct dorn_rsp *rsp)
{
	command_process(req, len, rsp);
}

static struct dorn_status_snapshot get_status(void)
{
	const uint8_t req[] = {DORN_OP_GET_STATUS};
	struct dorn_rsp rsp;

	command_process(req, sizeof(req), &rsp);
	zassert_true(rsp.has_snapshot, "GET_STATUS must return a snapshot");
	return rsp.snapshot;
}

static void set_duty(uint16_t permille)
{
	uint8_t req[] = {DORN_OP_SET_DUTY, (uint8_t)permille, (uint8_t)(permille >> 8)};
	struct dorn_rsp rsp;

	process(req, sizeof(req), &rsp);
	zassert_equal(rsp.status, DORN_ST_OK);
}

/* Tests -------------------------------------------------------------------- */

ZTEST(command, test_set_duty_then_run_forward)
{
	set_duty(600);

	const uint8_t run[] = {DORN_OP_RUN, 0x01, 0x00, 0x00}; /* fwd, run until STOP */
	struct dorn_rsp rsp;
	process(run, sizeof(run), &rsp);

	zassert_equal(rsp.status, DORN_ST_OK);
	zassert_equal(fake_motor_last_signed(), 600, "forward should drive +configured duty");
	zassert_equal(get_status().running_dir, 1);
}

ZTEST(command, test_run_reverse_uses_negative_duty)
{
	set_duty(400);

	const uint8_t run[] = {DORN_OP_RUN, 0xFF, 0x00, 0x00}; /* dir = -1 */
	struct dorn_rsp rsp;
	process(run, sizeof(run), &rsp);

	zassert_equal(fake_motor_last_signed(), -400, "reverse should drive -configured duty");
	zassert_equal(get_status().running_dir, -1);
}

ZTEST(command, test_run_zero_stops)
{
	set_duty(500);
	const uint8_t run_fwd[] = {DORN_OP_RUN, 0x01, 0x00, 0x00};
	struct dorn_rsp rsp;
	process(run_fwd, sizeof(run_fwd), &rsp);

	const uint8_t run_stop[] = {DORN_OP_RUN, 0x00, 0x00, 0x00}; /* dir = 0 */
	process(run_stop, sizeof(run_stop), &rsp);

	zassert_equal(rsp.status, DORN_ST_OK);
	zassert_true(fake_motor_stop_count() >= 1, "dir=0 must stop the motor");
	zassert_equal(get_status().running_dir, 0);
}

ZTEST(command, test_stop_command)
{
	set_duty(500);
	const uint8_t run[] = {DORN_OP_RUN, 0x01, 0x00, 0x00};
	struct dorn_rsp rsp;
	process(run, sizeof(run), &rsp);

	const uint8_t stop[] = {DORN_OP_STOP};
	process(stop, sizeof(stop), &rsp);

	zassert_equal(rsp.status, DORN_ST_OK);
	zassert_true(fake_motor_stop_count() >= 1);
	zassert_equal(get_status().running_dir, 0);
}

ZTEST(command, test_run_magnitude_clamped_by_max_duty)
{
	const uint8_t set_max[] = {DORN_OP_SET_MAX_DUTY, 0x2C, 0x01}; /* 300 */
	struct dorn_rsp rsp;
	process(set_max, sizeof(set_max), &rsp);
	zassert_equal(rsp.status, DORN_ST_OK);

	set_duty(900);
	const uint8_t run[] = {DORN_OP_RUN, 0x01, 0x00, 0x00};
	process(run, sizeof(run), &rsp);

	zassert_equal(fake_motor_last_signed(), 300, "run duty must be capped at max");
	zassert_equal(get_status().current_duty, 300);
}

ZTEST(command, test_set_max_duty_reclamps_running_motor)
{
	set_duty(800);

	const uint8_t run[] = {DORN_OP_RUN, 0x01, 0x00, 0x00}; /* fwd, until STOP */
	struct dorn_rsp rsp;
	process(run, sizeof(run), &rsp);
	zassert_equal(fake_motor_last_signed(), 800, "running at configured duty");

	/* Lower the cap below the current duty while running: it must re-clamp now. */
	const uint8_t set_max[] = {DORN_OP_SET_MAX_DUTY, 0xC8, 0x00}; /* 200 */
	process(set_max, sizeof(set_max), &rsp);
	zassert_equal(rsp.status, DORN_ST_OK);

	zassert_equal(fake_motor_last_signed(), 200, "running motor must re-clamp immediately");
	zassert_equal(get_status().current_duty, 200);
}

ZTEST(command, test_get_status_reports_config)
{
	set_duty(750);

	struct dorn_status_snapshot s = get_status();
	zassert_equal(s.configured_duty, 750);
	zassert_equal(s.max_duty, MOTOR_DUTY_MAX);
	zassert_equal(s.running_dir, 0, "no run issued yet");
	zassert_equal(s.current_duty, 0, "stopped -> current duty 0");
}

ZTEST(command, test_move_distance_not_supported)
{
	const uint8_t req[] = {DORN_OP_MOVE_DISTANCE, 0x10, 0x00, 0x00, 0x00};
	struct dorn_rsp rsp;
	process(req, sizeof(req), &rsp);

	zassert_equal(rsp.status, DORN_ST_NOT_SUPPORTED);
	zassert_equal(rsp.opcode, DORN_OP_MOVE_DISTANCE);
}

ZTEST(command, test_unknown_opcode_reported)
{
	const uint8_t req[] = {0x7F};
	struct dorn_rsp rsp;
	process(req, sizeof(req), &rsp);

	zassert_equal(rsp.status, DORN_ST_BAD_OPCODE);
}

ZTEST(command, test_bad_param_reported)
{
	const uint8_t req[] = {DORN_OP_SET_DUTY, 0xE9, 0x03}; /* 1001 > max */
	struct dorn_rsp rsp;
	process(req, sizeof(req), &rsp);

	zassert_equal(rsp.status, DORN_ST_BAD_PARAM);
}

ZTEST(command, test_command_stop_halts_and_cancels_timer)
{
	set_duty(500);

	/* Start a timed run, then force a stop (as the disconnect failsafe does). */
	const uint8_t run[] = {DORN_OP_RUN, 0x01, 0x32, 0x00}; /* fwd, 50 ms */
	struct dorn_rsp rsp;
	process(run, sizeof(run), &rsp);

	command_stop();

	zassert_equal(get_status().running_dir, 0, "command_stop must stop immediately");
	zassert_equal(fake_motor_last_signed(), 0, "motor must be left at zero");

	/* The pending auto-stop timer must have been cancelled: nothing should
	 * change the motor state after its original expiry window. */
	k_sleep(K_MSEC(100));
	zassert_equal(get_status().running_dir, 0, "must stay stopped (timer cancelled)");
	zassert_equal(fake_motor_last_signed(), 0, "no motion after stop");
}

ZTEST(command, test_timed_run_auto_stops)
{
	set_duty(500);

	/* RUN forward for 50 ms. */
	const uint8_t run[] = {DORN_OP_RUN, 0x01, 0x32, 0x00};
	struct dorn_rsp rsp;
	process(run, sizeof(run), &rsp);

	zassert_equal(get_status().running_dir, 1, "should be running immediately");

	/* Wait past the duration; the timer -> workqueue should stop the motor. */
	k_sleep(K_MSEC(150));

	zassert_equal(get_status().running_dir, 0, "timed run must auto-stop");
	zassert_true(fake_motor_stop_count() >= 1, "auto-stop must call motor_stop");
}

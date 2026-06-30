/**
 * @file main.c
 * @brief Tests for command dispatch against a fake motor backend (native_sim).
 *
 * Verifies the protocol -> motor mapping, max-duty clamping, status snapshot,
 * timed auto-stop, and unsupported/unknown handling.
 */

#include <zephyr/ztest.h>

#include "dorn-command.h"
#include "dorn-motor-logic.h"
#include "dorn-protocol.h"
#include "fake-dorn-motor.h"

static void CommandTest_Before(void *fixture)
{
	(void)fixture;
	(void)DornCommand_Initialize(); /* resets config + run timer; calls DornMotor_Initialize() */
	FakeMotor_Reset();          /* clear counters after init */
}

ZTEST_SUITE(command, NULL, NULL, CommandTest_Before, NULL, NULL);

/* Helpers ------------------------------------------------------------------ */

static void CommandTest_Process(const uint8_t *request,
	size_t length,
	DornResponse *response)
{
	(void)DornCommand_Process(request, length, response);
}

static DornStatusSnapshot CommandTest_GetStatus(void)
{
	const uint8_t request[] = {DornOpcode_GetStatus};
	DornResponse response = {0};

	(void)DornCommand_Process(request, sizeof(request), &response);
	zassert_true(response.hasSnapshot, "GET_STATUS must return a snapshot");
	return response.snapshot;
}

static void CommandTest_SetDuty(uint16_t permille)
{
	uint8_t request[] = {DornOpcode_SetDuty, (uint8_t)permille, (uint8_t)(permille >> 8)};
	DornResponse response = {0};

	CommandTest_Process(request, sizeof(request), &response);
	zassert_equal(response.status, DornStatus_Ok);
}

/* Tests -------------------------------------------------------------------- */

ZTEST(command, test_set_duty_then_run_forward)
{
	CommandTest_SetDuty(600);

	const uint8_t run[] = {DornOpcode_Run, 0x01, 0x00, 0x00}; /* fwd, run until STOP */
	DornResponse response = {0};

	CommandTest_Process(run, sizeof(run), &response);

	zassert_equal(response.status, DornStatus_Ok);
	zassert_equal(FakeMotor_LastSigned(), 600, "forward should drive +configured duty");
	zassert_equal(CommandTest_GetStatus().runningDir, 1);
}

ZTEST(command, test_run_reverse_uses_negative_duty)
{
	CommandTest_SetDuty(400);

	const uint8_t run[] = {DornOpcode_Run, 0xFF, 0x00, 0x00}; /* dir = -1 */
	DornResponse response = {0};

	CommandTest_Process(run, sizeof(run), &response);

	zassert_equal(FakeMotor_LastSigned(), -400, "reverse should drive -configured duty");
	zassert_equal(CommandTest_GetStatus().runningDir, -1);
}

ZTEST(command, test_run_zero_stops)
{
	CommandTest_SetDuty(500);

	const uint8_t runForward[] = {DornOpcode_Run, 0x01, 0x00, 0x00};
	DornResponse response = {0};

	CommandTest_Process(runForward, sizeof(runForward), &response);

	const uint8_t runStop[] = {DornOpcode_Run, 0x00, 0x00, 0x00}; /* dir = 0 */

	CommandTest_Process(runStop, sizeof(runStop), &response);

	zassert_equal(response.status, DornStatus_Ok);
	zassert_true(FakeMotor_StopCount() >= 1, "dir=0 must stop the motor");
	zassert_equal(CommandTest_GetStatus().runningDir, 0);
}

ZTEST(command, test_stop_command)
{
	CommandTest_SetDuty(500);

	const uint8_t run[] = {DornOpcode_Run, 0x01, 0x00, 0x00};
	DornResponse response = {0};

	CommandTest_Process(run, sizeof(run), &response);

	const uint8_t stop[] = {DornOpcode_Stop};

	CommandTest_Process(stop, sizeof(stop), &response);

	zassert_equal(response.status, DornStatus_Ok);
	zassert_true(FakeMotor_StopCount() >= 1);
	zassert_equal(CommandTest_GetStatus().runningDir, 0);
}

ZTEST(command, test_run_magnitude_clamped_by_max_duty)
{
	const uint8_t setMax[] = {DornOpcode_SetMaxDuty, 0x2C, 0x01}; /* 300 */
	DornResponse response = {0};

	CommandTest_Process(setMax, sizeof(setMax), &response);
	zassert_equal(response.status, DornStatus_Ok);

	CommandTest_SetDuty(900);

	const uint8_t run[] = {DornOpcode_Run, 0x01, 0x00, 0x00};

	CommandTest_Process(run, sizeof(run), &response);

	zassert_equal(FakeMotor_LastSigned(), 300, "run duty must be capped at max");
	zassert_equal(CommandTest_GetStatus().currentDuty, 300);
}

ZTEST(command, test_set_max_duty_reclamps_running_motor)
{
	CommandTest_SetDuty(800);

	const uint8_t run[] = {DornOpcode_Run, 0x01, 0x00, 0x00}; /* fwd, until STOP */
	DornResponse response = {0};

	CommandTest_Process(run, sizeof(run), &response);
	zassert_equal(FakeMotor_LastSigned(), 800, "running at configured duty");

	/* Lower the cap below the current duty while running: it must re-clamp now. */
	const uint8_t setMax[] = {DornOpcode_SetMaxDuty, 0xC8, 0x00}; /* 200 */

	CommandTest_Process(setMax, sizeof(setMax), &response);
	zassert_equal(response.status, DornStatus_Ok);

	zassert_equal(FakeMotor_LastSigned(), 200, "running motor must re-clamp immediately");
	zassert_equal(CommandTest_GetStatus().currentDuty, 200);
}

ZTEST(command, test_get_status_reports_config)
{
	CommandTest_SetDuty(750);

	DornStatusSnapshot snapshot = CommandTest_GetStatus();

	zassert_equal(snapshot.configuredDuty, 750);
	zassert_equal(snapshot.maxDuty, MOTOR_DUTY_MAX_PERMILLE);
	zassert_equal(snapshot.runningDir, 0, "no run issued yet");
	zassert_equal(snapshot.currentDuty, 0, "stopped -> current duty 0");
}

ZTEST(command, test_move_distance_not_supported)
{
	const uint8_t request[] = {DornOpcode_MoveDistance, 0x10, 0x00, 0x00, 0x00};
	DornResponse response = {0};

	CommandTest_Process(request, sizeof(request), &response);

	zassert_equal(response.status, DornStatus_NotSupported);
	zassert_equal(response.opcode, DornOpcode_MoveDistance);
}

ZTEST(command, test_unknown_opcode_reported)
{
	const uint8_t request[] = {0x7F};
	DornResponse response = {0};

	CommandTest_Process(request, sizeof(request), &response);

	zassert_equal(response.status, DornStatus_BadOpcode);
}

ZTEST(command, test_bad_param_reported)
{
	const uint8_t request[] = {DornOpcode_SetDuty, 0xE9, 0x03}; /* 1001 > max */
	DornResponse response = {0};

	CommandTest_Process(request, sizeof(request), &response);

	zassert_equal(response.status, DornStatus_BadParam);
}

ZTEST(command, test_null_response_rejected)
{
	const uint8_t request[] = {DornOpcode_Stop};

	zassert_equal(DornCommand_Process(request, sizeof(request), NULL), DornError_BadParameter);
}

ZTEST(command, test_command_stop_halts_and_cancels_timer)
{
	CommandTest_SetDuty(500);

	/* Start a timed run, then force a stop (as the disconnect failsafe does). */
	const uint8_t run[] = {DornOpcode_Run, 0x01, 0x32, 0x00}; /* fwd, 50 ms */
	DornResponse response = {0};

	CommandTest_Process(run, sizeof(run), &response);

	(void)DornCommand_Stop();

	zassert_equal(CommandTest_GetStatus().runningDir, 0, "command_stop must stop immediately");
	zassert_equal(FakeMotor_LastSigned(), 0, "motor must be left at zero");

	/* The pending auto-stop timer must have been cancelled: nothing should
	 * change the motor state after its original expiry window. */
	k_sleep(K_MSEC(100));
	zassert_equal(CommandTest_GetStatus().runningDir, 0, "must stay stopped (timer cancelled)");
	zassert_equal(FakeMotor_LastSigned(), 0, "no motion after stop");
}

ZTEST(command, test_timed_run_auto_stops)
{
	CommandTest_SetDuty(500);

	/* RUN forward for 50 ms. */
	const uint8_t run[] = {DornOpcode_Run, 0x01, 0x32, 0x00};
	DornResponse response = {0};

	CommandTest_Process(run, sizeof(run), &response);

	zassert_equal(CommandTest_GetStatus().runningDir, 1, "should be running immediately");

	/* Wait past the duration; the timer -> workqueue should stop the motor. */
	k_sleep(K_MSEC(150));

	zassert_equal(CommandTest_GetStatus().runningDir, 0, "timed run must auto-stop");
	zassert_true(FakeMotor_StopCount() >= 1, "auto-stop must call motor_stop");
}

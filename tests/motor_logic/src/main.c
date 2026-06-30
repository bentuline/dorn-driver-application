/**
 * @file main.c
 * @brief Unit tests for the pure H-bridge resolver (DornMotorLogic_Resolve).
 *
 * These run on native_sim with no hardware: they verify the sign->direction
 * mapping, magnitude clamping, and the critical no-shoot-through invariant
 * (the two H-bridge inputs are never both driven).
 */

#include <zephyr/ztest.h>

#include "dorn-motor-logic.h"

ZTEST_SUITE(motor_logic, NULL, NULL, NULL, NULL, NULL);

ZTEST(motor_logic, test_forward_drives_in1_only)
{
	DornMotorOutputs outputs = DornMotorLogic_Resolve(500, MOTOR_DUTY_MAX_PERMILLE);

	zassert_equal(outputs.in1Permille, 500, "forward should drive IN1");
	zassert_equal(outputs.in2Permille, 0, "forward must leave IN2 at zero");
}

ZTEST(motor_logic, test_reverse_drives_in2_only)
{
	DornMotorOutputs outputs = DornMotorLogic_Resolve(-500, MOTOR_DUTY_MAX_PERMILLE);

	zassert_equal(outputs.in1Permille, 0, "reverse must leave IN1 at zero");
	zassert_equal(outputs.in2Permille, 500, "reverse should drive IN2");
}

ZTEST(motor_logic, test_zero_is_coast_both_off)
{
	DornMotorOutputs outputs = DornMotorLogic_Resolve(0, MOTOR_DUTY_MAX_PERMILLE);

	zassert_equal(outputs.in1Permille, 0, "stop must leave IN1 at zero");
	zassert_equal(outputs.in2Permille, 0, "stop must leave IN2 at zero");
}

ZTEST(motor_logic, test_magnitude_clamped_to_max)
{
	DornMotorOutputs forward = DornMotorLogic_Resolve(900, 300);
	DornMotorOutputs reverse = DornMotorLogic_Resolve(-900, 300);

	zassert_equal(forward.in1Permille, 300, "forward magnitude must clamp to max");
	zassert_equal(reverse.in2Permille, 300, "reverse magnitude must clamp to max");
}

ZTEST(motor_logic, test_max_itself_clamped_to_full_scale)
{
	/* A nonsensical max above full-scale must not let duty exceed full scale. */
	DornMotorOutputs outputs = DornMotorLogic_Resolve(5000, 60000);

	zassert_equal(outputs.in1Permille, MOTOR_DUTY_MAX_PERMILLE,
		      "duty must never exceed full scale");
}

ZTEST(motor_logic, test_never_both_outputs_driven)
{
	/* Sweep the full signed range; the shoot-through invariant must always hold. */
	for (int32_t request = -2000; request <= 2000; request += 25) {
		DornMotorOutputs outputs = DornMotorLogic_Resolve(request, MOTOR_DUTY_MAX_PERMILLE);

		zassert_false(outputs.in1Permille != 0 && outputs.in2Permille != 0,
			      "both H-bridge inputs driven at request=%d (shoot-through)",
			      request);
	}
}

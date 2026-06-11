/*
 * Unit tests for the pure H-bridge resolver (motor_resolve).
 *
 * These run on native_sim with no hardware: they verify the sign->direction
 * mapping, magnitude clamping, and the critical no-shoot-through invariant
 * (the two H-bridge inputs are never both driven).
 */

#include <zephyr/ztest.h>

#include "motor_logic.h"

ZTEST_SUITE(motor_logic, NULL, NULL, NULL, NULL, NULL);

ZTEST(motor_logic, test_forward_drives_in1_only)
{
	struct motor_outputs o = motor_resolve(500, MOTOR_DUTY_MAX);

	zassert_equal(o.in1_permille, 500, "forward should drive IN1");
	zassert_equal(o.in2_permille, 0, "forward must leave IN2 at zero");
}

ZTEST(motor_logic, test_reverse_drives_in2_only)
{
	struct motor_outputs o = motor_resolve(-500, MOTOR_DUTY_MAX);

	zassert_equal(o.in1_permille, 0, "reverse must leave IN1 at zero");
	zassert_equal(o.in2_permille, 500, "reverse should drive IN2");
}

ZTEST(motor_logic, test_zero_is_coast_both_off)
{
	struct motor_outputs o = motor_resolve(0, MOTOR_DUTY_MAX);

	zassert_equal(o.in1_permille, 0, "stop must leave IN1 at zero");
	zassert_equal(o.in2_permille, 0, "stop must leave IN2 at zero");
}

ZTEST(motor_logic, test_magnitude_clamped_to_max)
{
	struct motor_outputs fwd = motor_resolve(900, 300);
	struct motor_outputs rev = motor_resolve(-900, 300);

	zassert_equal(fwd.in1_permille, 300, "forward magnitude must clamp to max");
	zassert_equal(rev.in2_permille, 300, "reverse magnitude must clamp to max");
}

ZTEST(motor_logic, test_max_itself_clamped_to_full_scale)
{
	/* A nonsensical max above full-scale must not let duty exceed full scale. */
	struct motor_outputs o = motor_resolve(5000, 60000);

	zassert_equal(o.in1_permille, MOTOR_DUTY_MAX, "duty must never exceed full scale");
}

ZTEST(motor_logic, test_never_both_outputs_driven)
{
	/* Sweep the full signed range; the shoot-through invariant must always hold. */
	for (int32_t req = -2000; req <= 2000; req += 25) {
		struct motor_outputs o = motor_resolve(req, MOTOR_DUTY_MAX);

		zassert_false(o.in1_permille != 0 && o.in2_permille != 0,
			      "both H-bridge inputs driven at req=%d (shoot-through)", req);
	}
}

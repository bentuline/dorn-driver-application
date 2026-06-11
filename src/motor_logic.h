/*
 * Pure H-bridge control logic for the dorn motor driver.
 *
 * This translation unit has no Zephyr or hardware dependencies so it can be
 * unit-tested on the host (native_sim). It maps a signed speed request onto
 * the two H-bridge inputs (IN1 = forward, IN2 = reverse) using sign-magnitude
 * drive, and guarantees the two inputs are never driven simultaneously
 * (no shoot-through).
 */

#ifndef DORN_MOTOR_LOGIC_H_
#define DORN_MOTOR_LOGIC_H_

#include <stdint.h>

/* Full-scale duty, expressed in per-mille (0..1000 = 0..100%). */
#define MOTOR_DUTY_MAX 1000U

/* Resolved per-channel H-bridge duties, in per-mille. At most one is nonzero. */
struct motor_outputs {
	uint16_t in1_permille; /* forward input */
	uint16_t in2_permille; /* reverse input */
};

/*
 * Resolve a signed speed request into per-channel H-bridge duties.
 *
 *   signed_permille > 0 : forward -> IN1 = |req| (clamped), IN2 = 0
 *   signed_permille < 0 : reverse -> IN2 = |req| (clamped), IN1 = 0
 *   signed_permille == 0: coast   -> IN1 = 0, IN2 = 0
 *
 * The magnitude is clamped to [0, max_permille]; max_permille is itself
 * clamped to MOTOR_DUTY_MAX. The result never has both outputs nonzero.
 */
struct motor_outputs motor_resolve(int32_t signed_permille, uint16_t max_permille);

#endif /* DORN_MOTOR_LOGIC_H_ */

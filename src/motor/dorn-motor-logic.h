/**
 * @file dorn-motor-logic.h
 * @brief Pure H-bridge control logic for the dorn motor driver.
 *
 * This translation unit has no Zephyr or hardware dependencies so it can be
 * unit-tested on the host (native_sim). It maps a signed speed request onto
 * the two H-bridge inputs (IN1 = forward, IN2 = reverse) using sign-magnitude
 * drive, and guarantees the two inputs are never driven simultaneously
 * (no shoot-through).
 */

#ifndef DORN_MOTOR_LOGIC_H
#define DORN_MOTOR_LOGIC_H

#include <stdint.h>

/** @brief Full-scale duty, expressed in per-mille (0..1000 = 0..100%). */
#define MOTOR_DUTY_MAX_PERMILLE 1000U

/**
 * @brief Resolved per-channel H-bridge duties, in per-mille.
 *
 * At most one of the two members is nonzero (no shoot-through).
 */
typedef struct {
	uint16_t in1Permille; /**< forward input duty */
	uint16_t in2Permille; /**< reverse input duty */
} DornMotorOutputs;

/**
 * @brief Resolve a signed speed request into per-channel H-bridge duties.
 *
 * signedPermille > 0 drives IN1 (forward); < 0 drives IN2 (reverse);
 * == 0 coasts (both zero). The magnitude is clamped to [0, maxPermille], and
 * maxPermille is itself clamped to MOTOR_DUTY_MAX_PERMILLE. The result never
 * has both outputs nonzero.
 *
 * @param signedPermille Signed duty request in per-mille.
 * @param maxPermille Maximum allowed duty magnitude in per-mille.
 * @return DornMotorOutputs The resolved per-channel duties.
 */
DornMotorOutputs DornMotorLogic_Resolve(int32_t signedPermille, uint16_t maxPermille);

#endif /* DORN_MOTOR_LOGIC_H */

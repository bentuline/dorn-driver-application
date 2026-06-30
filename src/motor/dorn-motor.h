/**
 * @file dorn-motor.h
 * @brief H-bridge DC motor driver (hardware layer).
 *
 * Wraps the two PWM channels (pwm_led0 = IN1/forward, pwm_led1 = IN2/reverse)
 * and drives them via the pure sign-magnitude logic in dorn-motor-logic.h. The
 * safety chokepoint lives here: DornMotor_Set() clamps every request and never
 * drives both inputs at once (no shoot-through).
 */

#ifndef DORN_MOTOR_H
#define DORN_MOTOR_H

#include <stdint.h>

#include "dorn-error.h"

/**
 * @brief Initialise both PWM channels and leave the motor stopped (coast).
 * @return DornError_None on success, DornError_NotReady if a PWM channel is not ready.
 */
DornError DornMotor_Initialize(void);

/**
 * @brief Drive the motor at a signed per-mille duty.
 *
 * Positive drives forward, negative reverse, zero coasts. The magnitude is
 * clamped to the configured maximum duty (see DornMotor_SetMaxDuty). This is the
 * single hard chokepoint: no caller can exceed the cap.
 *
 * @param signedPermille Signed duty in per-mille (> 0 fwd, < 0 rev, 0 stop).
 * @return DornError_None on success, DornError_Hardware on a PWM driver failure.
 */
DornError DornMotor_Set(int32_t signedPermille);

/**
 * @brief Stop the motor (coast: both H-bridge inputs driven to 0%).
 *
 * Coast is the safe default for the disconnect failsafe; a future brake mode
 * (both inputs high) could be added if holding torque is required.
 *
 * @return DornError_None on success, DornError_Hardware on a PWM driver failure.
 */
DornError DornMotor_Stop(void);

/**
 * @brief Set the maximum allowed duty magnitude.
 *
 * Applies to every subsequent DornMotor_Set(); the value is clamped to
 * MOTOR_DUTY_MAX_PERMILLE. The caller must re-apply the current setpoint if it
 * wants a running motor re-clamped immediately.
 *
 * @param maxPermille Maximum duty magnitude in per-mille.
 */
void DornMotor_SetMaxDuty(uint16_t maxPermille);

/**
 * @brief Current maximum allowed duty.
 * @return uint16_t The cap in per-mille.
 */
uint16_t DornMotor_GetMaxDuty(void);

#endif /* DORN_MOTOR_H */

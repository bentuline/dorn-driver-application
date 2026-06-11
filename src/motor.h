/*
 * H-bridge DC motor driver (hardware layer).
 *
 * Wraps the two PWM channels (pwm_led0 = IN1/forward, pwm_led1 = IN2/reverse)
 * and drives them via the pure sign-magnitude logic in motor_logic.h. The
 * safety chokepoint lives here: motor_set() clamps every request and never
 * drives both inputs at once (no shoot-through).
 */

#ifndef DORN_MOTOR_H_
#define DORN_MOTOR_H_

#include <stdint.h>

/*
 * Initialise both PWM channels and leave the motor stopped (coast).
 * Returns 0 on success, -ENODEV if a PWM channel is not ready.
 */
int motor_init(void);

/*
 * Drive the motor at a signed per-mille duty:
 *   > 0 forward, < 0 reverse, 0 = stop (coast).
 * The magnitude is clamped to the configured maximum duty (see
 * motor_set_max_duty). This is the single hard chokepoint: no caller can
 * exceed the cap, regardless of what it requests.
 * Returns 0 on success or a negative errno from the PWM driver.
 */
int motor_set(int32_t signed_permille);

/*
 * Stop the motor. Stop semantics are *coast* (both H-bridge inputs driven to
 * 0% -> outputs float). This is the safe default for the disconnect failsafe;
 * a future brake mode (both inputs high) could be added if holding torque is
 * required.
 * Returns 0 on success.
 */
int motor_stop(void);

/*
 * Set the maximum allowed duty magnitude (per-mille, clamped to MOTOR_DUTY_MAX).
 * Applies to every subsequent motor_set(); the caller is responsible for
 * re-applying the current setpoint if it wants a running motor re-clamped now.
 */
void motor_set_max_duty(uint16_t max_permille);

/* Current maximum allowed duty (per-mille). */
uint16_t motor_get_max_duty(void);

#endif /* DORN_MOTOR_H_ */

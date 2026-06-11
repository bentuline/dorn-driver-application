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
 * The magnitude is clamped to full scale (MOTOR_DUTY_MAX).
 * Returns 0 on success or a negative errno from the PWM driver.
 */
int motor_set(int32_t signed_permille);

/* Stop the motor (coast: both inputs to 0). Returns 0 on success. */
int motor_stop(void);

#endif /* DORN_MOTOR_H_ */

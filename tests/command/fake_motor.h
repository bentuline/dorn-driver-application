/**
 * @file fake_motor.h
 * @brief Test double for the motor hardware layer.
 *
 * Records the last signed duty request and call counts instead of touching
 * PWM, so command dispatch can be tested on native_sim without hardware.
 */

#ifndef FAKE_MOTOR_H
#define FAKE_MOTOR_H

#include <stdint.h>

/** @brief Reset all recorded state (counters, last value, max duty). */
void FakeMotor_Reset(void);

/** @brief Last signed duty passed to Motor_Set (clamped), per-mille. */
int32_t FakeMotor_LastSigned(void);

/** @brief Number of Motor_Set calls since reset. */
int FakeMotor_SetCount(void);

/** @brief Number of Motor_Stop calls since reset. */
int FakeMotor_StopCount(void);

#endif /* FAKE_MOTOR_H */

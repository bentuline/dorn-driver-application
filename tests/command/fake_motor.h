/*
 * Test double for the motor hardware layer. Records the last signed duty
 * request and call counts instead of touching PWM, so command dispatch can be
 * tested on native_sim without hardware.
 */

#ifndef DORN_FAKE_MOTOR_H_
#define DORN_FAKE_MOTOR_H_

#include <stdint.h>

void fake_motor_reset(void);
int32_t fake_motor_last_signed(void);
int fake_motor_set_count(void);
int fake_motor_stop_count(void);

#endif /* DORN_FAKE_MOTOR_H_ */

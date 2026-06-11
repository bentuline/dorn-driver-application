#include <errno.h>

#include <zephyr/device.h>
#include <zephyr/drivers/pwm.h>

#include "motor.h"
#include "motor_logic.h"

/* pwm_led0 -> H-bridge IN1 (forward), pwm_led1 -> H-bridge IN2 (reverse). */
static const struct pwm_dt_spec in1 = PWM_DT_SPEC_GET(DT_NODELABEL(pwm_led0));
static const struct pwm_dt_spec in2 = PWM_DT_SPEC_GET(DT_NODELABEL(pwm_led1));

/* Configurable safety cap on duty magnitude; defaults to full scale. */
static uint16_t motor_max = MOTOR_DUTY_MAX;

/* per-mille (0..MOTOR_DUTY_MAX) -> pulse width in ns for a given channel. */
static uint32_t permille_to_pulse(const struct pwm_dt_spec *spec, uint16_t permille)
{
	return (uint32_t)(((uint64_t)spec->period * permille) / MOTOR_DUTY_MAX);
}

/*
 * Apply resolved outputs. motor_resolve() guarantees at most one channel is
 * nonzero; we still drive the zero-bound channel first so a direction change
 * can never leave both inputs momentarily high (no shoot-through).
 */
static int apply(struct motor_outputs o)
{
	int err;

	if (o.in1_permille == 0U) {
		err = pwm_set_pulse_dt(&in1, permille_to_pulse(&in1, 0U));
		if (err) {
			return err;
		}
		return pwm_set_pulse_dt(&in2, permille_to_pulse(&in2, o.in2_permille));
	}

	err = pwm_set_pulse_dt(&in2, permille_to_pulse(&in2, 0U));
	if (err) {
		return err;
	}
	return pwm_set_pulse_dt(&in1, permille_to_pulse(&in1, o.in1_permille));
}

int motor_init(void)
{
	motor_max = MOTOR_DUTY_MAX;

	if (!pwm_is_ready_dt(&in1) || !pwm_is_ready_dt(&in2)) {
		return -ENODEV;
	}

	/* Safe default: stopped before anything else runs. */
	return motor_stop();
}

int motor_set(int32_t signed_permille)
{
	return apply(motor_resolve(signed_permille, motor_max));
}

int motor_stop(void)
{
	return apply(motor_resolve(0, motor_max));
}

void motor_set_max_duty(uint16_t max_permille)
{
	motor_max = (max_permille > MOTOR_DUTY_MAX) ? MOTOR_DUTY_MAX : max_permille;
}

uint16_t motor_get_max_duty(void)
{
	return motor_max;
}

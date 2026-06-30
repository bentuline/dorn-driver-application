/**
 * @file dorn-motor.c
 * @brief H-bridge DC motor driver implementation over two PWM channels.
 */

#include <zephyr/device.h>
#include <zephyr/drivers/pwm.h>

#include "dorn-motor.h"
#include "dorn-motor-logic.h"

/** @brief pwm_led0 -> H-bridge IN1 (forward). */
static const struct pwm_dt_spec _in1 = PWM_DT_SPEC_GET(DT_NODELABEL(pwm_led0));

/** @brief pwm_led1 -> H-bridge IN2 (reverse). */
static const struct pwm_dt_spec _in2 = PWM_DT_SPEC_GET(DT_NODELABEL(pwm_led1));

/** @brief Configurable safety cap on duty magnitude; defaults to full scale. */
static uint16_t _maxDutyPermille = MOTOR_DUTY_MAX_PERMILLE;

/**
 * @brief Convert a per-mille duty into a pulse width for a PWM channel.
 * @param spec The PWM channel specification.
 * @param permille Duty in per-mille (0..MOTOR_DUTY_MAX_PERMILLE).
 * @return uint32_t The pulse width in nanoseconds.
 */
static uint32_t DornMotor_PermilleToPulse(const struct pwm_dt_spec *spec, uint16_t permille)
{
	return (uint32_t)(((uint64_t)spec->period * permille) / MOTOR_DUTY_MAX_PERMILLE);
}

/**
 * @brief Apply resolved outputs to the H-bridge.
 *
 * DornMotorLogic_Resolve() guarantees at most one channel is nonzero; the
 * zero-bound channel is driven first so a direction change can never leave
 * both inputs momentarily high (no shoot-through).
 *
 * @param outputs The per-channel duties to apply.
 * @return DornError_None on success, DornError_Hardware on a PWM driver failure.
 */
static DornError DornMotor_Apply(DornMotorOutputs outputs)
{
	const struct pwm_dt_spec *firstSpec = NULL;
	const struct pwm_dt_spec *secondSpec = NULL;
	uint16_t secondPermille = 0U;

	if (outputs.in1Permille == 0U) {
		firstSpec = &_in1;
		secondSpec = &_in2;
		secondPermille = outputs.in2Permille;
	}
	else {
		firstSpec = &_in2;
		secondSpec = &_in1;
		secondPermille = outputs.in1Permille;
	}

	int firstResult = pwm_set_pulse_dt(firstSpec, DornMotor_PermilleToPulse(firstSpec, 0U));

	if (firstResult != 0) {
		return DornError_Hardware;
	}

	int secondResult =
		pwm_set_pulse_dt(secondSpec, DornMotor_PermilleToPulse(secondSpec, secondPermille));

	if (secondResult != 0) {
		return DornError_Hardware;
	}

	return DornError_None;
}

DornError DornMotor_Initialize(void)
{
	_maxDutyPermille = MOTOR_DUTY_MAX_PERMILLE;

	if (!pwm_is_ready_dt(&_in1) || !pwm_is_ready_dt(&_in2)) {
		return DornError_NotReady;
	}

	/* Safe default: stopped before anything else runs. */
	return DornMotor_Stop();
}

DornError DornMotor_Set(int32_t signedPermille)
{
	return DornMotor_Apply(DornMotorLogic_Resolve(signedPermille, _maxDutyPermille));
}

DornError DornMotor_Stop(void)
{
	return DornMotor_Apply(DornMotorLogic_Resolve(0, _maxDutyPermille));
}

void DornMotor_SetMaxDuty(uint16_t maxPermille)
{
	if (maxPermille > MOTOR_DUTY_MAX_PERMILLE) {
		maxPermille = MOTOR_DUTY_MAX_PERMILLE;
	}

	_maxDutyPermille = maxPermille;
}

uint16_t DornMotor_GetMaxDuty(void)
{
	return _maxDutyPermille;
}

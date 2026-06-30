/**
 * @file dorn-motor-logic.c
 * @brief Implementation of the pure H-bridge resolver.
 */

#include "dorn-motor-logic.h"

DornMotorOutputs DornMotorLogic_Resolve(int32_t signedPermille, uint16_t maxPermille)
{
	DornMotorOutputs outputs = {0U, 0U};

	if (maxPermille > MOTOR_DUTY_MAX_PERMILLE) {
		maxPermille = MOTOR_DUTY_MAX_PERMILLE;
	}

	int32_t magnitude = (signedPermille < 0) ? -signedPermille : signedPermille;

	if (magnitude > (int32_t)maxPermille) {
		magnitude = (int32_t)maxPermille;
	}

	if (signedPermille > 0) {
		outputs.in1Permille = (uint16_t)magnitude;
	}
	else if (signedPermille < 0) {
		outputs.in2Permille = (uint16_t)magnitude;
	}
	/* signedPermille == 0 -> both remain 0 (coast) */

	return outputs;
}

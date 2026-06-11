#include "motor_logic.h"

struct motor_outputs motor_resolve(int32_t signed_permille, uint16_t max_permille)
{
	struct motor_outputs out = {0U, 0U};

	if (max_permille > MOTOR_DUTY_MAX) {
		max_permille = MOTOR_DUTY_MAX;
	}

	int32_t magnitude = (signed_permille < 0) ? -signed_permille : signed_permille;

	if (magnitude > (int32_t)max_permille) {
		magnitude = (int32_t)max_permille;
	}

	if (signed_permille > 0) {
		out.in1_permille = (uint16_t)magnitude;
	} else if (signed_permille < 0) {
		out.in2_permille = (uint16_t)magnitude;
	}
	/* signed_permille == 0 -> both remain 0 (coast) */

	return out;
}

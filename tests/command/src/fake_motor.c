#include "motor.h"
#include "motor_logic.h"
#include "fake_motor.h"

static int32_t last_signed;
static int set_count;
static int stop_count;
static uint16_t max_duty = MOTOR_DUTY_MAX;

void fake_motor_reset(void)
{
	last_signed = 0;
	set_count = 0;
	stop_count = 0;
	max_duty = MOTOR_DUTY_MAX;
}

int32_t fake_motor_last_signed(void)
{
	return last_signed;
}

int fake_motor_set_count(void)
{
	return set_count;
}

int fake_motor_stop_count(void)
{
	return stop_count;
}

int motor_init(void)
{
	fake_motor_reset();
	return 0;
}

int motor_set(int32_t signed_permille)
{
	/* Mirror the real chokepoint: clamp to the configured max via the same
	 * pure resolver, so the fake faithfully enforces the cap. */
	struct motor_outputs o = motor_resolve(signed_permille, max_duty);

	last_signed = (int32_t)o.in1_permille - (int32_t)o.in2_permille;
	set_count++;
	return 0;
}

int motor_stop(void)
{
	last_signed = 0;
	stop_count++;
	return 0;
}

void motor_set_max_duty(uint16_t max_permille)
{
	max_duty = (max_permille > MOTOR_DUTY_MAX) ? MOTOR_DUTY_MAX : max_permille;
}

uint16_t motor_get_max_duty(void)
{
	return max_duty;
}

#include "motor.h"
#include "fake_motor.h"

static int32_t last_signed;
static int set_count;
static int stop_count;

void fake_motor_reset(void)
{
	last_signed = 0;
	set_count = 0;
	stop_count = 0;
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
	last_signed = signed_permille;
	set_count++;
	return 0;
}

int motor_stop(void)
{
	last_signed = 0;
	stop_count++;
	return 0;
}

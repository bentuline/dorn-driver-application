/**
 * @file fake-dorn-motor.c
 * @brief Implementation of the motor test double.
 */

#include "dorn-motor.h"
#include "dorn-motor-logic.h"
#include "fake-dorn-motor.h"

static int32_t _lastSigned = 0;
static int _setCount = 0;
static int _stopCount = 0;
static uint16_t _maxDutyPermille = MOTOR_DUTY_MAX_PERMILLE;

void FakeMotor_Reset(void)
{
	_lastSigned = 0;
	_setCount = 0;
	_stopCount = 0;
	_maxDutyPermille = MOTOR_DUTY_MAX_PERMILLE;
}

int32_t FakeMotor_LastSigned(void)
{
	return _lastSigned;
}

int FakeMotor_SetCount(void)
{
	return _setCount;
}

int FakeMotor_StopCount(void)
{
	return _stopCount;
}

DornError DornMotor_Initialize(void)
{
	FakeMotor_Reset();
	return DornError_None;
}

DornError DornMotor_Set(int32_t signedPermille)
{
	/* Mirror the real chokepoint: clamp to the configured max via the same
	 * pure resolver, so the fake faithfully enforces the cap. */
	DornMotorOutputs outputs = DornMotorLogic_Resolve(signedPermille, _maxDutyPermille);

	_lastSigned = (int32_t)outputs.in1Permille - (int32_t)outputs.in2Permille;
	_setCount++;
	return DornError_None;
}

DornError DornMotor_Stop(void)
{
	_lastSigned = 0;
	_stopCount++;
	return DornError_None;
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

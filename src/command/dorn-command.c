/**
 * @file dorn-command.c
 * @brief Implementation of dorn command dispatch.
 */

#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>

#if defined(CONFIG_SETTINGS)
#include <zephyr/settings/settings.h>
#endif

#include "dorn-command.h"
#include "dorn-motor.h"
#include "dorn-motor-logic.h"
#include "dorn-protocol.h"

/** @brief Default configured duty: 0 (no motion until a speed is set). */
#define COMMAND_DEFAULT_DUTY_PERMILLE 0U

/** @brief Direction value representing a stopped motor. */
#define COMMAND_DIRECTION_STOPPED 0

/** @brief Settings subtree and keys for persisted configuration. */
#define COMMAND_SETTINGS_SUBTREE   "dorn"
#define COMMAND_SETTINGS_LEAF_DUTY "duty"
#define COMMAND_SETTINGS_LEAF_MAX  "max"
#define COMMAND_SETTINGS_KEY_DUTY  COMMAND_SETTINGS_SUBTREE "/" COMMAND_SETTINGS_LEAF_DUTY
#define COMMAND_SETTINGS_KEY_MAX   COMMAND_SETTINGS_SUBTREE "/" COMMAND_SETTINGS_LEAF_MAX

/** @brief Configured speed in per-mille. Modified only via dispatch. */
static uint16_t _configuredDutyPermille = COMMAND_DEFAULT_DUTY_PERMILLE;

/** @brief Current applied direction: -1 reverse, 0 stopped, +1 forward. */
static int8_t _currentDir = COMMAND_DIRECTION_STOPPED;

/** @brief Timer that auto-stops a timed RUN. */
static struct k_timer _runTimer;

/** @brief Deferred work that performs the auto-stop off the timer ISR. */
static struct k_work _stopWork;

/**
 * @brief Compute the duty actually applied: configured, capped by the motor max.
 * @return uint16_t The effective duty in per-mille.
 */
static uint16_t DornCommand_EffectiveDuty(void)
{
	return MIN(_configuredDutyPermille, DornMotor_GetMaxDuty());
}

/**
 * @brief Stop the motor and mark the state stopped.
 * @return DornError_None on success, otherwise a motor error.
 */
static DornError DornCommand_MotorOff(void)
{
	DornError error = DornMotor_Stop();

	_currentDir = COMMAND_DIRECTION_STOPPED;
	return error;
}

/**
 * @brief Re-issue the current setpoint so a running motor reflects new limits.
 * @return DornError_None on success or when stopped, otherwise a motor error.
 */
static DornError DornCommand_ApplySetpoint(void)
{
	if (_currentDir == COMMAND_DIRECTION_STOPPED) {
		return DornError_None;
	}

	return DornMotor_Set((int32_t)DornCommand_EffectiveDuty() * _currentDir);
}

/**
 * @brief Work handler that stops the motor when a timed run expires.
 * @param work The work item (unused).
 */
static void DornCommand_StopWorkHandler(struct k_work *work)
{
	(void)work;
	(void)DornCommand_MotorOff();
}

/**
 * @brief Timer expiry callback; defers the stop to the system workqueue.
 * @param timer The expired timer (unused).
 */
static void DornCommand_RunTimerExpiry(struct k_timer *timer)
{
	(void)timer;
	(void)k_work_submit(&_stopWork);
}

/**
 * @brief Fill a status snapshot from the current dispatch/motor state.
 * @param snapshot Destination snapshot (must not be NULL).
 */
static void DornCommand_FillStatus(DornStatusSnapshot *snapshot)
{
	snapshot->runningDir = _currentDir;
	snapshot->currentDuty =
		(_currentDir != COMMAND_DIRECTION_STOPPED) ? DornCommand_EffectiveDuty() : 0U;
	snapshot->configuredDuty = _configuredDutyPermille;
	snapshot->maxDuty = DornMotor_GetMaxDuty();
	snapshot->faultFlags = 0U;
}

/**
 * @brief Execute a RUN command (set direction/duty, schedule auto-stop).
 * @param command The decoded RUN command (must not be NULL).
 * @return DornError_None on success, otherwise a motor error.
 */
static DornError DornCommand_DoRun(const DornCommand *command)
{
	/* Cancel any pending timed auto-stop before changing state. */
	k_timer_stop(&_runTimer);

	if (command->run.dir == COMMAND_DIRECTION_STOPPED) {
		return DornCommand_MotorOff();
	}

	DornError error = DornMotor_Set((int32_t)DornCommand_EffectiveDuty() * command->run.dir);

	if (error != DornError_None) {
		return error;
	}

	_currentDir = command->run.dir;

	if (command->run.durationMs > 0U) {
		k_timer_start(&_runTimer, K_MSEC(command->run.durationMs), K_NO_WAIT);
	}

	return DornError_None;
}

/**
 * @brief Persist the configured duty. Best-effort: persistence failure is
 * non-fatal to the active session. No-op without CONFIG_SETTINGS.
 */
static void DornCommand_PersistDuty(void)
{
#if defined(CONFIG_SETTINGS)
	(void)settings_save_one(COMMAND_SETTINGS_KEY_DUTY, &_configuredDutyPermille,
				sizeof(_configuredDutyPermille));
#endif
}

/**
 * @brief Persist the max duty. Best-effort. No-op without CONFIG_SETTINGS.
 */
static void DornCommand_PersistMax(void)
{
#if defined(CONFIG_SETTINGS)
	uint16_t value = DornMotor_GetMaxDuty();

	(void)settings_save_one(COMMAND_SETTINGS_KEY_MAX, &value, sizeof(value));
#endif
}

#if defined(CONFIG_SETTINGS)
/**
 * @brief Settings load callback for the "dorn" subtree.
 * @param key Leaf key name relative to the subtree.
 * @param length Stored value length in bytes.
 * @param readCb Callback used to read the stored value.
 * @param cbArg Opaque argument for @p readCb.
 * @return 0 on success, or a negative errno on failure.
 */
static int DornCommand_SettingsSet(const char *key,
	size_t length,
	settings_read_cb readCb,
	void *cbArg)
{
	const char *next = NULL;
	uint16_t value = 0U;

	if (settings_name_steq(key, COMMAND_SETTINGS_LEAF_DUTY, &next) && next == NULL) {
		if (length != sizeof(value)) {
			return -EINVAL;
		}

		if (readCb(cbArg, &value, sizeof(value)) < 0) {
			return -EIO;
		}

		if (value <= MOTOR_DUTY_MAX_PERMILLE) {
			_configuredDutyPermille = value;
		}

		return 0;
	}

	if (settings_name_steq(key, COMMAND_SETTINGS_LEAF_MAX, &next) && next == NULL) {
		if (length != sizeof(value)) {
			return -EINVAL;
		}

		if (readCb(cbArg, &value, sizeof(value)) < 0) {
			return -EIO;
		}

		DornMotor_SetMaxDuty(value);
		return 0;
	}

	return -ENOENT;
}

SETTINGS_STATIC_HANDLER_DEFINE(dorn, COMMAND_SETTINGS_SUBTREE, NULL, DornCommand_SettingsSet, NULL,
			       NULL);
#endif /* CONFIG_SETTINGS */

/**
 * @brief Dispatch a decoded command to the motor and report a wire status.
 * @param command The decoded command (must not be NULL).
 * @return DornStatus The wire status for the response.
 */
static DornStatus DornCommand_Dispatch(const DornCommand *command)
{
	switch (command->opcode) {

	case DornOpcode_SetDuty:
	{
		_configuredDutyPermille = command->setDuty.dutyPermille;
		DornCommand_PersistDuty();
		return DornStatus_Ok;
	}

	case DornOpcode_SetMaxDuty:
	{
		DornMotor_SetMaxDuty(command->setMaxDuty.maxPermille);

		DornError error = DornCommand_ApplySetpoint(); /* re-clamp a running motor now */

		DornCommand_PersistMax();
		return (error == DornError_None) ? DornStatus_Ok : DornStatus_Fault;
	}

	case DornOpcode_Run:
	{
		DornError error = DornCommand_DoRun(command);

		return (error == DornError_None) ? DornStatus_Ok : DornStatus_Fault;
	}

	case DornOpcode_Stop:
	{
		k_timer_stop(&_runTimer);

		DornError error = DornCommand_MotorOff();

		return (error == DornError_None) ? DornStatus_Ok : DornStatus_Fault;
	}

	case DornOpcode_GetStatus:
		return DornStatus_Ok;

	case DornOpcode_MoveDistance:
		/* Reserved: requires encoder feedback (not yet implemented). */
		return DornStatus_NotSupported;

	default:
		return DornStatus_BadOpcode;
	}
}

DornError DornCommand_Stop(void)
{
	k_timer_stop(&_runTimer);
	return DornCommand_MotorOff();
}

DornError DornCommand_Initialize(void)
{
	_configuredDutyPermille = COMMAND_DEFAULT_DUTY_PERMILLE;
	_currentDir = COMMAND_DIRECTION_STOPPED;

	k_timer_init(&_runTimer, DornCommand_RunTimerExpiry, NULL);
	k_work_init(&_stopWork, DornCommand_StopWorkHandler);

	DornError error = DornMotor_Initialize();

#if defined(CONFIG_SETTINGS)
	/* Restore persisted duty/max over the safe defaults set above. */
	if (settings_subsys_init() == 0) {
		(void)settings_load_subtree(COMMAND_SETTINGS_SUBTREE);
	}
#endif

	return error;
}

DornError DornCommand_Process(const uint8_t *request,
	size_t requestLength,
	DornResponse *response)
{
	if (response == NULL) {
		return DornError_BadParameter;
	}

	DornCommand command = {0};

	response->hasSnapshot = false;
	response->opcode = (request != NULL && requestLength >= 1U) ? request[0] : 0U;

	DornStatus decodeStatus = DornProtocol_Decode(request, requestLength, &command);

	if (decodeStatus != DornStatus_Ok) {
		response->status = decodeStatus;
		return DornError_None;
	}

	response->opcode = command.opcode;
	response->status = DornCommand_Dispatch(&command);

	if (command.opcode == DornOpcode_GetStatus && response->status == DornStatus_Ok) {
		response->hasSnapshot = true;
		DornCommand_FillStatus(&response->snapshot);
	}

	return DornError_None;
}

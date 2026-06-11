#include <errno.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>

#if defined(CONFIG_SETTINGS)
#include <zephyr/settings/settings.h>
#endif

#include "command.h"
#include "motor.h"
#include "motor_logic.h"
#include "protocol.h"

/* Runtime/config state. configured_duty defaults to 0 (safe: no motion until
 * the speed is set). The duty cap lives in the motor layer (single source of
 * truth); we read it via motor_get_max_duty(). */
static uint16_t configured_duty;
static int8_t current_dir; /* -1 reverse, 0 stopped, +1 forward */

/*
 * Persistence (settings/NVS). Configured duty and max-duty are stored under
 * the "dorn" subtree and reloaded at init. Compiled out when CONFIG_SETTINGS
 * is absent (e.g. host unit tests), leaving behavior otherwise identical.
 */
#if defined(CONFIG_SETTINGS)
static int dorn_settings_set(const char *name, size_t len, settings_read_cb read_cb,
			     void *cb_arg)
{
	const char *next;
	uint16_t value;

	if (settings_name_steq(name, "duty", &next) && next == NULL) {
		if (len != sizeof(value)) {
			return -EINVAL;
		}
		if (read_cb(cb_arg, &value, sizeof(value)) < 0) {
			return -EIO;
		}
		if (value <= MOTOR_DUTY_MAX) {
			configured_duty = value;
		}
		return 0;
	}

	if (settings_name_steq(name, "max", &next) && next == NULL) {
		if (len != sizeof(value)) {
			return -EINVAL;
		}
		if (read_cb(cb_arg, &value, sizeof(value)) < 0) {
			return -EIO;
		}
		motor_set_max_duty(value);
		return 0;
	}

	return -ENOENT;
}

SETTINGS_STATIC_HANDLER_DEFINE(dorn, "dorn", NULL, dorn_settings_set, NULL, NULL);

static void persist_duty(void)
{
	(void)settings_save_one("dorn/duty", &configured_duty, sizeof(configured_duty));
}

static void persist_max(void)
{
	uint16_t value = motor_get_max_duty();

	(void)settings_save_one("dorn/max", &value, sizeof(value));
}
#else
static inline void persist_duty(void) {}
static inline void persist_max(void) {}
#endif /* CONFIG_SETTINGS */

/* Timed RUN auto-stop. The timer fires in ISR/clock context, so the actual
 * stop is deferred to the system workqueue (cannot drive PWM from an ISR). */
static struct k_timer run_timer;
static struct k_work stop_work;

static uint16_t effective_duty(void)
{
	return MIN(configured_duty, motor_get_max_duty());
}

static void motor_off(void)
{
	(void)motor_stop();
	current_dir = 0;
}

/* Re-issue the current setpoint (e.g. after the duty cap changes) so a running
 * motor immediately reflects the new effective duty. No-op when stopped. */
static void apply_setpoint(void)
{
	if (current_dir != 0) {
		(void)motor_set((int32_t)effective_duty() * current_dir);
	}
}

static void stop_work_handler(struct k_work *work)
{
	ARG_UNUSED(work);
	motor_off();
}

static void run_timer_expiry(struct k_timer *timer)
{
	ARG_UNUSED(timer);
	k_work_submit(&stop_work);
}

void command_stop(void)
{
	k_timer_stop(&run_timer);
	motor_off();
}

void command_init(void)
{
	configured_duty = 0U;
	current_dir = 0;

	k_timer_init(&run_timer, run_timer_expiry, NULL);
	k_work_init(&stop_work, stop_work_handler);

	(void)motor_init();

#if defined(CONFIG_SETTINGS)
	/* Restore persisted duty/max over the safe defaults set above. */
	if (settings_subsys_init() == 0) {
		(void)settings_load_subtree("dorn");
	}
#endif
}

static void fill_status(struct dorn_status_snapshot *s)
{
	s->running_dir = current_dir;
	s->current_duty = (current_dir != 0) ? effective_duty() : 0U;
	s->configured_duty = configured_duty;
	s->max_duty = motor_get_max_duty();
	s->fault_flags = 0U;
}

static void do_run(const struct dorn_cmd *cmd)
{
	/* Cancel any pending timed auto-stop before changing state. */
	k_timer_stop(&run_timer);

	if (cmd->run.dir == 0) {
		motor_off();
		return;
	}

	int32_t signed_duty = (int32_t)effective_duty() * cmd->run.dir;

	(void)motor_set(signed_duty);
	current_dir = cmd->run.dir;

	if (cmd->run.duration_ms > 0U) {
		k_timer_start(&run_timer, K_MSEC(cmd->run.duration_ms), K_NO_WAIT);
	}
}

static enum dorn_status dispatch(const struct dorn_cmd *cmd)
{
	switch (cmd->opcode) {
	case DORN_OP_SET_DUTY:
		configured_duty = cmd->set_duty.duty_permille;
		persist_duty();
		return DORN_ST_OK;

	case DORN_OP_SET_MAX_DUTY:
		motor_set_max_duty(cmd->set_max_duty.max_permille);
		apply_setpoint(); /* re-clamp a running motor immediately */
		persist_max();
		return DORN_ST_OK;

	case DORN_OP_RUN:
		do_run(cmd);
		return DORN_ST_OK;

	case DORN_OP_STOP:
		command_stop();
		return DORN_ST_OK;

	case DORN_OP_GET_STATUS:
		return DORN_ST_OK;

	case DORN_OP_MOVE_DISTANCE:
		/* Reserved: requires encoder feedback (not yet implemented). */
		return DORN_ST_NOT_SUPPORTED;

	default:
		return DORN_ST_BAD_OPCODE;
	}
}

void command_process(const uint8_t *req, size_t req_len, struct dorn_rsp *rsp)
{
	struct dorn_cmd cmd = {0};

	rsp->has_snapshot = false;
	rsp->opcode = (req != NULL && req_len >= 1U) ? req[0] : 0U;

	enum dorn_status decode_st = protocol_decode(req, req_len, &cmd);

	if (decode_st != DORN_ST_OK) {
		rsp->status = decode_st;
		return;
	}

	rsp->opcode = cmd.opcode;
	rsp->status = dispatch(&cmd);

	if (cmd.opcode == DORN_OP_GET_STATUS && rsp->status == DORN_ST_OK) {
		rsp->has_snapshot = true;
		fill_status(&rsp->snapshot);
	}
}

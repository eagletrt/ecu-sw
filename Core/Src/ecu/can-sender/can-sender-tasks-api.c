/*!
 * \file can-sender-tasks-api.c
 * \date 2026-12-12
 * \authors Thomas Moretti [majorfrost173@gmail.com]
 *
 * \brief Implementation of the CAN sender tasks module.
 */

#include "can-sender-tasks-api.h"
#include "can-sender-api.h"
#include "tasks-api.h"
#include "can-primary.h"

static_assert(CAN_SENDER_MESSAGE_COUNT <= TASKS_MAX_COUNT, "The task count exceeds the maximum amount of tasks allowed. Increase TASKS_MAX_COUNT or remove some task.");

/*! \brief Internal state of the CAN sender tasks module. */
EAGLETRT_STATIC struct CanSenderTasksHandler can_sender_tasks_handler;

/*!
 * \brief Initialize the settings of a sender task.
 *
 * \param id Identifier of the message in CanSenderMessageId.
 * \param prio Priority suffix, LOW or HIGH.
 * \param period Sending period in milliseconds.
 */
#define TASK(id, prio, period)                          \
    [(id)] = {                                          \
        .priority = (CAN_SENDER_TASKS_PRIORITY_##prio), \
        .period_ms = (period),                          \
    }

/*! \brief Priority and period of each sender task, indexed by CanSenderMessageId. */
EAGLETRT_STATIC struct CanSenderTask can_sender_tasks[CAN_SENDER_MESSAGE_COUNT] = {
    // clang-format off
    TASK(CAN_SENDER_MESSAGE_ECU_FSM,                 HIGH, can_primary_cycle_time_ecufsm),
    TASK(CAN_SENDER_MESSAGE_ECU_VERSION,             LOW,  can_primary_cycle_time_ecuversion),
    TASK(CAN_SENDER_MESSAGE_ECU_VERSION_INFO,        LOW,  can_primary_cycle_time_ecuversioninfo),
    TASK(CAN_SENDER_MESSAGE_ECU_LIBCAN_VERSION,      LOW,  can_primary_cycle_time_eculibcanversion),
    TASK(CAN_SENDER_MESSAGE_ECU_LIBCAN_VERSION_INFO, LOW,  can_primary_cycle_time_eculibcanversioninfo),
    TASK(CAN_SENDER_MESSAGE_MOTOR_TEMPERATURE,       HIGH, can_primary_cycle_time_motortemperature),
    TASK(CAN_SENDER_MESSAGE_INVERTER_TEMPERATURE,    HIGH, can_primary_cycle_time_invertertemperature),
    TASK(CAN_SENDER_MESSAGE_BMS_SET,                 HIGH, can_primary_cycle_time_bmsset),
    TASK(CAN_SENDER_MESSAGE_SHUTDOWN_ECU,            HIGH, can_primary_cycle_time_shutdownecu),
    TASK(CAN_SENDER_MESSAGE_INVERTER_TELEMETRY,      HIGH, can_primary_cycle_time_invertertelemetry),
    TASK(CAN_SENDER_MESSAGE_ECU_TORQUE_REQUESTED,    HIGH, can_primary_cycle_time_ecutorquerequested),
    TASK(CAN_SENDER_MESSAGE_MOTOR_TORQUE_READINGS,   HIGH, can_primary_cycle_time_motortorquereadings),
    TASK(CAN_SENDER_MESSAGE_MOTOR_SPEED,             HIGH, can_primary_cycle_time_motorspeed),
    TASK(CAN_SENDER_MESSAGE_CONTROL_MAPS,            HIGH, can_primary_cycle_time_controlmaps),
    // clang-format on
};

#undef TASK

/*!
 * \brief Task function that builds and sends one message.
 *
 * \details Nothing is sent if the message cannot be built.
 *
 * \param[in] message_id Task identifier, equal to the CanSenderMessageId of the message.
 */
EAGLETRT_STATIC void prv_can_sender_tasks_run(uint8_t message_id) {
    can_sender_api_send_message(message_id);
}

enum CanSenderTasksReturnCode can_sender_tasks_api_init(struct CanSenderTasksConfig *config) {
    if (config == NULL || config->get_tick == NULL) {
        return CAN_SENDER_TASKS_RC_NULL_POINTER;
    }

    memset(&can_sender_tasks_handler, 0U, sizeof(struct CanSenderTasksHandler));

    can_sender_tasks_handler.config = config;

    TaskList tasks = { 0 };

    for (uint8_t i = 0U; i < CAN_SENDER_MESSAGE_COUNT; ++i) {
        const uint32_t period_ms = can_sender_tasks[i].period_ms;

        if (period_ms == 0U) {
            return CAN_SENDER_TASKS_RC_INVALID_PERIOD;
        }

        tasks[i].task_id = i;
        tasks[i].state = TASKS_STATE_ENABLED;
        tasks[i].repeats = 0U; // Run forever
        tasks[i].function = prv_can_sender_tasks_run;
        tasks[i].interval = period_ms;
        tasks[i].start = i; // Spread the first executions over consecutive ticks
    }

    if (tasks_api_init(&can_sender_tasks_handler.tasks_handler, tasks, CAN_SENDER_MESSAGE_COUNT, can_sender_tasks_handler.config->get_tick) != TASKS_RC_OK) {
        return CAN_SENDER_TASKS_RC_ERROR;
    }

    return CAN_SENDER_TASKS_RC_OK;
}

enum CanSenderTasksReturnCode can_sender_tasks_api_routine(void) {
    if (tasks_api_routine(&can_sender_tasks_handler.tasks_handler) != TASKS_RC_OK) {
        return CAN_SENDER_TASKS_RC_ERROR;
    }

    return CAN_SENDER_TASKS_RC_OK;
}

enum CanSenderTasksReturnCode can_sender_tasks_api_silence_by_priority(enum CanSenderTasksPriority priority, bool silence) {
    enum CanSenderTasksReturnCode rc = CAN_SENDER_TASKS_RC_OK;

    // Keep going on failure so a single task does not leave the others in the wrong state
    for (uint8_t i = 0U; i < CAN_SENDER_MESSAGE_COUNT; ++i) {
        if (can_sender_tasks[i].priority != priority) {
            continue;
        }

        const enum TasksReturnCode task_rc = silence ? tasks_api_disable_task(&can_sender_tasks_handler.tasks_handler, i)
                                                     : tasks_api_enable_task(&can_sender_tasks_handler.tasks_handler, i);
        if (task_rc != TASKS_RC_OK) {
            rc = CAN_SENDER_TASKS_RC_ERROR;
        }
    }

    return rc;
}

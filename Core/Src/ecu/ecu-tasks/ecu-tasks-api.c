/*!
 * \file ecu-tasks-api.c
 * \date 2026-12-12
 * \authors Thomas Moretti [majorfrost173@gmail.com]
 *
 * \brief Implementation of the ECU tasks module.
 */

#include "ecu-tasks-api.h"
#include "tasks-api.h"
#include "ecu-fsm-api.h"
#include "can-communication-api.h"
#include "shutdown-api.h"
#include "buzzer-api.h"
#include "inverters-api.h"
#include "logger-api.h"

static_assert(ECU_TASKS_COUNT <= TASKS_MAX_COUNT, "The task count exceeds the maximum amount of tasks allowed. Increase TASKS_MAX_COUNT or remove some task.");

/*! \brief Internal state of the ECU tasks module. */
EAGLETRT_STATIC struct EcuTasksHandler ecu_tasks_handler;

/*!
 * \brief Task function that runs the FSM.
 *
 * \param[in] task_id Unused.
 */
EAGLETRT_STATIC void prv_ecu_tasks_fsm_run(uint8_t task_id) {
    EAGLETRT_API_UNUSED(task_id);

    EAGLETRT_API_UNUSED(ecu_fsm_api_run(NULL));
}

/*!
 * \brief Task function that sends the inverters setpoints and logs any error.
 *
 * \details Setpoints are only sent in the listed FSM states. Add any new state that needs the inverters.
 *
 * \param[in] task_id Unused.
 */
EAGLETRT_STATIC void prv_ecu_tasks_inverters_run(uint8_t task_id) {
    EAGLETRT_API_UNUSED(task_id);

    // Very ugly, but I don't care.
    // Run only in certain states.
    switch (ecu_fsm_api_get_state()) {
        case ECU_FSM_STATE_IDLE:
        case ECU_FSM_STATE_MANUAL_WAIT_TS_PRECHARGE:
        case ECU_FSM_STATE_WAIT_DRIVER:
        case ECU_FSM_STATE_MANUAL_WAIT_TS_DISCHARGE:
        case ECU_FSM_STATE_MANUAL_WAIT_INV_ENABLE:
        case ECU_FSM_STATE_DRIVING:
        case ECU_FSM_STATE_MANUAL_WAIT_INV_DISABLE:
            break;
        default:
            return;
    }

    switch (inverters_api_routine()) {
        case INVERTERS_RC_OK:
            break;
        case INVERTERS_RC_TX_ERROR:
            logger_api_log(LOGGER_LEVEL_ERROR, "Inverter TX error");
            break;
        default:
            logger_api_log(LOGGER_LEVEL_ERROR, "Inverter error");
            break;
    }
}

/*!
 * \brief Task function that sends the queued frames of all the networks.
 *
 * \param[in] task_id Unused.
 */
EAGLETRT_STATIC void prv_ecu_tasks_can_tx(uint8_t task_id) {
    EAGLETRT_API_UNUSED(task_id);

    for (uint8_t network = 0U; network < CAN_COMMUNICATION_NETWORK_COUNT; ++network) {
        EAGLETRT_API_UNUSED(can_communication_api_process_tx(network));
    }
}

/*!
 * \brief Task function that processes the received frames of all the networks.
 *
 * \param[in] task_id Unused.
 */
EAGLETRT_STATIC void prv_ecu_tasks_can_rx(uint8_t task_id) {
    EAGLETRT_API_UNUSED(task_id);

    for (uint8_t network = 0U; network < CAN_COMMUNICATION_NETWORK_COUNT; ++network) {
        EAGLETRT_API_UNUSED(can_communication_api_process_rx(network));
    }
}

/*!
 * \brief Task function that runs the shutdown ADC conversion.
 *
 * \param[in] task_id Unused.
 */
EAGLETRT_STATIC void prv_ecu_tasks_adc_run(uint8_t task_id) {
    EAGLETRT_API_UNUSED(task_id);

    EAGLETRT_API_UNUSED(shutdown_api_run_conversion());
}

/*!
 * \brief Task function that polls the buzzers.
 *
 * \param[in] task_id Unused.
 */
EAGLETRT_STATIC void prv_ecu_tasks_buzzer_poll(uint8_t task_id) {
    EAGLETRT_API_UNUSED(task_id);

    EAGLETRT_API_UNUSED(buzzer_api_poll(BUZZER_TYPE_R2D));
    EAGLETRT_API_UNUSED(buzzer_api_poll(BUZZER_TYPE_ASSI));
}

/*!
 * \brief Initialize the settings of a task that runs forever.
 *
 * \details The first execution is delayed by the task identifier, to spread the tasks over consecutive ticks.
 *
 * \param id Identifier of the task in EcuTasksId.
 * \param period Period in milliseconds.
 * \param fn Task function.
 */
#define TASK(id, period, fn)          \
    [(id)] = {                        \
        .task_id = (id),              \
        .state = TASKS_STATE_ENABLED, \
        .repeats = 0U,                \
        .function = (fn),             \
        .interval = (period),         \
        .start = (id),                \
    }

/*! \brief Settings of each ECU task, indexed by EcuTasksId. */
EAGLETRT_STATIC TaskList tasks = {
    TASK(ECU_TASKS_FSM_RUN, ecu_tasks_fsm_period_ms, prv_ecu_tasks_fsm_run),
    TASK(ECU_TASKS_INVERTERS_RUN, ecu_tasks_inverters_period_ms, prv_ecu_tasks_inverters_run),
    TASK(ECU_TASKS_CAN_TX, ecu_tasks_can_tx_period_ms, prv_ecu_tasks_can_tx),
    TASK(ECU_TASKS_CAN_RX, ecu_tasks_can_rx_period_ms, prv_ecu_tasks_can_rx),
    TASK(ECU_TASKS_ADC_RUN, ecu_tasks_adc_period_ms, prv_ecu_tasks_adc_run),
    TASK(ECU_TASKS_BUZZER_POLL, ecu_tasks_buzzer_period_ms, prv_ecu_tasks_buzzer_poll),
};

#undef TASK

enum EcuTasksReturnCode ecu_tasks_api_init(struct EcuTasksConfig *config) {
    if (config == NULL || config->get_tick == NULL) {
        return ECU_TASKS_RC_NULL_POINTER;
    }

    memset(&ecu_tasks_handler, 0U, sizeof(struct EcuTasksHandler));

    ecu_tasks_handler.config = config;

    if (tasks_api_init(&ecu_tasks_handler.tasks_handler,
                       tasks,
                       ECU_TASKS_COUNT,
                       ecu_tasks_handler.config->get_tick) != TASKS_RC_OK) {
        return ECU_TASKS_RC_ERROR;
    }

    return ECU_TASKS_RC_OK;
}

enum EcuTasksReturnCode ecu_tasks_api_routine(void) {
    if (tasks_api_routine(&ecu_tasks_handler.tasks_handler) != TASKS_RC_OK) {
        return ECU_TASKS_RC_ERROR;
    }

    return ECU_TASKS_RC_OK;
}

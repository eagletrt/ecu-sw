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

static_assert(ECU_TASKS_COUNT <= TASKS_MAX_COUNT, "The task count exceeds the maximum amount of tasks allowed. Increase TASKS_MAX_COUNT or remove some task.");

/*! \brief Internal state of the ECU tasks module. */
EAGLETRT_STATIC struct EcuTasksHandler ecu_tasks_handler;

/*!
 * \brief Get the CAN network handled by a CAN task.
 *
 * \param[in] task_id Identifier of the task.
 *
 * \return The network of the task, CAN_COMMUNICATION_NETWORK_COUNT if it is not a CAN task.
 */
EAGLETRT_STATIC enum CanCommunicationNetwork prv_ecu_tasks_can_network(enum EcuTasksId task_id) {
    switch (task_id) {
        case ECU_TASKS_CAN_TX_PRIMARY:
        case ECU_TASKS_CAN_RX_PRIMARY:
            return CAN_COMMUNICATION_NETWORK_PRIMARY;
        case ECU_TASKS_CAN_TX_SECONDARY:
        case ECU_TASKS_CAN_RX_SECONDARY:
            return CAN_COMMUNICATION_NETWORK_SECONDARY;
        case ECU_TASKS_CAN_TX_INVERTERS:
        case ECU_TASKS_CAN_RX_INVERTERS:
            return CAN_COMMUNICATION_NETWORK_INVERTER;
        default:
            return CAN_COMMUNICATION_NETWORK_COUNT;
    }
}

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
 * \brief Task function that sends the queued frames of the task's network.
 *
 * \param[in] task_id Identifier of the task, selects the network.
 */
EAGLETRT_STATIC void prv_ecu_tasks_tx(uint8_t task_id) {
    EAGLETRT_API_UNUSED(can_communication_api_process_tx(prv_ecu_tasks_can_network(task_id)));
}

/*!
 * \brief Task function that processes the received frames of the task's network.
 *
 * \param[in] task_id Identifier of the task, selects the network.
 */
EAGLETRT_STATIC void prv_ecu_tasks_rx(uint8_t task_id) {
    EAGLETRT_API_UNUSED(can_communication_api_process_rx(prv_ecu_tasks_can_network(task_id)));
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

/*! \brief Initialize the settings of a CAN transmission task. */
#define CAN_TX_TASK(id) TASK(id, ecu_tasks_can_tx_period_ms, prv_ecu_tasks_tx)

/*! \brief Initialize the settings of a CAN reception task. */
#define CAN_RX_TASK(id) TASK(id, ecu_tasks_can_rx_period_ms, prv_ecu_tasks_rx)

/*! \brief Settings of each ECU task, indexed by EcuTasksId. */
EAGLETRT_STATIC TaskList tasks = {
    TASK(ECU_TASKS_FSM_RUN, ecu_tasks_fsm_period_ms, prv_ecu_tasks_fsm_run),
    CAN_TX_TASK(ECU_TASKS_CAN_TX_PRIMARY),
    CAN_RX_TASK(ECU_TASKS_CAN_RX_PRIMARY),
    CAN_TX_TASK(ECU_TASKS_CAN_TX_SECONDARY),
    CAN_RX_TASK(ECU_TASKS_CAN_RX_SECONDARY),
    CAN_TX_TASK(ECU_TASKS_CAN_TX_INVERTERS),
    CAN_RX_TASK(ECU_TASKS_CAN_RX_INVERTERS),
    TASK(ECU_TASKS_ADC_RUN, ecu_tasks_adc_period_ms, prv_ecu_tasks_adc_run),
};

#undef TASK
#undef CAN_TX_TASK
#undef CAN_RX_TASK

enum EcuTasksReturnCode ecu_tasks_api_init(struct EcuTasksConfig *config) {
    if (config == NULL || config->get_tick == NULL) {
        return ECU_TASKS_RC_NULL_POINTER;
    }

    memset(&ecu_tasks_handler, 0U, sizeof(struct EcuTasksHandler));

    ecu_tasks_handler.config = config;

    if (tasks_api_init(&ecu_tasks_handler.tasks_handler, tasks, ECU_TASKS_COUNT, ecu_tasks_handler.config->get_tick) != TASKS_RC_OK) {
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

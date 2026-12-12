#include "ecu-tasks-api.h"
#include "tasks-api.h"
#include "ecu-fsm-api.h"
#include "can-communication-api.h"
#include "adc.h" // bad practice :(

static_assert(ECU_TASKS_COUNT <= TASKS_MAX_COUNT, "The task count exceeds the maximum amount of tasks allowed. Increase TASKS_MAX_COUNT or remove some task.");

EAGLETRT_STATIC struct EcuTasksHandler ecu_tasks_handler;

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

EAGLETRT_STATIC void prv_ecu_tasks_fsm_run(uint8_t task_id) {
    EAGLETRT_API_UNUSED(task_id);
    EAGLETRT_API_UNUSED(ecu_fsm_api_run(NULL));
}

EAGLETRT_STATIC void prv_ecu_tasks_tx(uint8_t task_id) {
    EAGLETRT_API_UNUSED(can_communication_api_process_tx(prv_ecu_tasks_can_network(task_id)));
}

EAGLETRT_STATIC void prv_ecu_tasks_rx(uint8_t task_id) {
    EAGLETRT_API_UNUSED(can_communication_api_process_rx(prv_ecu_tasks_can_network(task_id)));
}

EAGLETRT_STATIC void prv_ecu_tasks_adc_run(uint8_t task_id) {
    EAGLETRT_API_UNUSED(task_id);
    // TODO: abstract away from ADC
    EAGLETRT_API_UNUSED(start_adc_conversion());
}

#define TASK(id, period, fn)          \
    [(id)] = {                        \
        .task_id = (id),              \
        .state = TASKS_STATE_ENABLED, \
        .repeats = 0U,                \
        .function = (fn),             \
        .interval = (period),         \
        .start = (id),                \
    }

#define CAN_TX_TASK(id) TASK(id, ecu_tasks_can_tx_period_ms, prv_ecu_tasks_tx)

#define CAN_RX_TASK(id) TASK(id, ecu_tasks_can_rx_period_ms, prv_ecu_tasks_rx)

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

#ifndef ECU_TASKS_H
#define ECU_TASKS_H

#include "tasks.h"

constexpr uint16_t ecu_tasks_fsm_period_ms = 1U;
constexpr uint16_t ecu_tasks_can_tx_period_ms = 1U;
constexpr uint16_t ecu_tasks_can_rx_period_ms = 1U;
constexpr uint16_t ecu_tasks_adc_period_ms = 100U;

typedef uint32_t (*ecu_tasks_get_tick_callback)(void);

enum EcuTasksId : uint8_t {
    ECU_TASKS_FSM_RUN,
    ECU_TASKS_CAN_TX_PRIMARY,
    ECU_TASKS_CAN_RX_PRIMARY,
    ECU_TASKS_CAN_TX_SECONDARY,
    ECU_TASKS_CAN_RX_SECONDARY,
    ECU_TASKS_CAN_TX_INVERTERS,
    ECU_TASKS_CAN_RX_INVERTERS,
    ECU_TASKS_ADC_RUN,
    ECU_TASKS_COUNT,
};

enum EcuTasksReturnCode {
    ECU_TASKS_RC_OK,
    ECU_TASKS_RC_NULL_POINTER,
    ECU_TASKS_RC_ERROR,
};

struct EcuTasksConfig {
    ecu_tasks_get_tick_callback get_tick;
};

struct EcuTasksHandler {
    struct EcuTasksConfig *config;
    struct TasksHandler tasks_handler;
};

#endif // ECU_TASKS_H

/*!
 * \file ecu-tasks.h
 * \date 2026-12-12
 * \authors Thomas Moretti [majorfrost173@gmail.com]
 *
 * \brief Types used by the ECU tasks module.
 */

#ifndef ECU_TASKS_H
#define ECU_TASKS_H

#include "tasks.h"
#include "ephorus.h"

/*! \brief Period of the FSM task in milliseconds. */
constexpr uint16_t ecu_tasks_fsm_period_ms = 1U;
/*! \brief Period of the inverters task in milliseconds. */
constexpr uint16_t ecu_tasks_inverters_period_ms = EPHORUS_TX_PERIOD_MS;
/*! \brief Period of the CAN transmission task in milliseconds. */
constexpr uint16_t ecu_tasks_can_tx_period_ms = 1U;
/*! \brief Period of the CAN reception task in milliseconds. */
constexpr uint16_t ecu_tasks_can_rx_period_ms = 1U;
/*! \brief Period of the ADC conversion task in milliseconds. */
constexpr uint16_t ecu_tasks_adc_period_ms = 100U;
/*! \brief Period of the buzzer polling task in milliseconds. */
constexpr uint16_t ecu_tasks_buzzer_period_ms = 10U;

/*!
 * \brief Callback returning the current tick, expected in milliseconds.
 *
 * \return The current tick.
 */
typedef uint32_t (*ecu_tasks_get_tick_callback)(void);

/*!
 * \brief Identifiers of the periodic ECU tasks.
 */
enum EcuTasksId : uint8_t {
    ECU_TASKS_FSM_RUN,       /*!< Run the FSM */
    ECU_TASKS_INVERTERS_RUN, /*!< Send the inverters setpoints */
    ECU_TASKS_CAN_TX,        /*!< Send the queued frames on all the networks */
    ECU_TASKS_CAN_RX,        /*!< Process the received frames on all the networks */
    ECU_TASKS_ADC_RUN,       /*!< Run the shutdown ADC conversion */
    ECU_TASKS_BUZZER_POLL,   /*!< Poll the buzzers */
    ECU_TASKS_COUNT,         /*!< Number of tasks, not a valid task */
};

/*!
 * \brief Return codes of the ECU tasks functions.
 */
enum EcuTasksReturnCode {
    ECU_TASKS_RC_OK,           /*!< Operation completed successfully */
    ECU_TASKS_RC_NULL_POINTER, /*!< A required pointer is NULL */
    ECU_TASKS_RC_ERROR,        /*!< The underlying tasks module failed */
};

/*!
 * \brief Configuration of the ECU tasks module.
 */
struct EcuTasksConfig {
    ecu_tasks_get_tick_callback get_tick; /*!< Returns the current tick */
};

/*!
 * \brief Internal state of the ECU tasks module.
 */
struct EcuTasksHandler {
    struct EcuTasksConfig *config;     /*!< Configuration, owned by the caller */
    struct TasksHandler tasks_handler; /*!< Scheduler of the ECU tasks */
};

#endif // ECU_TASKS_H

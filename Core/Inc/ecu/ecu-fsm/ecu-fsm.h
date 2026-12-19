/*!
 * \file ecu-fsm.h
 * \date 2026-10-24
 * \authors Thomas Moretti [majorfrost173@gmail.com]
 *
 * \brief The FSM state IDs and other data
 */

#ifndef ECU_FSM_H
#define ECU_FSM_H

#include <stdint.h>

#include "eagletrt-fsm.h"
#include "can-primary.h"

/*!
 * \brief Type definiton for a function that returns the current tick.
 *
 * \return The current tick.
 */
typedef uint32_t (*ecu_fsm_get_tick_callback)(void);

/*!
 * \brief The ID of all the states of the FSM.
 */
enum EcuFsmStateId : uint8_t {
    ECU_FSM_STATE_INIT,                           /*!< Init state */
    ECU_FSM_STATE_FATAL,                          /*!< Fatal state */
    ECU_FSM_STATE_IDLE,                           /*!< Idle state */
    ECU_FSM_STATE_FLASH,                          /*!< Flash state */
    ECU_FSM_STATE_PAUSE,                          /*!< Pause state */
    ECU_FSM_STATE_MANUAL_WAIT_TS_PRECHARGE,       /*!< Manual, wait TS precharge state */
    ECU_FSM_STATE_AS_OFF,                         /*!< AS OFF state */
    ECU_FSM_STATE_WAIT_DRIVER,                    /*!< Wait driver state */
    ECU_FSM_STATE_MANUAL_WAIT_TS_DISCHARGE,       /*!< Manual, wait TS discharge state */
    ECU_FSM_STATE_MANUAL_WAIT_INV_ENABLE,         /*!< Manual, wait inverters enable state */
    ECU_FSM_STATE_DRIVING,                        /*!< Driving state */
    ECU_FSM_STATE_MANUAL_WAIT_INV_DISABLE,        /*!< Manual, wait inverters disable state */
    ECU_FSM_STATE_AS_OFF_WAIT_TS_PRECHARGE,       /*!< AS OFF, wait TS precharge state */
    ECU_FSM_STATE_AS_READY,                       /*!< AS ready state */
    ECU_FSM_STATE_AS_READY_WAIT_INV_ENABLE,       /*!< AS ready, wait inverters enable state */
    ECU_FSM_STATE_AS_EMERGENCY,                   /*!< AS emergency state */
    ECU_FSM_STATE_AS_R2D,                         /*!< AS ready-to-drive state */
    ECU_FSM_STATE_AS_DRIVING,                     /*!< AS driving state */
    ECU_FSM_STATE_AS_FINISHED,                    /*!< AS finished state */
    ECU_FSM_STATE_AS_OFF_WAIT_TS_DISCHARGE,       /*!< AS OFF, wait TS discharge state */
    ECU_FSM_STATE_AS_READY_WAIT_INV_DISABLE,      /*!< AS ready, wait inverters disable state */
    ECU_FSM_STATE_AS_FINISHED_WAIT_INV_DISABLE,   /*!< AS finished, wait inverters disable state */
    ECU_FSM_STATE_AS_FINISHED_WAIT_TS_DISCHARGE,  /*!< AS finished, wait TS discharge state */
    ECU_FSM_STATE_AS_EMERGENCY_WAIT_INV_DISABLE,  /*!< AS emergency, wait inverters disable state */
    ECU_FSM_STATE_AS_EMERGENCY_WAIT_TS_DISCHARGE, /*!< AS emergency, wait TS discharge state */
    ECU_FSM_STATE_COUNT,
};

/*!
 * \brief Return codes for the FSM functions.
 */
enum EcuFsmReturnCode {
    ECU_FSM_RC_OK,    /*!< Operation completed successfully */
    ECU_FSM_RC_ERROR, /*!< An error has occourred */
};

/*!
 * \brief Internal watchdogs of the FSM.
 *        Used to regulate actions that should happen within a certain time from entering a particular state.
 */
enum EcuFsmWatchdogId : uint8_t {
    ECU_FSM_WATCHDOG_WAIT_TS_PRECHARGE, /*!< Wait precharge watchdog */
    ECU_FSM_WATCHDOG_INVERTER_ENABLE,   /*!< Inverter enable watchdog */
    ECU_FSM_WATCHDOG_COUNT,
};

/*!
 * \brief Information about the FSM.
 *
 * \note Derived from the ECU's FSM state.
 */
struct EcuFsmInfo {
    enum CanPrimaryAsStatus as_status;         /*<! The status of the autonomous system */
    enum CanPrimaryKrakenStatus kraken_status; /*!< The status of the car */
};

/*!
 * \brief Handler of the FSM.
 */
struct EcuFsmHandler {
    struct FSMHandler internal_handler;
    struct EcuFsmInfo info;
};

#endif // ECU_FSM_H

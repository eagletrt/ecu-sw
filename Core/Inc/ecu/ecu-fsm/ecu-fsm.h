/*!
 * \file fsm.h
 * \date 2026-10-24
 * \authors Thomas Moretti [majorfrost173@gmail.com]
 *
 * \brief The FSM state IDs and other data
 */

#ifndef FSM_H
#define FSM_H

#include <stdint.h>

#include "eagletrt-fsm.h"
#include "can-primary.h"

/*!
 * \brief The amount of time (in ms) the TS ON button should be held pressed for
 */
constexpr uint32_t tson_required_press_time = 2000;

typedef uint32_t (*ecu_fsm_get_tick_callback)(void);

/*!
 * \brief The ID of all the states of the FSM
 */
enum EcuFsmStateId : uint8_t {
    ECU_FSM_STATE_INIT,
    ECU_FSM_STATE_FATAL,
    ECU_FSM_STATE_IDLE,
    ECU_FSM_STATE_FLASH,
    ECU_FSM_STATE_PAUSE,
    ECU_FSM_STATE_MANUAL_WAIT_TS_PRECHARGE,
    ECU_FSM_STATE_AS_OFF,
    ECU_FSM_STATE_WAIT_DRIVER,
    ECU_FSM_STATE_MANUAL_WAIT_TS_DISCHARGE,
    ECU_FSM_STATE_MANUAL_WAIT_INV_ENABLE,
    ECU_FSM_STATE_DRIVING,
    ECU_FSM_STATE_MANUAL_WAIT_INV_DISABLE,
    ECU_FSM_STATE_AS_OFF_WAIT_TS_PRECHARGE,
    ECU_FSM_STATE_AS_READY,
    ECU_FSM_STATE_AS_READY_WAIT_INV_ENABLE,
    ECU_FSM_STATE_AS_EMERGENCY,
    ECU_FSM_STATE_AS_R2D,
    ECU_FSM_STATE_AS_DRIVING,
    ECU_FSM_STATE_AS_FINISHED,
    ECU_FSM_STATE_AS_OFF_WAIT_TS_DISCHARGE,
    ECU_FSM_STATE_AS_READY_WAIT_INV_DISABLE,
    ECU_FSM_STATE_AS_FINISHED_WAIT_INV_DISABLE,
    ECU_FSM_STATE_AS_FINISHED_WAIT_TS_DISCHARGE,
    ECU_FSM_STATE_AS_EMERGENCY_WAIT_INV_DISABLE,
    ECU_FSM_STATE_AS_EMERGENCY_WAIT_TS_DISCHARGE,
    ECU_FSM_STATE_COUNT,
};

enum EcuFsmReturnCode {
    ECU_FSM_RC_OK,
    ECU_FSM_RC_NULL_POINTER,
    ECU_FSM_RC_ERROR,
};

enum EcuFsmWatchdogId : uint8_t {
    ECU_FSM_WATCHDOG_PRECHARGE_TIMEOUT,
    ECU_FSM_WATCHDOG_INVERTER_ENABLE_TIMEOUT,
    ECU_FSM_WATCHDOG_COUNT,
};

struct EcuFsmConfig {
    ecu_fsm_get_tick_callback get_tick;
};

struct EcuFsmInfo {
    enum CanPrimaryAsStatus as_status;
    enum CanPrimaryKrakenStatus kraken_status;
};

struct EcuFsmHandler {
    struct FSMHandler internal_handler;
    struct EcuFsmInfo info;
    struct EcuFsmConfig config;
};

#endif // FSM_H

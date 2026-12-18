/*!
 * \file ecu-fsm-api.c
 * \date 2026-10-24
 * \authors Thomas Moretti [majorfrost173@gmail.com]
 *
 * \brief The FSM state routines, transition functions, the actual states and the transitions
 */

#include "ecu-fsm-api.h"

#include "buzzer-api.h"
#include "inverters-api.h"
#include "logger-api.h"
#include "pedals-api.h"
#include "post-api.h"
#include "vehicle-api.h"
#include "can-primary.h"
#include "shutdown-api.h"
#include "tsac-api.h"
#include "flashing-api.h"
#include "ecu-watchdogs-api.h"

#include "eagletrt-fsm-api.h"
#include "eagletrt-api.h"

/*!
 * \name FSM handler and state names
 */
/*! @{ */

/*!
 * \brief Static handler of the FSM
 */
EAGLETRT_STATIC struct EcuFsmHandler ecu_fsm_handler;

/*!
 * \brief Designated initializer mapping a state id to its name
 */
#define STATE_NAME(id) \
    [(ECU_FSM_STATE_##id)] = #id

/*!
 * \brief List of names of the various states
 */
EAGLETRT_STATIC const char *prv_ecu_fsm_state_names[ECU_FSM_STATE_COUNT] = {
    STATE_NAME(INIT),
    STATE_NAME(FATAL),
    STATE_NAME(IDLE),
    STATE_NAME(FLASH),
    STATE_NAME(PAUSE),
    STATE_NAME(MANUAL_WAIT_TS_PRECHARGE),
    STATE_NAME(AS_OFF),
    STATE_NAME(WAIT_DRIVER),
    STATE_NAME(MANUAL_WAIT_TS_DISCHARGE),
    STATE_NAME(MANUAL_WAIT_INV_ENABLE),
    STATE_NAME(DRIVING),
    STATE_NAME(MANUAL_WAIT_INV_DISABLE),
    STATE_NAME(AS_OFF_WAIT_TS_PRECHARGE),
    STATE_NAME(AS_READY),
    STATE_NAME(AS_READY_WAIT_INV_ENABLE),
    STATE_NAME(AS_EMERGENCY),
    STATE_NAME(AS_R2D),
    STATE_NAME(AS_DRIVING),
    STATE_NAME(AS_FINISHED),
    STATE_NAME(AS_OFF_WAIT_TS_DISCHARGE),
    STATE_NAME(AS_READY_WAIT_INV_DISABLE),
    STATE_NAME(AS_FINISHED_WAIT_INV_DISABLE),
    STATE_NAME(AS_FINISHED_WAIT_TS_DISCHARGE),
    STATE_NAME(AS_EMERGENCY_WAIT_INV_DISABLE),
    STATE_NAME(AS_EMERGENCY_WAIT_TS_DISCHARGE),
};

#undef STATE_NAME

/*! @} */

/*!
 * \name FSM watchdogs
 */
/*! @{ */

/*!
 * \brief FSM watchdogs, indexed by \ref EcuFsmWatchdogId
 */
EAGLETRT_STATIC struct Watchdog prv_ecu_fsm_watchdogs[ECU_FSM_WATCHDOG_COUNT];

/*!
 * \brief Timeout in ms of each FSM watchdog, indexed by \ref EcuFsmWatchdogId
 */
EAGLETRT_STATIC constexpr uint32_t prv_ecu_fsm_watchdog_timeouts[ECU_FSM_WATCHDOG_COUNT] = {
    [ECU_FSM_WATCHDOG_WAIT_TS_PRECHARGE] = 10000U,
    [ECU_FSM_WATCHDOG_INVERTER_ENABLE] = 2000U,
};

/*!
 * \brief Timeout callback of every FSM watchdog
 *
 * \details Does nothing: the states poll \ref prv_ecu_fsm_is_timed_out,
 *          the watchdog stays timed out until it is reset or restarted
 */
EAGLETRT_STATIC void prv_ecu_fsm_watchdog_on_timeout(void *context) {
    EAGLETRT_API_UNUSED(context);
}

/*!
 * \brief Check if a FSM watchdog has timed out
 *
 * \param[in] watchdog_id The watchdog to check
 *
 * \returns true if the watchdog has timed out, false otherwise
 */
EAGLETRT_STATIC bool prv_ecu_fsm_is_timed_out(enum EcuFsmWatchdogId watchdog_id) {
    return ecu_watchdogs_api_is_timed_out(&prv_ecu_fsm_watchdogs[watchdog_id]);
}

/*!
 * \brief Reset every FSM watchdog, so none of them keeps a slot of the pool
 *
 * \details Called by \ref prv_ecu_fsm_start_watchdog before starting a watchdog
 *
 * \param[in] context Unused
 */
EAGLETRT_STATIC void prv_ecu_fsm_reset_watchdogs(void *context) {
    EAGLETRT_API_UNUSED(context);

    for (uint8_t watchdog_id = 0U; watchdog_id < ECU_FSM_WATCHDOG_COUNT; ++watchdog_id) {
        EAGLETRT_API_UNUSED(ecu_watchdogs_api_reset(&prv_ecu_fsm_watchdogs[watchdog_id]));
    }
}

/*!
 * \brief Reset every FSM watchdog and start the given one from now
 *
 * \param[in] watchdog_id The watchdog to start
 */
EAGLETRT_STATIC void prv_ecu_fsm_start_watchdog(enum EcuFsmWatchdogId watchdog_id) {
    prv_ecu_fsm_reset_watchdogs(NULL);
    EAGLETRT_API_UNUSED(ecu_watchdogs_api_restart(&prv_ecu_fsm_watchdogs[watchdog_id]));
}

/*! @} */

/*!
 * \name Helpers
 */
/*! @{ */

/*!
 * \brief Step the inverters module and log any error it reports
 */
EAGLETRT_STATIC void prv_ecu_fsm_step_inverters(void) {
    switch (inverters_api_step()) {
        case INVERTERS_RC_OK:
            break;
        case INVERTERS_RC_TX_ERROR:
            logger_api_log(LOGGER_LEVEL_ERROR, "FSM: Inverter TX error");
            break;
        default:
            logger_api_log(LOGGER_LEVEL_ERROR, "FSM: Inverter error");
            break;
    }
}

/*!
 * \brief Convert an FSM state to the AS and Kraken statuses sent over CAN
 *
 * \param[in] state The FSM state
 * \param[out] ecu_info The info to update
 */
EAGLETRT_STATIC void prv_fsm_state_to_can_state(enum EcuFsmStateId state, struct EcuFsmInfo *ecu_info) {
    switch (state) {
        case ECU_FSM_STATE_INIT:
            ecu_info->as_status = CAN_PRIMARY_AS_STATUS_AS_OFF;
            ecu_info->kraken_status = CAN_PRIMARY_KRAKEN_STATUS_INIT;
            break;
        case ECU_FSM_STATE_FATAL:
            ecu_info->as_status = CAN_PRIMARY_AS_STATUS_AS_OFF;
            ecu_info->kraken_status = CAN_PRIMARY_KRAKEN_STATUS_FATAL;
            break;
        case ECU_FSM_STATE_IDLE:
            ecu_info->as_status = CAN_PRIMARY_AS_STATUS_AS_OFF;
            ecu_info->kraken_status = CAN_PRIMARY_KRAKEN_STATUS_IDLE;
            break;
        case ECU_FSM_STATE_FLASH:
            ecu_info->as_status = CAN_PRIMARY_AS_STATUS_AS_OFF; // idle as by rules, no flash is mentioned
            ecu_info->kraken_status = CAN_PRIMARY_KRAKEN_STATUS_FLASH;
            break;
        case ECU_FSM_STATE_PAUSE:
            ecu_info->as_status = CAN_PRIMARY_AS_STATUS_AS_OFF; // idle as by rules, no pause is mentioned
            ecu_info->kraken_status = CAN_PRIMARY_KRAKEN_STATUS_PAUSE;
            break;
        case ECU_FSM_STATE_MANUAL_WAIT_TS_PRECHARGE:
            ecu_info->as_status = CAN_PRIMARY_AS_STATUS_AS_OFF;
            ecu_info->kraken_status = CAN_PRIMARY_KRAKEN_STATUS_MANUAL_WAIT_TS_PRECHARGE;
            break;
        case ECU_FSM_STATE_AS_OFF:
            ecu_info->as_status = CAN_PRIMARY_AS_STATUS_AS_OFF;
            ecu_info->kraken_status = CAN_PRIMARY_KRAKEN_STATUS_AS_OFF;
            break;
        case ECU_FSM_STATE_WAIT_DRIVER:
            ecu_info->as_status = CAN_PRIMARY_AS_STATUS_AS_OFF;
            ecu_info->kraken_status = CAN_PRIMARY_KRAKEN_STATUS_WAIT_DRIVER;
            break;
        case ECU_FSM_STATE_MANUAL_WAIT_TS_DISCHARGE:
            ecu_info->as_status = CAN_PRIMARY_AS_STATUS_AS_OFF;
            ecu_info->kraken_status = CAN_PRIMARY_KRAKEN_STATUS_MANUAL_WAIT_TS_DISCHARGE;
            break;
        case ECU_FSM_STATE_MANUAL_WAIT_INV_ENABLE:
            ecu_info->as_status = CAN_PRIMARY_AS_STATUS_AS_OFF;
            ecu_info->kraken_status = CAN_PRIMARY_KRAKEN_STATUS_MANUAL_WAIT_INV_ENABLE;
            break;
        case ECU_FSM_STATE_DRIVING:
            ecu_info->as_status = CAN_PRIMARY_AS_STATUS_AS_OFF;
            ecu_info->kraken_status = CAN_PRIMARY_KRAKEN_STATUS_DRIVING;
            break;
        case ECU_FSM_STATE_MANUAL_WAIT_INV_DISABLE:
            ecu_info->as_status = CAN_PRIMARY_AS_STATUS_AS_OFF;
            ecu_info->kraken_status = CAN_PRIMARY_KRAKEN_STATUS_MANUAL_WAIT_INV_DISABLE;
            break;
        case ECU_FSM_STATE_AS_OFF_WAIT_TS_PRECHARGE:
            ecu_info->as_status = CAN_PRIMARY_AS_STATUS_AS_OFF;
            ecu_info->kraken_status = CAN_PRIMARY_KRAKEN_STATUS_AS_OFF_WAIT_TS_PRECHARGE;
            break;
        case ECU_FSM_STATE_AS_READY:
            ecu_info->as_status = CAN_PRIMARY_AS_STATUS_AS_READY;
            ecu_info->kraken_status = CAN_PRIMARY_KRAKEN_STATUS_AS_READY;
            break;
        case ECU_FSM_STATE_AS_READY_WAIT_INV_ENABLE:
            ecu_info->as_status = CAN_PRIMARY_AS_STATUS_AS_READY;
            ecu_info->kraken_status = CAN_PRIMARY_KRAKEN_STATUS_AS_READY_WAIT_INV_ENABLE;
            break;
        case ECU_FSM_STATE_AS_EMERGENCY:
            ecu_info->as_status = CAN_PRIMARY_AS_STATUS_AS_EMERGENCY;
            ecu_info->kraken_status = CAN_PRIMARY_KRAKEN_STATUS_AS_EMERGENCY;
            break;
        case ECU_FSM_STATE_AS_R2D:
            ecu_info->as_status = CAN_PRIMARY_AS_STATUS_AS_R2D;
            ecu_info->kraken_status = CAN_PRIMARY_KRAKEN_STATUS_AS_R2D;
            break;
        case ECU_FSM_STATE_AS_DRIVING:
            ecu_info->as_status = CAN_PRIMARY_AS_STATUS_AS_DRIVING;
            ecu_info->kraken_status = CAN_PRIMARY_KRAKEN_STATUS_AS_DRIVING;
            break;
        case ECU_FSM_STATE_AS_FINISHED:
            ecu_info->as_status = CAN_PRIMARY_AS_STATUS_AS_FINISHED;
            ecu_info->kraken_status = CAN_PRIMARY_KRAKEN_STATUS_AS_FINISHED;
            break;
        case ECU_FSM_STATE_AS_OFF_WAIT_TS_DISCHARGE:
            ecu_info->as_status = CAN_PRIMARY_AS_STATUS_AS_OFF;
            ecu_info->kraken_status = CAN_PRIMARY_KRAKEN_STATUS_AS_OFF_WAIT_TS_DISCHARGE;
            break;
        case ECU_FSM_STATE_AS_READY_WAIT_INV_DISABLE:
            ecu_info->as_status = CAN_PRIMARY_AS_STATUS_AS_READY;
            ecu_info->kraken_status = CAN_PRIMARY_KRAKEN_STATUS_AS_READY_WAIT_INV_DISABLE;
            break;
        case ECU_FSM_STATE_AS_FINISHED_WAIT_INV_DISABLE:
            ecu_info->as_status = CAN_PRIMARY_AS_STATUS_AS_FINISHED;
            ecu_info->kraken_status = CAN_PRIMARY_KRAKEN_STATUS_AS_FINISHED_WAIT_INV_DISABLE;
            break;
        case ECU_FSM_STATE_AS_FINISHED_WAIT_TS_DISCHARGE:
            ecu_info->as_status = CAN_PRIMARY_AS_STATUS_AS_FINISHED;
            ecu_info->kraken_status = CAN_PRIMARY_KRAKEN_STATUS_AS_FINISHED_WAIT_TS_DISCHARGE;
            break;
        case ECU_FSM_STATE_AS_EMERGENCY_WAIT_INV_DISABLE:
            ecu_info->as_status = CAN_PRIMARY_AS_STATUS_AS_EMERGENCY;
            ecu_info->kraken_status = CAN_PRIMARY_KRAKEN_STATUS_AS_EMERGENCY_WAIT_INV_DISABLE;
            break;
        case ECU_FSM_STATE_AS_EMERGENCY_WAIT_TS_DISCHARGE:
            ecu_info->as_status = CAN_PRIMARY_AS_STATUS_AS_EMERGENCY;
            ecu_info->kraken_status = CAN_PRIMARY_KRAKEN_STATUS_AS_EMERGENCY_WAIT_TS_DISCHARGE;
            break;
        default:
            logger_api_log(LOGGER_LEVEL_ERROR, "FSM: Unknown state %d", state);
            break;
    }
}

/*!
 * \brief Log the new state and update the FSM info when the state changes
 */
EAGLETRT_STATIC void prv_ecu_fsm_log_and_update_info_on_state_change(void) {
    EAGLETRT_STATIC enum EcuFsmStateId last_logged = ECU_FSM_STATE_COUNT; // sentinel: nothing logged yet
    const enum EcuFsmStateId state = ecu_fsm_api_get_state();

    if (state != last_logged) {
        logger_api_log(LOGGER_LEVEL_INFO, "FSM: entered %s state", prv_ecu_fsm_state_names[state]);
        prv_fsm_state_to_can_state(state, &ecu_fsm_handler.info);
        last_logged = state;
    }
}

/*!
 * \brief Request a transition to the given state
 *
 * \param[in] state The state to transition to
 *
 * \retval ECU_FSM_RC_OK on success
 * \retval ECU_FSM_RC_ERROR if the transition is not allowed
 */
EAGLETRT_STATIC enum EcuFsmReturnCode prv_ecu_fsm_transition_to(enum EcuFsmStateId state) {
    if (fsm_api_transition_to(&ecu_fsm_handler.internal_handler, state) != FSM_RC_OK) {
        return ECU_FSM_RC_ERROR;
    }

    // consume the TS ON button request if we change state
    if (state != ecu_fsm_api_get_state()) {
        vehicle_api_ts_on_button_latch();
    }

    return ECU_FSM_RC_OK;
}

/*! @} */

/*!
 * \name Transition functions
 */
/*! @{ */

/*!
 * \brief Start TS precharge transition function
 *
 * \param[in, out] context The context
 */
EAGLETRT_STATIC void prv_ecu_fsm_start_ts_precharge(void *context) {
    EAGLETRT_API_UNUSED(context);

    tsac_api_set_ts_state_to_require(CAN_PRIMARY_BMS_SET_STATUS_ON);

    prv_ecu_fsm_start_watchdog(ECU_FSM_WATCHDOG_WAIT_TS_PRECHARGE);
}

/*!
 * \brief Start TS discharge transition function
 *
 * \param[in, out] context The context
 */
EAGLETRT_STATIC void prv_ecu_fsm_start_ts_discharge(void *context) {
    EAGLETRT_API_UNUSED(context);

    tsac_api_set_ts_state_to_require(CAN_PRIMARY_BMS_SET_STATUS_OFF);
}

/*!
 * \brief Start inverters enable transition function
 *
 * \param[in, out] context The context
 */
EAGLETRT_STATIC void prv_ecu_fsm_start_inverters_enable(void *context) {
    EAGLETRT_API_UNUSED(context);

    inverters_api_arm(EPHORUS_WHEEL_FRONT_LEFT);
    inverters_api_arm(EPHORUS_WHEEL_FRONT_RIGHT);
    inverters_api_arm(EPHORUS_WHEEL_REAR_LEFT);
    inverters_api_arm(EPHORUS_WHEEL_REAR_RIGHT);
    inverters_api_set_torque(EPHORUS_WHEEL_FRONT_LEFT, 0.0F);
    inverters_api_set_torque(EPHORUS_WHEEL_FRONT_RIGHT, 0.0F);
    inverters_api_set_torque(EPHORUS_WHEEL_REAR_LEFT, 0.0F);
    inverters_api_set_torque(EPHORUS_WHEEL_REAR_RIGHT, 0.0F);

    prv_ecu_fsm_start_watchdog(ECU_FSM_WATCHDOG_INVERTER_ENABLE);
}

/*!
 * \brief Start inverters disable transition function
 *
 * \param[in, out] context The context
 */
EAGLETRT_STATIC void prv_ecu_fsm_start_inverters_disable(void *context) {
    EAGLETRT_API_UNUSED(context);

    inverters_api_disarm(EPHORUS_WHEEL_FRONT_LEFT);
    inverters_api_disarm(EPHORUS_WHEEL_FRONT_RIGHT);
    inverters_api_disarm(EPHORUS_WHEEL_REAR_LEFT);
    inverters_api_disarm(EPHORUS_WHEEL_REAR_RIGHT);
}

/*!
 * \brief Latch TS ON button transition function
 *
 * \param[in, out] context The context
 */
EAGLETRT_STATIC void prv_ecu_fsm_latch_ts_on_button(void *context) {
    EAGLETRT_API_UNUSED(context);

    vehicle_api_ts_on_button_latch();
}

/*!
 * \brief Enter flash transition function
 *
 * \param[in, out] context The context
 */
EAGLETRT_STATIC void prv_ecu_fsm_enter_flash(void *context) {
    EAGLETRT_API_UNUSED(context);

    flashing_api_restart_watchdog();
}

/*!
 * \brief Exit flash transition function
 *
 * \param[in, out] context The context
 */
EAGLETRT_STATIC void prv_ecu_fsm_exit_flash(void *context) {
    EAGLETRT_API_UNUSED(context);

    vehicle_api_ts_on_button_latch();

    flashing_api_set_flashing(false);
}

/*! @} */

/*!
 * \name State routines
 */
/*! @{ */

/*!
 * \brief Init state routine
 *
 * \param[in, out] context The context
 */
EAGLETRT_STATIC void prv_ecu_fsm_state_init(void *context) {
    // interpret the memory pointed to by the context as a POST configuration
    struct PostConfig *post_configuration = (struct PostConfig *)context;

    if (post_api_do_init(post_configuration) != POST_RC_OK) {
        // Error during POST initialization
        logger_api_log(LOGGER_LEVEL_ERROR, "FSM: POST failed. Going to FATAL");
        prv_ecu_fsm_transition_to(ECU_FSM_STATE_FATAL);
    } else {
        constexpr uint32_t frequency = 1000;
        constexpr float amplitude = 0.33F;
        constexpr uint32_t duration = 800;
        buzzer_api_set_frequency(BUZZER_TYPE_ASSI, frequency);
        buzzer_api_set_amplitude(BUZZER_TYPE_ASSI, amplitude);
        buzzer_api_set_duration(BUZZER_TYPE_ASSI, duration);
        buzzer_api_play_sync(BUZZER_TYPE_ASSI);
    }
}

/*!
 * \brief Fatal state routine
 *
 * \param[in, out] context The context
 */
EAGLETRT_STATIC void prv_ecu_fsm_state_fatal(void *context) {
    EAGLETRT_API_UNUSED(context);

    // prevent the tractive system from being enabled in case of a fatal error
    shutdown_api_control_relay(SHUTDOWN_RELAY_STATE_OPEN);
}

/*!
 * \brief Idle state routine
 *
 * \param[in, out] context The context
 */
EAGLETRT_STATIC void prv_ecu_fsm_state_idle(void *context) {
    EAGLETRT_API_UNUSED(context);

    constexpr uint32_t ready_buzzer_duration = 1000;

    if (flashing_api_is_flashing()) {
        prv_ecu_fsm_transition_to(ECU_FSM_STATE_FLASH);
        return;
    }

    prv_ecu_fsm_step_inverters();

    // this logic does:
    // 1. If the TS ON button has been pressed for more than 2 seconds:
    //    - If the TSAC status times out, log an error, open the shutdown relay and latch the button, staying in IDLE.
    //    - If the voltage is lower than 60V, transition to the PRECHARGE state.
    //    - Otherwise, log an error and transition to the FATAL state.
    if (vehicle_api_ts_on_button_get_status() == VEHICLE_TS_ON_BUTTON_STATUS_TRIGGERED) {
        if (tsac_api_is_tsac_status_timeout()) {
            logger_api_log(LOGGER_LEVEL_ERROR, "FSM: Aborting Precharge. TSAC status timeout!");
            shutdown_api_control_relay(SHUTDOWN_RELAY_STATE_OPEN);
            // latch button because it isn't done automatically
            vehicle_api_ts_on_button_latch();
        } else if (!tsac_api_get_voltage_higher_than_60v()) {
            logger_api_log(LOGGER_LEVEL_INFO, "FSM: TS ON requested. Moving to PRECHARGE.");
            shutdown_api_control_relay(SHUTDOWN_RELAY_STATE_CLOSED);
            buzzer_api_set_duration(BUZZER_TYPE_ASSI, ready_buzzer_duration);
            buzzer_api_request(BUZZER_TYPE_ASSI);
            prv_ecu_fsm_transition_to(ECU_FSM_STATE_MANUAL_WAIT_TS_PRECHARGE);
        } else {
            logger_api_log(LOGGER_LEVEL_ERROR, "FSM: Aborting Precharge. DC Link already >60V!");
            prv_ecu_fsm_transition_to(ECU_FSM_STATE_FATAL);
        }
    }

    tsac_api_periodically_require_tsac_status();
}

/*!
 * \brief Flash state routine
 *
 * \param[in, out] context The context
 */
EAGLETRT_STATIC void prv_ecu_fsm_state_flash(void *context) {
    EAGLETRT_API_UNUSED(context);

    if (flashing_api_is_timed_out()) {
        prv_ecu_fsm_transition_to(ECU_FSM_STATE_IDLE);
    }
}

/*!
 * \brief Pause state routine
 *
 * \param[in, out] context The context
 */
EAGLETRT_STATIC void prv_ecu_fsm_state_pause(void *context) {
    EAGLETRT_API_UNUSED(context);
}

/*!
 * \brief Manual wait TS precharge state routine
 *
 * \param[in, out] context The context
 */
EAGLETRT_STATIC void prv_ecu_fsm_state_manual_wait_ts_precharge(void *context) {
    EAGLETRT_API_UNUSED(context);

    EAGLETRT_STATIC bool precharge_started = false;

    prv_ecu_fsm_step_inverters();

    enum CanPrimaryTsacMainboardStatus tsac_status = tsac_api_get_tsac_status();

    // Logic is:
    // 1. If the TSAC status times out, log an error and transition to the TS DISCHARGE state.
    // 2. If the shutdown is open, log an error and transition to the TS DISCHARGE state.
    // 3. If the TSAC status is TSON and the voltage is higher than 60V, log an info message and transition to the WAIT DRIVER state.
    // 4. If the TSAC status is FATAL, log an error and transition to the TS DISCHARGE state.
    // 5. If the precharge has not completed within the timeout, log an error and transition to the TS DISCHARGE state.
    // 6. If the TSAC status is AIRN_CHECK, PRECHARGE_CHECK, or AIRP_CHECK, and precharge has not started yet, log an info message and set precharge_started to true.
    // 7. If precharge has started and the TSAC status is IDLE or INIT, log an error and transition to the TS DISCHARGE state.
    if (tsac_api_is_tsac_status_timeout()) {
        logger_api_log(LOGGER_LEVEL_ERROR, "FSM: Precharge failed. TSAC status timeout!");
        shutdown_api_control_relay(SHUTDOWN_RELAY_STATE_OPEN);
        prv_ecu_fsm_transition_to(ECU_FSM_STATE_MANUAL_WAIT_TS_DISCHARGE);
    } else if (shutdown_api_get_state(SHUTDOWN_NAME_AFTER_ECU) != SHUTDOWN_STATE_CLOSED) {
        logger_api_log(LOGGER_LEVEL_ERROR, "FSM: Aborting Precharge. Shutdown is open!");
        prv_ecu_fsm_transition_to(ECU_FSM_STATE_MANUAL_WAIT_TS_DISCHARGE);
    } else if (tsac_api_get_tsac_status() == CAN_PRIMARY_TSAC_MAINBOARD_STATUS_TS_ON && tsac_api_get_voltage_higher_than_60v()) {
        logger_api_log(LOGGER_LEVEL_INFO, "FSM: Precharge completed. Moving to WAIT_DRIVER.");
        prv_ecu_fsm_transition_to(ECU_FSM_STATE_WAIT_DRIVER);
    } else if (tsac_api_get_tsac_status() == CAN_PRIMARY_TSAC_MAINBOARD_STATUS_FATAL) {
        logger_api_log(LOGGER_LEVEL_ERROR, "FSM: Precharge failed. TSAC reported error!");
        prv_ecu_fsm_transition_to(ECU_FSM_STATE_MANUAL_WAIT_TS_DISCHARGE);
    } else if (prv_ecu_fsm_is_timed_out(ECU_FSM_WATCHDOG_WAIT_TS_PRECHARGE)) {
        // The precharge did not happen within the timeout: give up and unwind.
        logger_api_log(LOGGER_LEVEL_ERROR, "FSM: Precharge outside timeout.");
        prv_ecu_fsm_transition_to(ECU_FSM_STATE_MANUAL_WAIT_TS_DISCHARGE);
    } else if (tsac_status == CAN_PRIMARY_TSAC_MAINBOARD_STATUS_AIRN_CHECK ||
               tsac_status == CAN_PRIMARY_TSAC_MAINBOARD_STATUS_PRECHARGE_CHECK ||
               tsac_status == CAN_PRIMARY_TSAC_MAINBOARD_STATUS_AIRP_CHECK) {
        if (!precharge_started) {
            logger_api_log(LOGGER_LEVEL_INFO, "FSM: TSAC precharge started.");
            precharge_started = true;
        }
    } else if (precharge_started &&
               (tsac_status == CAN_PRIMARY_TSAC_MAINBOARD_STATUS_IDLE ||
                tsac_status == CAN_PRIMARY_TSAC_MAINBOARD_STATUS_INIT)) {
        logger_api_log(LOGGER_LEVEL_ERROR, "FSM: Precharge stopped by TSAC. Aborting.");
        prv_ecu_fsm_transition_to(ECU_FSM_STATE_MANUAL_WAIT_TS_DISCHARGE);
    }

    if (ecu_fsm_handler.internal_handler.requested_state != ECU_FSM_STATE_MANUAL_WAIT_TS_PRECHARGE) {
        buzzer_api_reset(BUZZER_TYPE_R2D);
        precharge_started = false;
    }

    tsac_api_periodically_require_tsac_status();
}

/*!
 * \brief AS off state routine
 *
 * \param[in, out] context The context
 */
EAGLETRT_STATIC void prv_ecu_fsm_state_as_off(void *context) {
    EAGLETRT_API_UNUSED(context);
}

/*!
 * \brief Wait driver state routine
 *
 * \param[in, out] context The context
 */
EAGLETRT_STATIC void prv_ecu_fsm_state_wait_driver(void *context) {
    EAGLETRT_API_UNUSED(context);

    prv_ecu_fsm_step_inverters();

    // This logic does:
    // 1. If the TSAC status times out, log an error and transition to the TS DISCHARGE state.
    // 2. If the TSAC status is not TSON, log an error and transition to the TS DISCHARGE state.
    // 3. If the TS ON button is pressed without the brake pedal being pressed, transition to the TS DISCHARGE state.
    // 4. If the TS ON button has been pressed for more than 2 seconds and the brake pedal is pressed, transition to the INV ENABLE state.
    if (tsac_api_is_tsac_status_timeout()) {
        logger_api_log(LOGGER_LEVEL_ERROR, "FSM: TSAC status timeout!");
        shutdown_api_control_relay(SHUTDOWN_RELAY_STATE_OPEN);
        prv_ecu_fsm_transition_to(ECU_FSM_STATE_MANUAL_WAIT_TS_DISCHARGE);
    } else if (tsac_api_get_tsac_status() != CAN_PRIMARY_TSAC_MAINBOARD_STATUS_TS_ON) {
        logger_api_log(LOGGER_LEVEL_ERROR, "FSM: TSAC not in TSON!");
        prv_ecu_fsm_transition_to(ECU_FSM_STATE_MANUAL_WAIT_TS_DISCHARGE);
    } else if (vehicle_api_ts_on_button_get_status() == VEHICLE_TS_ON_BUTTON_STATUS_PRESSED && !pedals_api_is_brake_pressed()) {
        logger_api_log(LOGGER_LEVEL_INFO, "FSM: TS ON pressed without pedal. Moving to TS DISCHARGE.");
        prv_ecu_fsm_transition_to(ECU_FSM_STATE_MANUAL_WAIT_TS_DISCHARGE);
    } else if (vehicle_api_ts_on_button_get_status() == VEHICLE_TS_ON_BUTTON_STATUS_TRIGGERED && pedals_api_is_brake_pressed()) {
        logger_api_log(LOGGER_LEVEL_INFO, "FSM: TS ON and pedal pressed. Moving to INV ENABLE.");
        prv_ecu_fsm_transition_to(ECU_FSM_STATE_MANUAL_WAIT_INV_ENABLE);
    }

    /*
    if (ecu_fsm_handler.internal_handler.requested_state != ECU_FSM_STATE_WAIT_DRIVER) {
        tson_first_press_tick = 0;
        state_entered = false;
        ignore_button_until_release = false;
    }
    */

    tsac_api_periodically_require_tsac_status();
}

/*!
 * \brief Manual wait TS discharge state routine
 *
 * \param[in, out] context The context
 */
EAGLETRT_STATIC void prv_ecu_fsm_state_manual_wait_ts_discharge(void *context) {
    EAGLETRT_API_UNUSED(context);

    prv_ecu_fsm_step_inverters();

    // The logic here is:
    // 1. If the TSAC voltage is lower than 60 V and the status isn't timed out, log a success and transition to the IDLE state.
    // 2. If the TSAC status times out, log an error, open the shutdown relay and transition to the IDLE state.
    if (!tsac_api_get_voltage_higher_than_60v() && !tsac_api_is_tsac_status_timeout()) {
        logger_api_log(LOGGER_LEVEL_INFO, "FSM: TS DISCHARGE completed. Moving to IDLE.");
        prv_ecu_fsm_transition_to(ECU_FSM_STATE_IDLE);
    } else if (tsac_api_is_tsac_status_timeout()) {
        logger_api_log(LOGGER_LEVEL_ERROR, "FSM: TS DISCHARGE failed. TSAC status timeout!");
        shutdown_api_control_relay(SHUTDOWN_RELAY_STATE_OPEN);
        prv_ecu_fsm_transition_to(ECU_FSM_STATE_IDLE);
    }

    tsac_api_periodically_require_tsac_status();
}

/*!
 * \brief Manual wait inverters enable state routine
 *
 * \param[in, out] context The context
 */
EAGLETRT_STATIC void prv_ecu_fsm_state_manual_wait_inv_enable(void *context) {
    EAGLETRT_API_UNUSED(context);

    // Keep commanding all four inverters toward their armed/drive state while we wait.
    inverters_api_arm(EPHORUS_WHEEL_FRONT_LEFT);
    inverters_api_arm(EPHORUS_WHEEL_FRONT_RIGHT);
    inverters_api_arm(EPHORUS_WHEEL_REAR_LEFT);
    inverters_api_arm(EPHORUS_WHEEL_REAR_RIGHT);

    prv_ecu_fsm_step_inverters();

    // Decision order (first match wins):
    //   1. If the TSAC status times out, abort and disarm.
    //   2. The tractive system must stay in TS_ON with a live TSAC link; otherwise
    //      abort the enable and disarm.
    //   3. If the inverter link has timed out, abort and disarm.
    //   4. Once every inverter reports "drive", play the R2D tone once and hand over
    //      to DRIVING when the tone (serviced by the main-loop buzzer poll) finishes.
    //   5. If the tone had already started (we were in drive) but the inverters fell
    //      back out of drive, abort and disarm.
    //   6. If the inverters simply never reach drive within the timeout, abort and
    //      disarm so we fall back toward idle rather than waiting forever.
    if (tsac_api_is_tsac_status_timeout()) {
        logger_api_log(LOGGER_LEVEL_ERROR, "FSM: TSAC status timeout!");
        shutdown_api_control_relay(SHUTDOWN_RELAY_STATE_OPEN);
        prv_ecu_fsm_transition_to(ECU_FSM_STATE_MANUAL_WAIT_INV_DISABLE);
    } else if (tsac_api_get_tsac_status() != CAN_PRIMARY_TSAC_MAINBOARD_STATUS_TS_ON) {
        logger_api_log(LOGGER_LEVEL_ERROR, "FSM: TSAC not in TSON!");
        prv_ecu_fsm_transition_to(ECU_FSM_STATE_MANUAL_WAIT_INV_DISABLE);
    } else if (inverters_api_is_timeout()) {
        logger_api_log(LOGGER_LEVEL_ERROR, "FSM: Inverter comms timeout!");
        prv_ecu_fsm_transition_to(ECU_FSM_STATE_MANUAL_WAIT_INV_DISABLE);
    } else if (inverters_api_is_all_in_drive()) {
        // Request the R2D tone the first time we see full drive, then wait for the
        // buzzer poll to report DONE.
        enum BuzzerPlayState r2d_state = buzzer_api_get_play_state(BUZZER_TYPE_R2D);
        switch (r2d_state) {
            case BUZZER_PLAY_STATE_IDLE: {
                buzzer_api_set_duration(BUZZER_TYPE_R2D, BUZZER_RD2_SOUND_DURATION_MS);
                buzzer_api_request(BUZZER_TYPE_R2D);
                break;
            }
            case BUZZER_PLAY_STATE_DONE: {
                logger_api_log(LOGGER_LEVEL_INFO, "FSM: INV ENABLE completed. Moving to DRIVING.");
                prv_ecu_fsm_transition_to(ECU_FSM_STATE_DRIVING);
                break;
            }
            default: {
                // The R2D tone is still playing, so stay in this state until it finishes.
                break;
            }
        }
    } else if (buzzer_api_get_play_state(BUZZER_TYPE_R2D) != BUZZER_PLAY_STATE_IDLE) {
        // The R2D tone had already started (we had reached drive) but the inverters
        // left drive before it finished: abort the enable.
        logger_api_log(LOGGER_LEVEL_ERROR, "FSM: Inverters left drive during enable!");
        prv_ecu_fsm_transition_to(ECU_FSM_STATE_MANUAL_WAIT_INV_DISABLE);
    } else if (prv_ecu_fsm_is_timed_out(ECU_FSM_WATCHDOG_INVERTER_ENABLE)) {
        // The inverters never reached drive within the timeout: give up and unwind.
        logger_api_log(LOGGER_LEVEL_ERROR, "FSM: Inverter enable timeout. Aborting.");
        prv_ecu_fsm_transition_to(ECU_FSM_STATE_MANUAL_WAIT_INV_DISABLE);
    }

    // On any transition out, silence the R2D tone.
    if (ecu_fsm_handler.internal_handler.requested_state != ECU_FSM_STATE_MANUAL_WAIT_INV_ENABLE) {
        buzzer_api_reset(BUZZER_TYPE_R2D);
    }

    tsac_api_periodically_require_tsac_status();
}

/*!
 * \brief Driving state routine
 *
 * \param[in, out] context The context
 */
EAGLETRT_STATIC void prv_ecu_fsm_state_driving(void *context) {
    EAGLETRT_API_UNUSED(context);

    prv_ecu_fsm_step_inverters();

    // Logic is:
    // 1. If the TS ON button is pressed, abort and disarm.
    // 2. If the inverter link has timed out, abort and disarm, and open the shutdown relay to discharge the TS.
    // 3. If any inverter is not in drive, abort and disarm, and open the shutdown relay to discharge the TS.
    // 4. If the TSAC status times out, abort and disarm, and open the shutdown relay to discharge the TS.
    // 5. If the TSAC status is not in TSON, abort and disarm.
    // 6. If the pedals timeout, abort and disarm, and open the shutdown relay to discharge the TS.
    // 7. If the shutdown after the ECU is open, abort and disarm.
    // 8. Otherwise, read the requested torque from the pedals and command it to all four inverters.
    if (vehicle_api_ts_on_button_get_status() == VEHICLE_TS_ON_BUTTON_STATUS_PRESSED) {
        prv_ecu_fsm_transition_to(ECU_FSM_STATE_MANUAL_WAIT_INV_DISABLE);
    } else if (inverters_api_is_timeout()) {
        logger_api_log(LOGGER_LEVEL_ERROR, "FSM: Inverter comms timeout!");
        shutdown_api_control_relay(SHUTDOWN_RELAY_STATE_OPEN);
        prv_ecu_fsm_transition_to(ECU_FSM_STATE_MANUAL_WAIT_INV_DISABLE);
    } else if (!inverters_api_is_all_in_drive()) {
        logger_api_log(LOGGER_LEVEL_ERROR, "FSM: Not all inverters in drive!");
        shutdown_api_control_relay(SHUTDOWN_RELAY_STATE_OPEN);
        prv_ecu_fsm_transition_to(ECU_FSM_STATE_MANUAL_WAIT_INV_DISABLE);
    } else if (tsac_api_is_tsac_status_timeout()) {
        logger_api_log(LOGGER_LEVEL_ERROR, "FSM: TSAC status timeout!");
        shutdown_api_control_relay(SHUTDOWN_RELAY_STATE_OPEN);
        prv_ecu_fsm_transition_to(ECU_FSM_STATE_MANUAL_WAIT_INV_DISABLE);
    } else if (tsac_api_get_tsac_status() != CAN_PRIMARY_TSAC_MAINBOARD_STATUS_TS_ON) {
        logger_api_log(LOGGER_LEVEL_ERROR, "FSM: TSAC not in TSON!");
        prv_ecu_fsm_transition_to(ECU_FSM_STATE_MANUAL_WAIT_INV_DISABLE);
    } else if (pedals_api_is_timeout()) {
        logger_api_log(LOGGER_LEVEL_ERROR, "FSM: Pedal timeout!");
        shutdown_api_control_relay(SHUTDOWN_RELAY_STATE_OPEN);
        prv_ecu_fsm_transition_to(ECU_FSM_STATE_MANUAL_WAIT_INV_DISABLE);
    } else if (shutdown_api_get_state(SHUTDOWN_NAME_AFTER_ECU) != SHUTDOWN_STATE_CLOSED) {
        logger_api_log(LOGGER_LEVEL_ERROR, "FSM: Shutdown is open!");
        prv_ecu_fsm_transition_to(ECU_FSM_STATE_MANUAL_WAIT_INV_DISABLE);
    } else {
        float requested_torque = pedals_api_get_requested_throttle_torque();
        inverters_api_set_torque(EPHORUS_WHEEL_REAR_LEFT, requested_torque);
        inverters_api_set_torque(EPHORUS_WHEEL_REAR_RIGHT, requested_torque);
        inverters_api_set_torque(EPHORUS_WHEEL_FRONT_LEFT, requested_torque);
        inverters_api_set_torque(EPHORUS_WHEEL_FRONT_RIGHT, requested_torque);
    }

    tsac_api_periodically_require_tsac_status();
}

/*!
 * \brief Manual wait inverters disable state routine
 *
 * \param[in, out] context The context
 */
EAGLETRT_STATIC void prv_ecu_fsm_state_manual_wait_inv_disable(void *context) {
    EAGLETRT_API_UNUSED(context);

    prv_ecu_fsm_step_inverters();

    // The logic here is:
    // 1. If any inverter is not in drive, log a success and move to the TS DISCHARGE state.
    // 2. If the inverter link has timed out, log an error, open the shutdown relay and transition to the TS DISCHARGE state.
    // 3. Otherwise, command all four inverters to disarm.
    if (!inverters_api_is_all_in_drive()) {
        logger_api_log(LOGGER_LEVEL_INFO, "FSM: INV DISABLE completed. Moving to TS DISCHARGE.");
        prv_ecu_fsm_transition_to(ECU_FSM_STATE_MANUAL_WAIT_TS_DISCHARGE);
    } else if (inverters_api_is_timeout()) {
        logger_api_log(LOGGER_LEVEL_ERROR, "FSM: Inverter comms timeout!");
        shutdown_api_control_relay(SHUTDOWN_RELAY_STATE_OPEN);
        prv_ecu_fsm_transition_to(ECU_FSM_STATE_MANUAL_WAIT_TS_DISCHARGE);
    } else {
        inverters_api_disarm(EPHORUS_WHEEL_FRONT_LEFT);
        inverters_api_disarm(EPHORUS_WHEEL_FRONT_RIGHT);
        inverters_api_disarm(EPHORUS_WHEEL_REAR_LEFT);
        inverters_api_disarm(EPHORUS_WHEEL_REAR_RIGHT);
    }

    tsac_api_periodically_require_tsac_status();
}

/*!
 * \brief AS off wait TS precharge state routine
 *
 * \param[in, out] context The context
 */
EAGLETRT_STATIC void prv_ecu_fsm_state_as_off_wait_ts_precharge(void *context) {
    EAGLETRT_API_UNUSED(context);
}

/*!
 * \brief AS ready state routine
 *
 * \param[in, out] context The context
 */
EAGLETRT_STATIC void prv_ecu_fsm_state_as_ready(void *context) {
    EAGLETRT_API_UNUSED(context);
}

/*!
 * \brief AS ready wait inverters enable state routine
 *
 * \param[in, out] context The context
 */
EAGLETRT_STATIC void prv_ecu_fsm_state_as_ready_wait_inv_enable(void *context) {
    EAGLETRT_API_UNUSED(context);
}

/*!
 * \brief AS emergency state routine
 *
 * \param[in, out] context The context
 */
EAGLETRT_STATIC void prv_ecu_fsm_state_as_emergency(void *context) {
    EAGLETRT_API_UNUSED(context);
}

/*!
 * \brief AS R2D state routine
 *
 * \param[in, out] context The context
 */
EAGLETRT_STATIC void prv_ecu_fsm_state_as_r2d(void *context) {
    EAGLETRT_API_UNUSED(context);
}

/*!
 * \brief AS driving state routine
 *
 * \param[in, out] context The context
 */
EAGLETRT_STATIC void prv_ecu_fsm_state_as_driving(void *context) {
    EAGLETRT_API_UNUSED(context);
}

/*!
 * \brief AS finished state routine
 *
 * \param[in, out] context The context
 */
EAGLETRT_STATIC void prv_ecu_fsm_state_as_finished(void *context) {
    EAGLETRT_API_UNUSED(context);
}

/*!
 * \brief AS off wait TS discharge state routine
 *
 * \param[in, out] context The context
 */
EAGLETRT_STATIC void prv_ecu_fsm_state_as_off_wait_ts_discharge(void *context) {
    EAGLETRT_API_UNUSED(context);
}

/*!
 * \brief AS ready wait inverters disable state routine
 *
 * \param[in, out] context The context
 */
EAGLETRT_STATIC void prv_ecu_fsm_state_as_ready_wait_inv_disable(void *context) {
    EAGLETRT_API_UNUSED(context);
}

/*!
 * \brief AS finished wait inverters disable state routine
 *
 * \param[in, out] context The context
 */
EAGLETRT_STATIC void prv_ecu_fsm_state_as_finished_wait_inv_disable(void *context) {
    EAGLETRT_API_UNUSED(context);
}

/*!
 * \brief AS finished wait TS discharge state routine
 *
 * \param[in, out] context The context
 */
EAGLETRT_STATIC void prv_ecu_fsm_state_as_finished_wait_ts_discharge(void *context) {
    EAGLETRT_API_UNUSED(context);
}

/*!
 * \brief AS emergency wait inverters disable state routine
 *
 * \param[in, out] context The context
 */
EAGLETRT_STATIC void prv_ecu_fsm_state_as_emergency_wait_inv_disable(void *context) {
    EAGLETRT_API_UNUSED(context);
}

/*!
 * \brief AS emergency wait TS discharge state routine
 *
 * \param[in, out] context The context
 */
EAGLETRT_STATIC void prv_ecu_fsm_state_as_emergency_wait_ts_discharge(void *context) {
    EAGLETRT_API_UNUSED(context);
}

/*! @} */

/*!
 * \name Transition tables
 */
/*! @{ */

/*!
 * \brief List of the possible transitions from init
 */
EAGLETRT_STATIC const struct Transition init_transitions[] = {
    { .to = ECU_FSM_STATE_IDLE, .function = prv_ecu_fsm_latch_ts_on_button },
    { .to = ECU_FSM_STATE_FATAL, .function = NULL },
};

/*!
 * \brief List of the possible transitions from fatal
 */
EAGLETRT_STATIC const struct Transition fatal_transitions[] = {
    { .to = ECU_FSM_STATE_FATAL, .function = NULL },
};

/*!
 * \brief List of the possible transitions from idle
 */
EAGLETRT_STATIC const struct Transition idle_transitions[] = {
    { .to = ECU_FSM_STATE_FATAL, .function = NULL },
    { .to = ECU_FSM_STATE_IDLE, .function = NULL },
    { .to = ECU_FSM_STATE_FLASH, .function = prv_ecu_fsm_enter_flash },
    { .to = ECU_FSM_STATE_PAUSE, .function = NULL },
    { .to = ECU_FSM_STATE_MANUAL_WAIT_TS_PRECHARGE, .function = prv_ecu_fsm_start_ts_precharge },
    { .to = ECU_FSM_STATE_AS_OFF, .function = NULL },
};

/*!
 * \brief List of the possible transitions from flash
 */
EAGLETRT_STATIC const struct Transition flash_transitions[] = {
    { .to = ECU_FSM_STATE_IDLE, .function = prv_ecu_fsm_exit_flash },
    { .to = ECU_FSM_STATE_FLASH, .function = NULL },
};

/*!
 * \brief List of the possible transitions from pause
 */
EAGLETRT_STATIC const struct Transition pause_transitions[] = {
    { .to = ECU_FSM_STATE_IDLE, .function = prv_ecu_fsm_latch_ts_on_button },
    { .to = ECU_FSM_STATE_PAUSE, .function = NULL },
};

/*!
 * \brief List of the possible transitions from manual wait TS precharge
 */
EAGLETRT_STATIC const struct Transition manual_wait_ts_precharge_transitions[] = {
    { .to = ECU_FSM_STATE_MANUAL_WAIT_TS_PRECHARGE, .function = NULL },
    { .to = ECU_FSM_STATE_WAIT_DRIVER, .function = NULL },
    { .to = ECU_FSM_STATE_MANUAL_WAIT_TS_DISCHARGE, .function = prv_ecu_fsm_start_ts_discharge },
};

/*!
 * \brief List of the possible transitions from AS off
 */
EAGLETRT_STATIC const struct Transition as_off_transitions[] = {
    { .to = ECU_FSM_STATE_IDLE, .function = NULL },
    { .to = ECU_FSM_STATE_FATAL, .function = NULL },
    { .to = ECU_FSM_STATE_AS_OFF, .function = NULL },
    { .to = ECU_FSM_STATE_AS_OFF_WAIT_TS_PRECHARGE, .function = prv_ecu_fsm_start_ts_precharge },
};

/*!
 * \brief List of the possible transitions from wait driver
 */
EAGLETRT_STATIC const struct Transition wait_driver_transitions[] = {
    { .to = ECU_FSM_STATE_WAIT_DRIVER, .function = NULL },
    { .to = ECU_FSM_STATE_MANUAL_WAIT_TS_DISCHARGE, .function = prv_ecu_fsm_start_ts_discharge },
    { .to = ECU_FSM_STATE_MANUAL_WAIT_INV_ENABLE, .function = prv_ecu_fsm_start_inverters_enable },
};

/*!
 * \brief List of the possible transitions from manual wait TS discharge
 */
EAGLETRT_STATIC const struct Transition manual_wait_ts_discharge_transitions[] = {
    { .to = ECU_FSM_STATE_IDLE, .function = NULL },
    { .to = ECU_FSM_STATE_MANUAL_WAIT_TS_DISCHARGE, .function = NULL },
};

/*!
 * \brief List of the possible transitions from manual wait inverters enable
 */
EAGLETRT_STATIC const struct Transition manual_wait_inv_enable_transitions[] = {
    { .to = ECU_FSM_STATE_MANUAL_WAIT_INV_ENABLE, .function = NULL },
    { .to = ECU_FSM_STATE_DRIVING, .function = NULL },
    { .to = ECU_FSM_STATE_MANUAL_WAIT_INV_DISABLE, .function = prv_ecu_fsm_start_inverters_disable },
};

/*!
 * \brief List of the possible transitions from driving
 */
EAGLETRT_STATIC const struct Transition driving_transitions[] = {
    { .to = ECU_FSM_STATE_DRIVING, .function = NULL },
    { .to = ECU_FSM_STATE_MANUAL_WAIT_INV_DISABLE, .function = prv_ecu_fsm_start_inverters_disable },
};

/*!
 * \brief List of the possible transitions from manual wait inverters disable
 */
EAGLETRT_STATIC const struct Transition manual_wait_inv_disable_transitions[] = {
    { .to = ECU_FSM_STATE_MANUAL_WAIT_TS_DISCHARGE, .function = prv_ecu_fsm_start_ts_discharge },
    { .to = ECU_FSM_STATE_MANUAL_WAIT_INV_DISABLE, .function = NULL },
};

/*!
 * \brief List of the possible transitions from AS off wait TS precharge
 */
EAGLETRT_STATIC const struct Transition as_off_wait_ts_precharge_transitions[] = {
    { .to = ECU_FSM_STATE_AS_OFF_WAIT_TS_PRECHARGE, .function = NULL },
    { .to = ECU_FSM_STATE_AS_READY, .function = NULL },
    { .to = ECU_FSM_STATE_AS_OFF_WAIT_TS_DISCHARGE, .function = prv_ecu_fsm_start_ts_discharge },
};

/*!
 * \brief List of the possible transitions from AS ready
 */
EAGLETRT_STATIC const struct Transition as_ready_transitions[] = {
    { .to = ECU_FSM_STATE_AS_READY, .function = NULL },
    { .to = ECU_FSM_STATE_AS_READY_WAIT_INV_ENABLE, .function = prv_ecu_fsm_start_inverters_enable },
    { .to = ECU_FSM_STATE_AS_EMERGENCY, .function = NULL },
};

/*!
 * \brief List of the possible transitions from AS ready wait inverters enable
 */
EAGLETRT_STATIC const struct Transition as_ready_wait_inv_enable_transitions[] = {
    { .to = ECU_FSM_STATE_AS_READY_WAIT_INV_ENABLE, .function = NULL },
    { .to = ECU_FSM_STATE_AS_R2D, .function = NULL },
    { .to = ECU_FSM_STATE_AS_READY_WAIT_INV_DISABLE, .function = prv_ecu_fsm_start_inverters_disable },
};

/*!
 * \brief List of the possible transitions from AS emergency
 */
EAGLETRT_STATIC const struct Transition as_emergency_transitions[] = {
    { .to = ECU_FSM_STATE_AS_EMERGENCY, .function = NULL },
    { .to = ECU_FSM_STATE_AS_EMERGENCY_WAIT_INV_DISABLE, .function = prv_ecu_fsm_start_inverters_disable },
};

/*!
 * \brief List of the possible transitions from AS R2D
 */
EAGLETRT_STATIC const struct Transition as_r2d_transitions[] = {
    { .to = ECU_FSM_STATE_AS_EMERGENCY, .function = NULL },
    { .to = ECU_FSM_STATE_AS_DRIVING, .function = NULL },
};

/*!
 * \brief List of the possible transitions from AS driving
 */
EAGLETRT_STATIC const struct Transition as_driving_transitions[] = {
    { .to = ECU_FSM_STATE_AS_DRIVING, .function = NULL },
    { .to = ECU_FSM_STATE_AS_EMERGENCY, .function = NULL },
    { .to = ECU_FSM_STATE_AS_FINISHED, .function = NULL },
};

/*!
 * \brief List of the possible transitions from AS finished
 */
EAGLETRT_STATIC const struct Transition as_finished_transitions[] = {
    { .to = ECU_FSM_STATE_AS_FINISHED, .function = NULL },
    { .to = ECU_FSM_STATE_AS_FINISHED_WAIT_INV_DISABLE, .function = prv_ecu_fsm_start_inverters_disable },
};

/*!
 * \brief List of the possible transitions from AS off
 */
EAGLETRT_STATIC const struct Transition as_off_wait_ts_discharge_transitions[] = {
    { .to = ECU_FSM_STATE_AS_OFF, .function = NULL },
    { .to = ECU_FSM_STATE_AS_OFF_WAIT_TS_DISCHARGE, .function = NULL },
};

/*!
 * \brief List of the possible transitions from AS ready wait inverters disable
 */
EAGLETRT_STATIC const struct Transition as_ready_wait_inv_disable_transitions[] = {
    { .to = ECU_FSM_STATE_AS_EMERGENCY, .function = NULL },
    { .to = ECU_FSM_STATE_AS_READY_WAIT_INV_DISABLE, .function = NULL },
};

/*!
 * \brief List of the possible transitions from AS finished wait inverters disable
 */
EAGLETRT_STATIC const struct Transition as_finished_wait_inv_disable_transitions[] = {
    { .to = ECU_FSM_STATE_AS_FINISHED_WAIT_INV_DISABLE, .function = NULL },
    { .to = ECU_FSM_STATE_AS_FINISHED_WAIT_TS_DISCHARGE, .function = prv_ecu_fsm_start_ts_discharge },
};

/*!
 * \brief List of the possible transitions from AS finished wait TS discharge
 */
EAGLETRT_STATIC const struct Transition as_finished_wait_ts_discharge_transitions[] = {
    { .to = ECU_FSM_STATE_AS_FINISHED, .function = NULL },
    { .to = ECU_FSM_STATE_AS_FINISHED_WAIT_TS_DISCHARGE, .function = NULL },
};

/*!
 * \brief List of the possible transitions from AS emergency wait inverters disable
 */
EAGLETRT_STATIC const struct Transition as_emergency_wait_inv_disable_transitions[] = {
    { .to = ECU_FSM_STATE_AS_EMERGENCY_WAIT_INV_DISABLE, .function = NULL },
    { .to = ECU_FSM_STATE_AS_EMERGENCY_WAIT_TS_DISCHARGE, .function = prv_ecu_fsm_start_ts_discharge },
};

/*!
 * \brief List of the possible transitions from AS emergency wait TS discharge
 */
EAGLETRT_STATIC const struct Transition as_emergency_wait_ts_discharge_transitions[] = {
    { .to = ECU_FSM_STATE_AS_EMERGENCY, .function = NULL },
    { .to = ECU_FSM_STATE_AS_EMERGENCY_WAIT_TS_DISCHARGE, .function = NULL },
};

/*! @} */

/*!
 * \name States
 */
/*! @{ */

/*!
 * \brief List of all the states and information about each of them
 */
EAGLETRT_STATIC const struct State states[] = {
    [ECU_FSM_STATE_INIT] = {
        .id = ECU_FSM_STATE_INIT,
        .function = prv_ecu_fsm_state_init,
        .next_default = ECU_FSM_STATE_IDLE,
        .transitions = init_transitions,
        .num_transitions = EAGLETRT_FSM_TRANSITION_LEN(init_transitions),
    },
    [ECU_FSM_STATE_FATAL] = {
        .id = ECU_FSM_STATE_FATAL,
        .function = prv_ecu_fsm_state_fatal,
        .next_default = ECU_FSM_STATE_FATAL,
        .transitions = fatal_transitions,
        .num_transitions = EAGLETRT_FSM_TRANSITION_LEN(fatal_transitions),
    },
    [ECU_FSM_STATE_IDLE] = {
        .id = ECU_FSM_STATE_IDLE,
        .function = prv_ecu_fsm_state_idle,
        .next_default = ECU_FSM_STATE_IDLE,
        .transitions = idle_transitions,
        .num_transitions = EAGLETRT_FSM_TRANSITION_LEN(idle_transitions),
    },
    [ECU_FSM_STATE_FLASH] = {
        .id = ECU_FSM_STATE_FLASH,
        .function = prv_ecu_fsm_state_flash,
        .next_default = ECU_FSM_STATE_IDLE,
        .transitions = flash_transitions,
        .num_transitions = EAGLETRT_FSM_TRANSITION_LEN(flash_transitions),
    },
    [ECU_FSM_STATE_PAUSE] = {
        .id = ECU_FSM_STATE_PAUSE,
        .function = prv_ecu_fsm_state_pause,
        .next_default = ECU_FSM_STATE_IDLE,
        .transitions = pause_transitions,
        .num_transitions = EAGLETRT_FSM_TRANSITION_LEN(pause_transitions),
    },
    [ECU_FSM_STATE_MANUAL_WAIT_TS_PRECHARGE] = {
        .id = ECU_FSM_STATE_MANUAL_WAIT_TS_PRECHARGE,
        .function = prv_ecu_fsm_state_manual_wait_ts_precharge,
        .next_default = ECU_FSM_STATE_MANUAL_WAIT_TS_PRECHARGE,
        .transitions = manual_wait_ts_precharge_transitions,
        .num_transitions = EAGLETRT_FSM_TRANSITION_LEN(manual_wait_ts_precharge_transitions),
    },
    [ECU_FSM_STATE_AS_OFF] = {
        .id = ECU_FSM_STATE_AS_OFF,
        .function = prv_ecu_fsm_state_as_off,
        .next_default = ECU_FSM_STATE_AS_OFF,
        .transitions = as_off_transitions,
        .num_transitions = EAGLETRT_FSM_TRANSITION_LEN(as_off_transitions),
    },
    [ECU_FSM_STATE_WAIT_DRIVER] = {
        .id = ECU_FSM_STATE_WAIT_DRIVER,
        .function = prv_ecu_fsm_state_wait_driver,
        .next_default = ECU_FSM_STATE_WAIT_DRIVER,
        .transitions = wait_driver_transitions,
        .num_transitions = EAGLETRT_FSM_TRANSITION_LEN(wait_driver_transitions),
    },
    [ECU_FSM_STATE_MANUAL_WAIT_TS_DISCHARGE] = {
        .id = ECU_FSM_STATE_MANUAL_WAIT_TS_DISCHARGE,
        .function = prv_ecu_fsm_state_manual_wait_ts_discharge,
        .next_default = ECU_FSM_STATE_MANUAL_WAIT_TS_DISCHARGE,
        .transitions = manual_wait_ts_discharge_transitions,
        .num_transitions = EAGLETRT_FSM_TRANSITION_LEN(manual_wait_ts_discharge_transitions),
    },
    [ECU_FSM_STATE_MANUAL_WAIT_INV_ENABLE] = {
        .id = ECU_FSM_STATE_MANUAL_WAIT_INV_ENABLE,
        .function = prv_ecu_fsm_state_manual_wait_inv_enable,
        .next_default = ECU_FSM_STATE_MANUAL_WAIT_INV_ENABLE,
        .transitions = manual_wait_inv_enable_transitions,
        .num_transitions = EAGLETRT_FSM_TRANSITION_LEN(manual_wait_inv_enable_transitions),
    },
    [ECU_FSM_STATE_DRIVING] = {
        .id = ECU_FSM_STATE_DRIVING,
        .function = prv_ecu_fsm_state_driving,
        .next_default = ECU_FSM_STATE_DRIVING,
        .transitions = driving_transitions,
        .num_transitions = EAGLETRT_FSM_TRANSITION_LEN(driving_transitions),
    },
    [ECU_FSM_STATE_MANUAL_WAIT_INV_DISABLE] = {
        .id = ECU_FSM_STATE_MANUAL_WAIT_INV_DISABLE,
        .function = prv_ecu_fsm_state_manual_wait_inv_disable,
        .next_default = ECU_FSM_STATE_MANUAL_WAIT_INV_DISABLE,
        .transitions = manual_wait_inv_disable_transitions,
        .num_transitions = EAGLETRT_FSM_TRANSITION_LEN(manual_wait_inv_disable_transitions),
    },
    [ECU_FSM_STATE_AS_OFF_WAIT_TS_PRECHARGE] = {
        .id = ECU_FSM_STATE_AS_OFF_WAIT_TS_PRECHARGE,
        .function = prv_ecu_fsm_state_as_off_wait_ts_precharge,
        .next_default = ECU_FSM_STATE_AS_OFF_WAIT_TS_PRECHARGE,
        .transitions = as_off_wait_ts_precharge_transitions,
        .num_transitions = EAGLETRT_FSM_TRANSITION_LEN(as_off_wait_ts_precharge_transitions),
    },
    [ECU_FSM_STATE_AS_READY] = {
        .id = ECU_FSM_STATE_AS_READY,
        .function = prv_ecu_fsm_state_as_ready,
        .next_default = ECU_FSM_STATE_AS_READY,
        .transitions = as_ready_transitions,
        .num_transitions = EAGLETRT_FSM_TRANSITION_LEN(as_ready_transitions),
    },
    [ECU_FSM_STATE_AS_READY_WAIT_INV_ENABLE] = {
        .id = ECU_FSM_STATE_AS_READY_WAIT_INV_ENABLE,
        .function = prv_ecu_fsm_state_as_ready_wait_inv_enable,
        .next_default = ECU_FSM_STATE_AS_READY_WAIT_INV_ENABLE,
        .transitions = as_ready_wait_inv_enable_transitions,
        .num_transitions = EAGLETRT_FSM_TRANSITION_LEN(as_ready_wait_inv_enable_transitions),
    },
    [ECU_FSM_STATE_AS_EMERGENCY] = {
        .id = ECU_FSM_STATE_AS_EMERGENCY,
        .function = prv_ecu_fsm_state_as_emergency,
        .next_default = ECU_FSM_STATE_AS_EMERGENCY,
        .transitions = as_emergency_transitions,
        .num_transitions = EAGLETRT_FSM_TRANSITION_LEN(as_emergency_transitions),
    },
    [ECU_FSM_STATE_AS_R2D] = {
        .id = ECU_FSM_STATE_AS_R2D,
        .function = prv_ecu_fsm_state_as_r2d,
        .next_default = ECU_FSM_STATE_AS_DRIVING,
        .transitions = as_r2d_transitions,
        .num_transitions = EAGLETRT_FSM_TRANSITION_LEN(as_r2d_transitions),
    },
    [ECU_FSM_STATE_AS_DRIVING] = {
        .id = ECU_FSM_STATE_AS_DRIVING,
        .function = prv_ecu_fsm_state_as_driving,
        .next_default = ECU_FSM_STATE_AS_DRIVING,
        .transitions = as_driving_transitions,
        .num_transitions = EAGLETRT_FSM_TRANSITION_LEN(as_driving_transitions),
    },
    [ECU_FSM_STATE_AS_FINISHED] = {
        .id = ECU_FSM_STATE_AS_FINISHED,
        .function = prv_ecu_fsm_state_as_finished,
        .next_default = ECU_FSM_STATE_AS_FINISHED,
        .transitions = as_finished_transitions,
        .num_transitions = EAGLETRT_FSM_TRANSITION_LEN(as_finished_transitions),
    },
    [ECU_FSM_STATE_AS_OFF_WAIT_TS_DISCHARGE] = {
        .id = ECU_FSM_STATE_AS_OFF_WAIT_TS_DISCHARGE,
        .function = prv_ecu_fsm_state_as_off_wait_ts_discharge,
        .next_default = ECU_FSM_STATE_AS_OFF_WAIT_TS_DISCHARGE,
        .transitions = as_off_wait_ts_discharge_transitions,
        .num_transitions = EAGLETRT_FSM_TRANSITION_LEN(as_off_wait_ts_discharge_transitions),
    },
    [ECU_FSM_STATE_AS_READY_WAIT_INV_DISABLE] = {
        .id = ECU_FSM_STATE_AS_READY_WAIT_INV_DISABLE,
        .function = prv_ecu_fsm_state_as_ready_wait_inv_disable,
        .next_default = ECU_FSM_STATE_AS_READY_WAIT_INV_DISABLE,
        .transitions = as_ready_wait_inv_disable_transitions,
        .num_transitions = EAGLETRT_FSM_TRANSITION_LEN(as_ready_wait_inv_disable_transitions),
    },
    [ECU_FSM_STATE_AS_FINISHED_WAIT_INV_DISABLE] = {
        .id = ECU_FSM_STATE_AS_FINISHED_WAIT_INV_DISABLE,
        .function = prv_ecu_fsm_state_as_finished_wait_inv_disable,
        .next_default = ECU_FSM_STATE_AS_FINISHED_WAIT_INV_DISABLE,
        .transitions = as_finished_wait_inv_disable_transitions,
        .num_transitions = EAGLETRT_FSM_TRANSITION_LEN(as_finished_wait_inv_disable_transitions),
    },
    [ECU_FSM_STATE_AS_FINISHED_WAIT_TS_DISCHARGE] = {
        .id = ECU_FSM_STATE_AS_FINISHED_WAIT_TS_DISCHARGE,
        .function = prv_ecu_fsm_state_as_finished_wait_ts_discharge,
        .next_default = ECU_FSM_STATE_AS_FINISHED_WAIT_TS_DISCHARGE,
        .transitions = as_finished_wait_ts_discharge_transitions,
        .num_transitions = EAGLETRT_FSM_TRANSITION_LEN(as_finished_wait_ts_discharge_transitions),
    },
    [ECU_FSM_STATE_AS_EMERGENCY_WAIT_INV_DISABLE] = {
        .id = ECU_FSM_STATE_AS_EMERGENCY_WAIT_INV_DISABLE,
        .function = prv_ecu_fsm_state_as_emergency_wait_inv_disable,
        .next_default = ECU_FSM_STATE_AS_EMERGENCY_WAIT_INV_DISABLE,
        .transitions = as_emergency_wait_inv_disable_transitions,
        .num_transitions = EAGLETRT_FSM_TRANSITION_LEN(as_emergency_wait_inv_disable_transitions),
    },
    [ECU_FSM_STATE_AS_EMERGENCY_WAIT_TS_DISCHARGE] = {
        .id = ECU_FSM_STATE_AS_EMERGENCY_WAIT_TS_DISCHARGE,
        .function = prv_ecu_fsm_state_as_emergency_wait_ts_discharge,
        .next_default = ECU_FSM_STATE_AS_EMERGENCY_WAIT_TS_DISCHARGE,
        .transitions = as_emergency_wait_ts_discharge_transitions,
        .num_transitions = EAGLETRT_FSM_TRANSITION_LEN(as_emergency_wait_ts_discharge_transitions),
    },
};

/*! @} */

/*!
 * \name Public API
 */
/*! @{ */

enum EcuFsmReturnCode ecu_fsm_api_init(struct EcuFsmConfig *config) {
    if (config == NULL || config->get_tick == NULL) {
        return ECU_FSM_RC_NULL_POINTER;
    }

    ecu_fsm_handler.config = config;

    if (fsm_api_init(&ecu_fsm_handler.internal_handler, states, ECU_FSM_STATE_COUNT, ECU_FSM_STATE_INIT) != FSM_RC_OK) {
        return ECU_FSM_RC_ERROR;
    }

    for (uint8_t watchdog_id = 0U; watchdog_id < ECU_FSM_WATCHDOG_COUNT; ++watchdog_id) {
        EAGLETRT_API_UNUSED(ecu_watchdogs_api_init_watchdog(&prv_ecu_fsm_watchdogs[watchdog_id],
                                                            prv_ecu_fsm_watchdog_timeouts[watchdog_id],
                                                            prv_ecu_fsm_watchdog_on_timeout,
                                                            NULL));
    }

    return ECU_FSM_RC_OK;
}

enum EcuFsmReturnCode ecu_fsm_api_run(void *context) {
    prv_ecu_fsm_log_and_update_info_on_state_change();

    if (fsm_api_run_state(&ecu_fsm_handler.internal_handler, context) != FSM_RC_OK) {
        return ECU_FSM_RC_ERROR;
    }

    return ECU_FSM_RC_OK;
}

enum EcuFsmStateId ecu_fsm_api_get_state(void) {
    return fsm_api_get_state(&ecu_fsm_handler.internal_handler);
}

struct EcuFsmInfo ecu_fsm_api_get_info(void) {
    return ecu_fsm_handler.info;
}

/*! @} */

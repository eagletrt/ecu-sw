/*!
 * \file vehicle-api.c
 *
 * \author Thomas Moretti [majorfrost173@gmail.com]
 * \author Dorijan Di Zepp
 *
 * \brief Encapsulated implementation of the vehicle state handler.
 */

#include "vehicle-api.h"
#include <stddef.h>
#include "eagletrt.h"
#include "ecu-watchdogs-api.h"
#include "can-primary.h"

/*!
 * \brief Private module-scope instance handling state data.
 */
EAGLETRT_STATIC struct VehicleHandler vehicle_handler;

/*!
 * \brief Called on timeout of the TS ON button hold watchdog.
 *
 * \details Moves PRESSED to TRIGGERED. The watchdog is left timed out: the next release or
 *     latch resets it.
 *
 * \param[in] context Unused.
 */
EAGLETRT_STATIC void prv_vehicle_on_ts_on_button_press_timeout(void *context) {
    EAGLETRT_API_UNUSED(context);

    struct VehicleTsonButtonHandler *ts_on_button_handler = &vehicle_handler.ts_on_button_handler;

    if (ts_on_button_handler->status == VEHICLE_TS_ON_BUTTON_STATUS_PRESSED) {
        ts_on_button_handler->status = VEHICLE_TS_ON_BUTTON_STATUS_TRIGGERED;
    }
}

/*!
 * \brief Called when no TS ON button frame arrives within the message timeout.
 *
 * \details Treats the button as released: moves to NONE and resets the hold watchdog.
 *     The message watchdog is left timed out: the next frame feeds it back to running.
 *
 * \param[in] context Unused.
 */
EAGLETRT_STATIC void prv_vehicle_on_ts_on_button_message_timeout(void *context) {
    EAGLETRT_API_UNUSED(context);

    struct VehicleTsonButtonHandler *ts_on_button_handler = &vehicle_handler.ts_on_button_handler;

    ts_on_button_handler->status = VEHICLE_TS_ON_BUTTON_STATUS_NONE;

    ecu_watchdogs_api_reset(&ts_on_button_handler->press_watchdog);
}

enum VehicleReturnCode vehicle_api_init(vehicle_ptt_control_callback ptt_control) {
    if (ptt_control == NULL) {
        return VEHICLE_RC_NULL_POINTER;
    }

    struct VehicleTsonButtonHandler *ts_on_button_handler = &vehicle_handler.ts_on_button_handler;

    vehicle_handler.ptt_control = ptt_control;
    vehicle_handler.ts_on_button_handler.status = VEHICLE_TS_ON_BUTTON_STATUS_NONE;

    constexpr uint32_t ts_on_button_trigger_time = 2000U;
    if (ecu_watchdogs_api_init_watchdog(&ts_on_button_handler->press_watchdog,
                                        ts_on_button_trigger_time,
                                        prv_vehicle_on_ts_on_button_press_timeout,
                                        NULL) != ECU_WATCHDOGS_RC_OK) {
        return VEHICLE_RC_ERROR;
    }

    constexpr uint32_t ts_on_button_timeout_time = can_primary_cycle_time_steeringwheelbuttonstatus * 3U;
    if (ecu_watchdogs_api_init_watchdog(&ts_on_button_handler->timeout_watchdog,
                                        ts_on_button_timeout_time,
                                        prv_vehicle_on_ts_on_button_message_timeout,
                                        NULL) != ECU_WATCHDOGS_RC_OK) {
        return VEHICLE_RC_ERROR;
    }

    if (ecu_watchdogs_api_start(&ts_on_button_handler->timeout_watchdog) != ECU_WATCHDOGS_RC_OK) {
        return VEHICLE_RC_ERROR;
    }

    return VEHICLE_RC_OK;
}

enum VehicleReturnCode vehicle_api_ts_on_button_handle_press(bool pressed) {
    struct VehicleTsonButtonHandler *ts_on_button_handler = &vehicle_handler.ts_on_button_handler;

    ecu_watchdogs_api_feed(&ts_on_button_handler->timeout_watchdog);

    // If the button is pressed while released, start the watchdog
    if (pressed && ts_on_button_handler->status == VEHICLE_TS_ON_BUTTON_STATUS_NONE) {
        ts_on_button_handler->status = VEHICLE_TS_ON_BUTTON_STATUS_PRESSED;
        ecu_watchdogs_api_start(&ts_on_button_handler->press_watchdog);
    }
    // If the button is released, reset the status and the watchdog
    else if (!pressed) {
        ts_on_button_handler->status = VEHICLE_TS_ON_BUTTON_STATUS_NONE;
        ecu_watchdogs_api_reset(&ts_on_button_handler->press_watchdog);
    }
    // A press while PRESSED, TRIGGERED or LOCKED is ignored

    return VEHICLE_RC_OK;
}

enum VehicleTsonButtonStatus vehicle_api_ts_on_button_get_status(void) {
    return vehicle_handler.ts_on_button_handler.status;
}

void vehicle_api_ts_on_button_latch(void) {
    struct VehicleTsonButtonHandler *ts_on_button_handler = &vehicle_handler.ts_on_button_handler;

    if (ts_on_button_handler->status == VEHICLE_TS_ON_BUTTON_STATUS_PRESSED || ts_on_button_handler->status == VEHICLE_TS_ON_BUTTON_STATUS_TRIGGERED) {
        ts_on_button_handler->status = VEHICLE_TS_ON_BUTTON_STATUS_LOCKED;
        ecu_watchdogs_api_reset(&ts_on_button_handler->press_watchdog);
    }
}

enum VehicleReturnCode vehicle_api_set_ptt(bool state) {
    if (vehicle_handler.ptt_control == NULL) {
        return VEHICLE_RC_ERROR;
    }

    return vehicle_handler.ptt_control(state);
}

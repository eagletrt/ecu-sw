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

/*!
 * \brief Private module-scope instance handling state data.
 */
EAGLETRT_STATIC struct VehicleHandler vehicle_handler;

/*!
 * \brief Called on timeout of the TS ON button watchdog.
 *
 * \details Sets the button status as triggered and resets the watchdog.
 *
 * \param[in] context Unused.
 */
EAGLETRT_STATIC void prv_vehicle_on_ts_on_button_timeout(void *context) {
    EAGLETRT_API_UNUSED(context);

    struct VehicleTsonButtonHandler *ts_on_button_handler = &vehicle_handler.ts_on_button_handler;
    ts_on_button_handler->status.triggered = true;

    ecu_watchdogs_api_reset(&ts_on_button_handler->watchdog);
}

enum VehicleReturnCode vehicle_api_init(vehicle_ptt_control_callback ptt_control) {
    if (ptt_control == NULL) {
        return VEHICLE_RC_NULL_POINTER;
    }

    vehicle_handler.ptt_control = ptt_control;
    vehicle_handler.ts_on_button_handler.status.pressed = false;
    vehicle_handler.ts_on_button_handler.status.latched = false;
    vehicle_handler.ts_on_button_handler.status.triggered = false;

    constexpr uint32_t ts_on_button_trigger_time = 2000U;
    if (ecu_watchdogs_api_init_watchdog(&vehicle_handler.ts_on_button_handler.watchdog,
                                        ts_on_button_trigger_time,
                                        prv_vehicle_on_ts_on_button_timeout,
                                        NULL) != ECU_WATCHDOGS_RC_OK) {
        return VEHICLE_RC_ERROR;
    }

    return VEHICLE_RC_OK;
}

enum VehicleReturnCode vehicle_api_untrigger_ts_on_button(void) {
    vehicle_handler.ts_on_button_handler.status.triggered = false;

    return VEHICLE_RC_OK;
}

enum VehicleReturnCode vehicle_api_set_ts_on_button_latched(bool latched) {
    vehicle_handler.ts_on_button_handler.status.latched = latched;

    return VEHICLE_RC_OK;
}

enum VehicleReturnCode vehicle_api_handle_ts_on_button(bool pressed) {
    struct VehicleTsonButtonHandler *ts_on_button_handler = &vehicle_handler.ts_on_button_handler;

    // as suggested below, if the button is latched, we early return so that we don't touch the watchdog.
    if (ts_on_button_handler->status.latched) {
        // keep button low, as latching it while it's still pressed keeps it as pressed until we unlatch it.
        ts_on_button_handler->status.pressed = false;
        return VEHICLE_RC_OK;
    }

    // set the button as pressed after checking if it is latched
    ts_on_button_handler->status.pressed = pressed;

    // WARN: here if we hold the button after we go into timeout (which resets the watchdog and reports success), we would still
    // report a success status (button has been pressed for long enough) even if we are not in the right FSM state,
    // which implies we could report the button to have already been pressed for long enough even after not pressing it at all.
    // a strategy could be latching the button so that pressing it doesn't to anything unless we "enable" it.

    // first time pressing the button (the watchdog is neither running nor timed out)
    if (pressed &&
        !ecu_watchdogs_api_is_running(&ts_on_button_handler->watchdog) &&
        !ecu_watchdogs_api_is_timed_out(&ts_on_button_handler->watchdog)) {
        ecu_watchdogs_api_start(&ts_on_button_handler->watchdog);
    }
    // we aren't or stopped pressing the button (so the watchdog was either running or not and couldn't be timed out)
    else if (!pressed /* && ecu_watchdogs_api_is_running(&ts_on_button_handler->watchdog) */) {
        ecu_watchdogs_api_reset(&ts_on_button_handler->watchdog);
    }

    return VEHICLE_RC_OK;
}

enum VehicleReturnCode vehicle_api_set_ptt(bool state) {
    if (vehicle_handler.ptt_control == NULL) {
        return VEHICLE_RC_ERROR;
    }

    return vehicle_handler.ptt_control(state);
}

bool vehicle_api_is_ts_on_button_triggered(void) {
    return vehicle_handler.ts_on_button_handler.status.triggered;
}

bool vehicle_api_is_ts_on_button_latched(void) {
    return vehicle_handler.ts_on_button_handler.status.latched;
}

bool vehicle_api_is_ts_on_button_pressed(void) {
    return vehicle_handler.ts_on_button_handler.status.pressed;
}

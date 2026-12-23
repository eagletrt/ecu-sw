/*!
 * \file pedals-api.c
 * \author Dorijan Di Zepp
 * \date 2026-03-25
 * \brief Implementation of the pedals module API.
 */

#include <string.h>

#include "pedals-api.h"
#include "ecu-watchdogs-api.h"

/*!
 * \brief Internal module handler.
 * \details Hidden from external linkage to enforce API-only access.
 */
EAGLETRT_STATIC struct PedalsHandler pedals_handler;

EAGLETRT_STATIC void prv_pedals_on_throttle_timeout(void *context) {
    EAGLETRT_API_UNUSED(context);
}

enum PedalsReturnCode pedals_api_init(void) {
    memset(&pedals_handler, 0U, sizeof(pedals_handler));

    constexpr uint32_t pedals_timeout_ms = 120U;
    if (ecu_watchdogs_api_init_watchdog(&pedals_handler.throttle_timeout_watchdog,
                                        pedals_timeout_ms,
                                        prv_pedals_on_throttle_timeout,
                                        NULL) != ECU_WATCHDOGS_RC_OK) {
        return PEDALS_RC_ERROR;
    }

    if (ecu_watchdogs_api_start(&pedals_handler.throttle_timeout_watchdog) != ECU_WATCHDOGS_RC_OK) {
        return PEDALS_RC_ERROR;
    }

    return PEDALS_RC_OK;
}

enum PedalsReturnCode pedals_api_set_throttle(float throttle) {
    if (throttle < 0.0F || throttle > 1.0F) {
        return PEDALS_RC_ERROR;
    }

    ecu_watchdogs_api_feed(&pedals_handler.throttle_timeout_watchdog);

    pedals_handler.throttle = throttle;
    return PEDALS_RC_OK;
}

enum PedalsReturnCode pedals_api_set_brake(float brake) {
    if (brake < 0.0F || brake > 1.0F) {
        return PEDALS_RC_ERROR;
    }

    pedals_handler.brake = brake;
    return PEDALS_RC_OK;
}

enum PedalsReturnCode pedals_api_set_brake_pressure(float brake_pressure) {
    if (brake_pressure < 0.0F || brake_pressure > PEDALS_MAX_BRAKE_PRESSURE_BAR) {
        return PEDALS_RC_ERROR;
    }

    pedals_handler.brake_pressure = brake_pressure;
    return PEDALS_RC_OK;
}

float pedals_api_get_requested_throttle_torque(void) {
    return PEDALS_MAX_TORQUE_NM * pedals_handler.throttle;
}

bool pedals_api_is_brake_pressed(void) {
    return (pedals_handler.brake_pressure >= PEDALS_BRAKE_THRESHOLD_BAR);
}

float pedals_api_get_throttle(void) {
    return pedals_handler.throttle;
}

float pedals_api_get_brake(void) {
    return pedals_handler.brake;
}

float pedals_api_get_brake_pressure(void) {
    return pedals_handler.brake_pressure;
}

bool pedals_api_is_timeout(void) {
    return ecu_watchdogs_api_is_timed_out(&pedals_handler.throttle_timeout_watchdog);
}

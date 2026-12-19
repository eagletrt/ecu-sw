/*!
 * \file pedals.h
 * \author Dorijan Di Zepp
 * \date 2026-03-21
 * \brief Module for managing the pedals states and physical constraints.
 */

#ifndef PEDALS_H
#define PEDALS_H

#include "watchdogs.h"

#define PEDALS_MAX_BRAKE_PRESSURE_BAR (100.0F)
#define PEDALS_MAX_TORQUE_NM (29.1F)
#define PEDALS_BRAKE_THRESHOLD_BAR (1.2F)

/*!
 * \brief Return codes for the pedals module APIs.
 */
enum PedalsReturnCode {
    PEDALS_RC_OK,    /*!< Operation completed successfully */
    PEDALS_RC_ERROR, /*!< Operation Not completed */
};

/*!
 * \brief Internal state of the pedals module.
 */
struct PedalsHandler {
    float throttle;                            /*!< The throttle position in percentage from 0.0 to 1.0 */
    float brake;                               /*!< The brake position in percentage from 0.0 to 1.0 */
    float brake_pressure;                      /*!< Brake pressure in bars */
    struct Watchdog throttle_timeout_watchdog; /*!< Throttle timeout watchdog */
};

#endif // PEDALS_H

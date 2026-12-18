/*!
 * \file ecu-watchdogs.h
 *
 * \brief Types used by the ECU watchdogs module.
 */

#ifndef ECU_WATCHDOGS_H
#define ECU_WATCHDOGS_H

#include <stdint.h>

#include "watchdogs.h"

/*!
 * \brief Return codes of the ECU watchdogs module.
 */
enum EcuWatchdogsReturnCode : uint8_t {
    ECU_WATCHDOGS_RC_OK,           /*!< Success */
    ECU_WATCHDOGS_RC_NULL_POINTER, /*!< A required pointer is NULL */
    ECU_WATCHDOGS_RC_ERROR,        /*!< The underlying library failed */
};

/*!
 * \brief Returns the current tick.
 *
 * \return The current tick in milliseconds.
 */
typedef uint32_t (*ecu_watchdogs_get_tick_callback)(void);

#endif // ECU_WATCHDOGS_H

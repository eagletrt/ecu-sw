/*!
 * \file shutdown-api.h
 * \author Alessandro Bridi <ale.bridi15@gmail.com>
 * \date 2026-07-29
 * \brief This file defines functions for the Shutdown line management.
 */
#ifndef SHUTDOWN_API_H
#define SHUTDOWN_API_H

#include "shutdown.h"

/*!
 * \brief Initializes the shutdown line management using the provided configuration.
 *
 * \param[in] config Pointer to the shutdown configuration structure containing
 *                   the required callbacks.
 *
 * \retval SHUTDOWN_RC_OK           The shutdown line management was initialized successfully.
 * \retval SHUTDOWN_RC_NULL_POINTER \p config or one of its required callbacks is NULL.
 */
enum ShutdownReturnCode shutdown_api_init(struct ShutdownConfig *config);

/*!
 * \brief Controls the state of the shutdown line relay.
 *
 * \param[in] relay_state The desired state of the shutdown line relay
 *                        (\c true for closed, \c false for open).
 *
 * \retval SHUTDOWN_RC_OK           The shutdown line relay state was set successfully.
 * \retval SHUTDOWN_RC_NULL_POINTER The relay control callback is NULL.
 */
enum ShutdownReturnCode shutdown_api_control_relay(enum ShutdownRelayState relay_state);

/*!
 * \brief Run a conversion of the voltage readings for the shutdown line.
 *
 * \retval SHUTDOWN_RC_OK           The conversion started successfully.
 * \retval SHUTDOWN_RC_ERROR        An error occurred while starting the conversion.
 * \retval SHUTDOWN_RC_NULL_POINTER The conversion callback is not configured.
 */
enum ShutdownReturnCode shutdown_api_run_conversion(void);

/*!
 * \brief Sets the voltage reading for the specified shutdown line position.
 *
 * \param[in] name    The reading position for which to set the shutdown line state.
 * \param[in] voltage The voltage reading to set for the specified reading position.
 *
 * \retval SHUTDOWN_RC_OK if the voltage reading was set successfully.
 * \retval SHUTDOWN_RC_ERROR if an error occurred while setting the voltage reading (e.g. invalid reading position).
 */
enum ShutdownReturnCode shutdown_api_set_voltage(enum ShutdownName name, float voltage);

/*!
 * \brief Gets the current state of the shutdown line for the specified reading position.
 *
 * \param[in] name The reading position for which to get the shutdown line state.
 *
 * \retval SHUTDOWN_STATE_OPEN if the shutdown line is open (voltage below the lower threshold).
 * \retval SHUTDOWN_STATE_CLOSED if the shutdown line is closed (voltage above the upper threshold).
 * \retval SHUTDOWN_STATE_ERROR if the shutdown line is in an implausible state (voltage between the lower and upper thresholds).
 */
enum ShutdownState shutdown_api_get_state(enum ShutdownName name);

/*!
 * \brief Gets the voltage reading for the specified shutdown line position.
 *
 * \param[in] name The reading position for which to get the voltage reading.
 *
 * \return The voltage reading for the specified reading position.
 */
float shutdown_api_get_voltage(enum ShutdownName name);

#endif // SHUTDOWN_API_H

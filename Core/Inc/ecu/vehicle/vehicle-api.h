/*!
 * \file vehicle-api.h
 * \author Dorijan Di Zepp
 * \brief Public API declarations for managing the encapsulated vehicle context.
 */

#ifndef VEHICLE_API_H
#define VEHICLE_API_H

#include "vehicle.h"
#include <stdbool.h>

/*!
 * \brief Initializes the internal vehicle handler flags to their default states.
 *
 * \param ptt_control A callback that drives the PTT output pin.
 *
 * \retval VEHICLE_RC_OK on success.
 * \retval VEHICLE_RC_NULL_POINTER if \p ptt_control is NULL.
 */
enum VehicleReturnCode vehicle_api_init(vehicle_ptt_control_callback ptt_control);

/*!
 * \brief Untrigger the button.
 *
 * \details You should never want to trigger the button manually, hence why it can only *untrigger* it.
 *
 * \return VEHICLE_RC_OK Always.
 */
enum VehicleReturnCode vehicle_api_untrigger_ts_on_button(void);

/*!
 * \brief Set the latched status of the button.
 *
 * \param[in] latched true to latch the button, false to unlatch it.
 */
enum VehicleReturnCode vehicle_api_set_ts_on_button_latched(bool latched);

/*!
 * \brief Handles the press of the button.
 *
 * \details Because a latched button status doesn't register presses, \p pressed can be ignored.
 *
 * \param[in] pressed true to signal a pressed button, false if unpressed.
 */
enum VehicleReturnCode vehicle_api_handle_ts_on_button(bool pressed);

/*!
 * \brief Drives the PTT output pin.
 *
 * \details Mirrors the steering-wheel PTT button (received over CAN) onto the pin
 *     through the callback supplied at \ref vehicle_api_init.
 *
 * \param state true to assert the PTT line, false to release it.
 *
 * \retval VEHICLE_RC_OK on success.
 * \retval VEHICLE_RC_ERROR if no control callback was configured.
 */
enum VehicleReturnCode vehicle_api_set_ptt(bool state);

/*!
 * \brief Return whether the Tractive System ON button is pressed or not.
 *
 * \details While the button is latched, it will be kept low (unpressed) and won't register changes, even if physically pressed.
 *          This is made in order to avoid unintentional button presses that can cause it to be triggered without care.
 *
 * \return The current boolean state of the flag.
 */
bool vehicle_api_is_ts_on_button_triggered(void);

/*!
 * \brief Return whether the Tractive System ON button is pressed or not.
 *
 * \details While the button is latched, it will be kept low (unpressed) and won't register changes, even if physically pressed.
 *          This is made in order to avoid unintentional button presses that can cause it to be triggered without care.
 *
 * \return The current boolean state of the flag.
 */
bool vehicle_api_is_ts_on_button_latched(void);

/*!
 * \brief Return whether the Tractive System ON button is pressed or not.
 *
 * \details While the button is latched, it will be kept low (unpressed) and won't register changes, even if physically pressed.
 *          This is made in order to avoid unintentional button presses that can cause it to be triggered without care.
 *
 * \return The current boolean state of the flag.
 */
bool vehicle_api_is_ts_on_button_pressed(void);

#endif

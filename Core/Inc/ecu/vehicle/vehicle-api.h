/*!
 * \file vehicle-api.h
 *
 * \author Thomas Moretti [majorfrost173@gmail.com]
 * \author Dorijan Di Zepp
 *
 * \brief Public API of the vehicle module.
 */

#ifndef VEHICLE_API_H
#define VEHICLE_API_H

#include "vehicle.h"
#include <stdbool.h>

/*!
 * \brief Initializes the vehicle module.
 *
 * \details Stores the PTT callback, sets the TS ON button to NONE, initializes its hold timer
 *     and starts its message timeout.
 *
 * \param ptt_control A callback that drives the PTT output pin.
 *
 * \retval VEHICLE_RC_OK on success.
 * \retval VEHICLE_RC_NULL_POINTER if \p ptt_control is NULL.
 * \retval VEHICLE_RC_ERROR if a watchdog could not be initialized or started.
 */
enum VehicleReturnCode vehicle_api_init(vehicle_ptt_control_callback ptt_control);

/*!
 * \brief Handle the TS ON button press from the steering wheel.
 *
 * \details Call it for every button frame, as it also feeds the message timeout.
 *     A press only counts while the status is NONE. A release always moves to NONE.
 *
 * \param[in] pressed true if the button has been pressed, false if released.
 *
 * \retval VEHICLE_RC_OK Always.
 */
enum VehicleReturnCode vehicle_api_ts_on_button_handle_press(bool pressed);

/*!
 * \brief Returns the current TS ON button status.
 *
 * \return The current \ref VehicleTsonButtonStatus.
 */
enum VehicleTsonButtonStatus vehicle_api_ts_on_button_get_status(void);

/*!
 * \brief Marks the current press as used.
 *
 * \details From PRESSED or TRIGGERED, moves to LOCKED and resets the hold timer: the button
 *     then reads as LOCKED, and ignores presses, until it is released. From NONE or
 *     LOCKED it does nothing, so it is safe to call on every FSM transition.
 */
void vehicle_api_ts_on_button_latch(void);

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

#endif

/*!
 * \file controls-api.h
 * \date 2026-10-27
 * \authors Thomas Moretti [majorfrost173@gmail.com]
 *
 * \brief Function declarations of the controls module.
 */

#ifndef CONTROLS_API_H
#define CONTROLS_API_H

#include "controls.h"

/*!
 * \brief Initialize the module
 *
 * Resets all the controls state to zero before storing the callbacks.
 *
 * \param[in] send A pointer to the function used to send data
 * \param[in] send_receive A pointer to the function used to send and receive data
 *
 * \return CONTROLS_RC_OK if the module was initialized successfully, CONTROLS_RC_NULL_POINTER if \p send or \p send_receive is NULL
 */
enum ControlsReturnCode controls_api_init(controls_send_callback send, controls_send_receive_callback send_receive);

/*!
 * \brief Get the level of the specified \p control
 *
 * \param[in] control The name of the control
 *
 * \return The level associated with the specified \p control, or 0.0f if the \p control is not valid
 */
float controls_api_get_control_level(enum ControlsLevel control);

/*!
 * \brief Set the \p level of the specified \p control
 *
 * The \p level is clamped to the range [0, controls_api_max_level] before being stored.
 *
 * \param[in] control The name of the control
 * \param[in] level The level to set the specified \p control to
 *
 * \return CONTROLS_RC_OK if the level was set, CONTROLS_RC_ERROR if the \p control is not valid
 */
enum ControlsReturnCode controls_api_set_control_level(enum ControlsLevel control, float level);

/*!
 * \brief Get the current state of the slip control
 *
 * \return true if the slip control is toggled on, false otherwise
 */
bool controls_api_get_slip_control(void);

/*!
 * \brief Toggle the slip control on or off
 *
 * \param[in] toggled true to toggle the slip control on, false to toggle it off
 *
 * \return CONTROLS_RC_OK
 */
enum ControlsReturnCode controls_api_set_slip_control(bool toggled);

/*!
 * \brief Get the requested torque of the specified \p wheel
 *
 * \param[in] wheel The name of the wheel
 *
 * \return The requested torque to the \p wheel in Nm, or 0.0f if the \p wheel is not valid
 */
float controls_api_get_torque(enum EphorusWheel wheel);

/*!
 * \brief Set the requested \p torque of the specified \p wheel
 *
 * The \p torque is stored as is, without clamping.
 *
 * \param[in] wheel The name of the wheel
 * \param[in] torque The wanted torque to the \p wheel in Nm
 *
 * \return CONTROLS_RC_OK if the torque was set, CONTROLS_RC_ERROR if the \p wheel is not valid
 */
enum ControlsReturnCode controls_api_set_torque(enum EphorusWheel wheel, float torque);

/*!
 * \brief Get the current status of the controls
 *
 * \return The current status
 */
enum ControlsStatus controls_api_get_status(void);

/*!
 * \brief Set the \p status of the controls
 *
 * \param[in] status The desired status
 *
 * \return CONTROLS_RC_OK if the status was set, CONTROLS_RC_ERROR if the \p status is not valid
 */
enum ControlsReturnCode controls_api_set_status(enum ControlsStatus status);

/*!
 * \brief Periodically send the controls over the CAN bus
 *
 * \param[in] tick_ms The current time tick in ms
 *
 * \return CONTROLS_RC_OK
 */
enum ControlsReturnCode controls_api_periodically_send_controls(uint32_t tick_ms);

#endif // CONTROLS_API_H

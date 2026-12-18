/*!
 * \file vehicle.h
 *
 * \author Thomas Moretti [majorfrost173@gmail.com]
 * \author Dorijan Di Zepp
 *
 * \brief Types of the vehicle module.
 * \details Driver inputs received from the steering wheel: the TS ON button, read by the
 *     FSM, and the PTT button, mirrored onto a GPIO.
 */

#ifndef VEHICLE_H
#define VEHICLE_H

#include <stdbool.h>
#include "watchdogs.h"

/*!
 * \brief Return code for the vehicle module.
 */
enum VehicleReturnCode {
    VEHICLE_RC_OK,           /*!< Operation completed successfully. */
    VEHICLE_RC_ERROR,        /*!< An error occurred. */
    VEHICLE_RC_NULL_POINTER, /*!< A null pointer was passed as an argument to a function. */
};

/*!
 * \brief Callback used to drive the PTT output pin.
 *
 * \param[in] state true to assert the PTT line, false to release it.
 */
typedef enum VehicleReturnCode (*vehicle_ptt_control_callback)(bool state);

/*!
 * \brief State of the TS ON button.
 *
 * \details The button is a small state machine. The status is both its state and what
 *     callers read: only \ref VEHICLE_TS_ON_BUTTON_STATUS_PRESSED and
 *     \ref VEHICLE_TS_ON_BUTTON_STATUS_TRIGGERED mean the button asks for something.
 *
 *     | Status    | press                  | release      | 2 s timeout | latch     |
 *     |-----------|------------------------|--------------|-------------|-----------|
 *     | NONE      | PRESSED, start timer   | -            | -           | -         |
 *     | PRESSED   | - (repeated frame)     | NONE         | TRIGGERED   | LOCKED    |
 *     | TRIGGERED | -                      | NONE         | -           | LOCKED    |
 *     | LOCKED    | - (ignored)            | NONE         | -           | -         |
 *
 *     Every release and every latch resets the timer, so it is idle whenever the status is
 *     NONE or LOCKED.
 */
enum VehicleTsonButtonStatus {
    VEHICLE_TS_ON_BUTTON_STATUS_NONE,      /*!< Released, nothing requested. */
    VEHICLE_TS_ON_BUTTON_STATUS_PRESSED,   /*!< Held for less than the trigger time. */
    VEHICLE_TS_ON_BUTTON_STATUS_TRIGGERED, /*!< Held for at least the trigger time (long press). */
    VEHICLE_TS_ON_BUTTON_STATUS_LOCKED,    /*!< Already acted on: ignored until released. */
};

/*!
 * \brief TS ON button state and its hold timer.
 */
struct VehicleTsonButtonHandler {
    enum VehicleTsonButtonStatus status; /*!< Current button state, see \ref VehicleTsonButtonStatus. */
    struct Watchdog watchdog;            /*!< Times the hold; its timeout moves PRESSED to TRIGGERED. */
};

/*!
 * \brief State of the vehicle module.
 */
struct VehicleHandler {
    /*!
     * \brief Callback that drives the PTT output pin.
     * \details Mirrors the steering-wheel PTT button (received over CAN) onto a GPIO.
     */
    vehicle_ptt_control_callback ptt_control;

    struct VehicleTsonButtonHandler ts_on_button_handler; /*!< TS ON button state machine. */
};

#endif

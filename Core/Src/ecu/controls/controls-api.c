/*!
 * \file controls-api.c
 * \date 2026-10-27
 * \authors Thomas Moretti [majorfrost173@gmail.com]
 *
 * \brief Implementation of the controls module.
 */

#include "controls-api.h"
#include "can-communication-api.h"

#include "eagletrt-api.h"
#include "can-primary-api.h"
#include <string.h>

EAGLETRT_STATIC struct ControlsHandler controls_handler;

enum ControlsReturnCode controls_api_init(controls_send_callback send, controls_send_receive_callback send_receive) {
    if (send == NULL || send_receive == NULL) {
        return CONTROLS_RC_NULL_POINTER;
    }

    memset(&controls_handler, 0U, sizeof(struct ControlsHandler));

    controls_handler.send = send;
    controls_handler.send_receive = send_receive;

    return CONTROLS_RC_OK;
}

float controls_api_get_control_level(enum ControlsLevel control) {
    // If the specified control is not valid default to 0, otherwise return the current value of the control
    return (control >= CONTROLS_LEVEL_COUNT ? .0F : controls_handler.level[control]);
}

enum ControlsReturnCode controls_api_set_control_level(enum ControlsLevel control, float level) {
    if (control >= CONTROLS_LEVEL_COUNT) {
        return CONTROLS_RC_ERROR;
    }

    constexpr float controls_api_max_level = 1.F;
    controls_handler.level[control] = EAGLETRT_API_CLAMP(level, .0F, controls_api_max_level);

    return CONTROLS_RC_OK;
}

bool controls_api_get_slip_control(void) {
    return controls_handler.slip_toggled;
}

enum ControlsReturnCode controls_api_set_slip_control(bool toggled) {
    controls_handler.slip_toggled = toggled;

    return CONTROLS_RC_OK;
}

float controls_api_get_torque(enum EphorusWheel wheel) {
    return (wheel >= EPHORUS_WHEEL_COUNT ? .0F : controls_handler.requested_torque_nm[wheel]);
}

enum ControlsReturnCode controls_api_set_torque(enum EphorusWheel wheel, float torque) {
    if (wheel >= EPHORUS_WHEEL_COUNT) {
        return CONTROLS_RC_ERROR;
    }

    controls_handler.requested_torque_nm[wheel] = torque;

    return CONTROLS_RC_OK;
}

enum ControlsStatus controls_api_get_status(void) {
    return controls_handler.status;
}

enum ControlsReturnCode controls_api_set_status(enum ControlsStatus status) {
    if (status >= CONTROLS_STATUS_COUNT) {
        return CONTROLS_RC_ERROR;
    }

    controls_handler.status = status;

    return CONTROLS_RC_OK;
}

// TODO: move to timebase
enum ControlsReturnCode controls_api_periodically_send_controls(uint32_t tick_ms) {
    if (tick_ms - controls_handler.last_tick_ms_can_send >= can_primary_cycle_time_controlmaps) {
        controls_handler.last_tick_ms_can_send = tick_ms;

        union CanPrimaryMessage message = { 0 };
        message.controlmaps = (struct CanPrimaryControlmaps){
            .power = controls_api_get_control_level(CONTROLS_LEVEL_POWER),
            .regen = controls_api_get_control_level(CONTROLS_LEVEL_REGEN),
            .torque_vectoring = controls_api_get_control_level(CONTROLS_LEVEL_TORQUE_VECTORING),
            .slip = controls_api_get_slip_control(),
        };
        struct CanCommunicationFrame frame;

        if (can_primary_api_serialize_from_id(CAN_PRIMARY_MESSAGE_FRAME_ID_CONTROLMAPS, &message, frame.data) != -1) {
            frame.id = CAN_PRIMARY_MESSAGE_FRAME_ID_CONTROLMAPS;
            frame.length = can_primary_byte_size_controlmaps;
            EAGLETRT_API_UNUSED(can_communication_api_add_to_tx(CAN_COMMUNICATION_NETWORK_PRIMARY, &frame));
        }
    }

    return CONTROLS_RC_OK;
}

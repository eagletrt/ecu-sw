/*!
 * \file controls.h
 * \date 2026-10-27
 * \authors Thomas Moretti [majorfrost173@gmail.com]
 *
 * \brief Type definitions of the controls module.
 */

#ifndef CONTROLS_H
#define CONTROLS_H

#include <stdint.h>
#include <stddef.h>

#include "ephorus.h"
#include "ecu-common.h"

/*!
 * \brief Callback used by the controls module to send data
 *
 * \param[in] network The SPI network to select
 * \param[in] data A pointer to the buffer containing the data to send
 * \param[in] size The length of \p data in bytes
 */
typedef void (*controls_send_callback)(enum SpiNetwork network, const uint8_t *const data, const size_t size);

/*!
 * \brief Callback used by the controls module to send data and receive a response
 *
 * \param[in] network The SPI network to select
 * \param[in] data A pointer to the buffer containing the data to send
 * \param[out] out A pointer to the buffer where the received data is stored
 * \param[in] size The length of \p data in bytes
 * \param[in] out_size The number of bytes that should be received, \p out must be able to hold at least this many bytes
 */
typedef void (*controls_send_receive_callback)(enum SpiNetwork network,
                                               const uint8_t *const data,
                                               uint8_t *const out,
                                               const size_t size,
                                               const size_t out_size);

/*!
 * \brief The possible return codes of the controls module functions
 */
enum ControlsReturnCode {
    CONTROLS_RC_OK,           /*!< The operation completed successfully */
    CONTROLS_RC_NULL_POINTER, /*!< A required pointer argument was NULL */
    CONTROLS_RC_ERROR,        /*!< The operation failed, for example because an argument was out of range */
};

/*!
 * \brief The name of the individual tunable controls
 */
enum ControlsLevel : uint8_t {
    CONTROLS_LEVEL_POWER,            /*!< The level of the power control set from the steering wheel (0..=10) */
    CONTROLS_LEVEL_REGEN,            /*!< The level of the regenerative braking set from the steering wheel (0..=10) */
    CONTROLS_LEVEL_TORQUE_VECTORING, /*!< The level of the torque vectoring set from the steering wheel (0..=10) */
    CONTROLS_LEVEL_COUNT,
};

/*!
 * \brief The status of the controls
 */
enum ControlsStatus : uint8_t {
    CONTROLS_STATUS_OK,    /*!< The controls are usable */
    CONTROLS_STATUS_ERROR, /*!< The controls are in an error state and shouldn't be used */
    CONTROLS_STATUS_COUNT,
};

/*!
 * \brief The handler of the module
 */
struct ControlsHandler {
    float level[CONTROLS_LEVEL_COUNT];              /*!< The level of the tunable controls */
    bool slip_toggled;                              /*!< The status of the slip control (on/off) */
    float requested_torque_nm[EPHORUS_WHEEL_COUNT]; /*!< Raw torque requested from the controls */
    enum ControlsStatus status;                     /*!< The status of the controls */
    uint32_t last_tick_ms_can_send;                 /*!< The last tick in milliseconds when the control levels were sent */
    controls_send_callback send;                    /*!< Callback to send commands for controls */
    controls_send_receive_callback send_receive;    /*!< Callback to send and receive commands for controls */
};

#endif // CONTROLS_H

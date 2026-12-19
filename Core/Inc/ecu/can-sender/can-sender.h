/*!
 * \file can-sender.h
 * \date 2026-12-12
 * \authors Thomas Moretti [majorfrost173@gmail.com]
 *
 * \brief Types used by the CAN sender module.
 */

#ifndef CAN_SENDER_H
#define CAN_SENDER_H

#include "can-communication.h"
#include "can-primary.h"
#include "can-secondary.h"
#include "can-inverters.h"

/*!
 * \brief Identifiers of the messages that the CAN sender can build.
 */
enum CanSenderMessageId : uint8_t {
    CAN_SENDER_MESSAGE_ECU_FSM,                 /*!< State of the ECU finite state machine */
    CAN_SENDER_MESSAGE_ECU_VERSION,             /*!< ECU firmware version */
    CAN_SENDER_MESSAGE_ECU_VERSION_INFO,        /*!< ECU firmware build information */
    CAN_SENDER_MESSAGE_ECU_LIBCAN_VERSION,      /*!< Version of the CAN library used by the ECU */
    CAN_SENDER_MESSAGE_ECU_LIBCAN_VERSION_INFO, /*!< Build information of the CAN library used by the ECU */
    CAN_SENDER_MESSAGE_MOTOR_TEMPERATURE,       /*!< Motor temperatures */
    CAN_SENDER_MESSAGE_INVERTER_TEMPERATURE,    /*!< Inverter temperatures */
    CAN_SENDER_MESSAGE_BMS_SET,                 /*!< Tractive system state requested to the BMS */
    CAN_SENDER_MESSAGE_SHUTDOWN_ECU,            /*!< Shutdown circuit voltages before and after the ECU */
    CAN_SENDER_MESSAGE_INVERTER_TELEMETRY,      /*!< Inverter telemetry */
    CAN_SENDER_MESSAGE_ECU_TORQUE_REQUESTED,    /*!< The torque requested from the ECU */
    CAN_SENDER_MESSAGE_MOTOR_TORQUE_READINGS,   /*!< The torque read from the inverters */
    CAN_SENDER_MESSAGE_MOTOR_SPEED,             /*!< The speed read from the inverters */
    CAN_SENDER_MESSAGE_COUNT,                   /*!< Number of message identifiers, not a valid message */
};

/*!
 * \brief Return codes of the CAN sender functions.
 */
enum CanSenderReturnCode {
    CAN_SENDER_RC_OK,              /*!< Operation completed successfully */
    CAN_SENDER_RC_NULL_POINTER,    /*!< A required pointer is NULL */
    CAN_SENDER_RC_INVALID_NETWORK, /*!< The CAN network is not supported */
    CAN_SENDER_RC_INVALID_MESSAGE, /*!< The message identifier is not supported */
    CAN_SENDER_RC_ERROR,           /*!< Generic error */
};

/*!
 * \brief Message to be sent on the primary CAN network.
 */
struct CanSenderPrimaryMessage {
    enum CanPrimaryMessageFrameId id; /*!< CAN frame identifier */
    union CanPrimaryMessage payload;  /*!< Payload of the message */
};

/*!
 * \brief Message to be sent on the secondary CAN network.
 */
struct CanSenderSecondaryMessage {
    enum CanSecondaryMessageFrameId id; /*!< CAN frame identifier */
    union CanSecondaryMessage payload;  /*!< Payload of the message */
};

/*!
 * \brief Message to be sent on the inverters CAN network.
 */
struct CanSenderInvertersMessage {
    enum CanInvertersMessageFrameId id; /*!< CAN frame identifier */
    union CanInvertersMessage payload;  /*!< Payload of the message */
};

/*!
 * \brief Generic message for any of the CAN networks.
 *
 * \details The network field selects which member of the message union is valid.
 */
struct CanSenderMessage {
    union {
        struct CanSenderPrimaryMessage primary;     /*!< Valid for the primary network */
        struct CanSenderSecondaryMessage secondary; /*!< Valid for the secondary network */
        struct CanSenderInvertersMessage inverters; /*!< Valid for the inverters network */
    }; /*!< Network specific message */
    enum CanCommunicationNetwork network; /*!< CAN network of the message */
};

/*!
 * \brief Internal state of the CAN sender module.
 */
struct CanSenderHandler {
    uint32_t build_time; /*!< Firmware build time as a Unix timestamp in seconds, 0 if unavailable */
};

#endif // CAN_SENDER_H

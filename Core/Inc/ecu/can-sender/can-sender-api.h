/*!
 * \file can-sender-api.h
 * \brief Public API of the CAN sender module, which builds the messages sent by the ECU.
 */

#ifndef CAN_SENDER_API_H
#define CAN_SENDER_API_H

#include "can-sender.h"

/*!
 * \brief Initialize the CAN sender module.
 *
 * \details Clears the internal state and computes the firmware build timestamp.
 *
 * \retval CAN_SENDER_RC_OK The module has been initialized.
 */
enum CanSenderReturnCode can_sender_api_init(void);

/*!
 * \brief Fill the payload of a CAN message with the current data.
 *
 * \details Before the call, the caller must set the network field of the message
 * and the frame identifier matching message_id. Both are preserved, while the rest
 * of the network specific message is cleared before being filled.
 * The frame identifier is not derived from message_id.
 *
 * \note Only the primary network is currently supported. The motor and inverter
 * temperature messages are not implemented yet and their payload is left zeroed.
 *
 * \param[in] message_id Identifier of the message to build.
 * \param[in, out] message Message to fill.
 *
 * \retval CAN_SENDER_RC_OK The message has been built.
 * \retval CAN_SENDER_RC_NULL_POINTER message is NULL.
 * \retval CAN_SENDER_RC_INVALID_NETWORK The network of the message is not supported.
 * \retval CAN_SENDER_RC_INVALID_MESSAGE message_id is not supported.
 */
enum CanSenderReturnCode can_sender_api_get_message(enum CanSenderMessageId message_id, struct CanSenderMessage *message);

#endif // CAN_SENDER_API_H

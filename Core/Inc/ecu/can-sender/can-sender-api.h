/*!
 * \file can-sender-api.h
 * \date 2026-12-12
 * \authors Thomas Moretti [majorfrost173@gmail.com]
 *
 * \brief Public API of the CAN sender module, which builds and sends the messages of the ECU.
 */

#ifndef CAN_SENDER_API_H
#define CAN_SENDER_API_H

#include "can-sender.h"

/*!
 * \brief Build a message, filling its payload with the current data.
 *
 * \details The payload is stored in the module and cleared before being filled.
 *     The network and frame identifier come from the message table.
 *
 * \param[in] message_id Identifier of the message to build.
 *
 * \retval CAN_SENDER_RC_OK The message has been built.
 * \retval CAN_SENDER_RC_INVALID_MESSAGE message_id is out of range.
 * \retval CAN_SENDER_RC_NULL_POINTER The message has no builder.
 * \retval CAN_SENDER_RC_INVALID_NETWORK The network of the message is not supported.
 * \return Any other code returned by the builder.
 */
enum CanSenderReturnCode can_sender_api_build_message(enum CanSenderMessageId message_id);

/*!
 * \brief Serialize the last built payload of a message and queue it on its network.
 *
 * \details The payload is not rebuilt: call can_sender_api_build_message first.
 *
 * \param[in] message_id Identifier of the message to send.
 *
 * \retval CAN_SENDER_RC_OK The frame has been queued.
 * \retval CAN_SENDER_RC_INVALID_MESSAGE message_id is out of range.
 * \retval CAN_SENDER_RC_INVALID_NETWORK The network of the message is not supported.
 * \retval CAN_SENDER_RC_ERROR The payload cannot be serialized or the frame cannot be queued.
 */
enum CanSenderReturnCode can_sender_api_send_message(enum CanSenderMessageId message_id);

#endif // CAN_SENDER_API_H

/*!
 * \file can-sender-tasks.h
 * \date 2026-12-12
 * \authors Thomas Moretti [majorfrost173@gmail.com]
 *
 * \brief Types used by the CAN sender tasks module.
 */

#ifndef CAN_SENDER_TASKS_H
#define CAN_SENDER_TASKS_H

#include "tasks.h"
#include "can-sender.h"

/*!
 * \brief Callback returning the current tick, expected in milliseconds.
 *
 * \return The current tick.
 */
typedef uint32_t (*can_sender_tasks_get_tick_callback)(void);

/*!
 * \brief Callback filling the payload of a CAN message.
 *
 * \param[in] message_id Identifier of the message to build.
 * \param[in, out] message Message with network and frame identifier already set.
 *
 * \return CAN_SENDER_RC_OK if the message can be sent, an error code otherwise.
 */
typedef enum CanSenderReturnCode (*can_sender_get_message_callback)(enum CanSenderMessageId message_id, struct CanSenderMessage *message);

/*!
 * \brief Return codes of the CAN sender tasks functions.
 */
enum CanSenderTasksReturnCode {
    CAN_SENDER_TASKS_RC_OK,             /*!< Operation completed successfully */
    CAN_SENDER_TASKS_RC_NULL_POINTER,   /*!< A required pointer is NULL */
    CAN_SENDER_TASKS_RC_INVALID_PERIOD, /*!< A task has a period of zero */
    CAN_SENDER_TASKS_RC_ERROR,          /*!< The underlying tasks module failed */
};

/*!
 * \brief Priority of a CAN sender task, used to silence groups of tasks.
 */
enum CanSenderTasksPriority {
    CAN_SENDER_TASKS_PRIORITY_LOW,  /*!< Low priority */
    CAN_SENDER_TASKS_PRIORITY_HIGH, /*!< High priority */
};

/*!
 * \brief Settings of a periodic CAN sender task.
 */
struct CanSenderTask {
    enum CanSenderTasksPriority priority; /*!< Priority of the task */
    uint16_t period_ms;                   /*!< Sending period in milliseconds */
};

/*!
 * \brief Configuration of the CAN sender tasks module.
 */
struct CanSenderTasksConfig {
    can_sender_tasks_get_tick_callback get_tick; /*!< Returns the current tick */
    can_sender_get_message_callback get_message; /*!< Fills the message to send */
};

/*!
 * \brief Internal state of the CAN sender tasks module.
 */
struct CanSenderTasksHandler {
    struct CanSenderTasksConfig *config; /*!< Configuration, owned by the caller */
    struct TasksHandler tasks_handler;   /*!< Scheduler of the sender tasks */
    struct CanSenderMessage *messages;   /*!< Message templates, indexed by CanSenderMessageId */
};

#endif // CAN_SENDER_TASKS_H

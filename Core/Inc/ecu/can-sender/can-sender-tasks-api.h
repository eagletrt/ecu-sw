/*!
 * \file can-sender-tasks-api.h
 * \date 2026-12-12
 * \authors Thomas Moretti [majorfrost173@gmail.com]
 *
 * \brief Public API of the CAN sender tasks module, which sends CAN messages periodically.
 */

#ifndef CAN_SENDER_TASKS_API_H
#define CAN_SENDER_TASKS_API_H

#include "can-sender-tasks.h"

/*!
 * \brief Initialize the module and schedule one task for each message.
 *
 * \note The configuration is not copied, it must remain valid while the module is in use.
 *
 * \param[in] config Module configuration, both callbacks must be set.
 *
 * \retval CAN_SENDER_TASKS_RC_OK The module has been initialized.
 * \retval CAN_SENDER_TASKS_RC_NULL_POINTER config, the get_tick callback or the get_message callback is NULL.
 * \retval CAN_SENDER_TASKS_RC_INVALID_PERIOD A task has a period of zero.
 * \retval CAN_SENDER_TASKS_RC_ERROR The tasks module could not be initialized.
 */
enum CanSenderTasksReturnCode can_sender_tasks_api_init(struct CanSenderTasksConfig *config);

/*!
 * \brief Run the scheduler, sending the messages that are due.
 *
 * \pre The module has been initialized successfully.
 *
 * \retval CAN_SENDER_TASKS_RC_OK The routine completed successfully.
 * \retval CAN_SENDER_TASKS_RC_ERROR The tasks module reported an error.
 */
enum CanSenderTasksReturnCode can_sender_tasks_api_routine(void);

/*!
 * \brief Disable or enable all the tasks with a given priority.
 *
 * \details All matching tasks are processed even if one of them fails.
 * Network and priority silencing share the same enabled state, so the last call wins.
 *
 * \pre The module has been initialized successfully.
 *
 * \param[in] priority Priority of the tasks to change.
 * \param[in] silence True to disable the tasks, false to enable them.
 *
 * \retval CAN_SENDER_TASKS_RC_OK All matching tasks have been changed.
 * \retval CAN_SENDER_TASKS_RC_ERROR At least one task could not be changed.
 */
enum CanSenderTasksReturnCode can_sender_tasks_api_silence_by_priority(enum CanSenderTasksPriority priority, bool silence);

/*!
 * \brief Disable or enable all the tasks sending on a given network.
 *
 * \details All matching tasks are processed even if one of them fails.
 * Network and priority silencing share the same enabled state, so the last call wins.
 *
 * \pre The module has been initialized successfully.
 *
 * \param[in] network Network of the tasks to change.
 * \param[in] silence True to disable the tasks, false to enable them.
 *
 * \retval CAN_SENDER_TASKS_RC_OK All matching tasks have been changed.
 * \retval CAN_SENDER_TASKS_RC_NULL_POINTER The module has not been initialized.
 * \retval CAN_SENDER_TASKS_RC_ERROR At least one task could not be changed.
 */
enum CanSenderTasksReturnCode can_sender_tasks_api_silence_by_network(enum CanCommunicationNetwork network, bool silence);

#endif // CAN_SENDER_TASKS_API_H

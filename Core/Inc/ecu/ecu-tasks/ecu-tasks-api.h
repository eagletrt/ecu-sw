/*!
 * \file ecu-tasks-api.h
 * \date 2026-12-12
 * \authors Thomas Moretti [majorfrost173@gmail.com]
 *
 * \brief Public API of the ECU tasks module, which runs the periodic ECU tasks.
 */

#ifndef ECU_TASKS_API_H
#define ECU_TASKS_API_H

#include "ecu-tasks.h"

/*!
 * \brief Initialize the module and schedule the ECU tasks.
 *
 * \note The configuration is not copied, it must remain valid while the module is in use.
 *
 * \param[in] config Module configuration, the get_tick callback must be set.
 *
 * \retval ECU_TASKS_RC_OK The module has been initialized.
 * \retval ECU_TASKS_RC_NULL_POINTER config or the get_tick callback is NULL.
 * \retval ECU_TASKS_RC_ERROR The tasks module could not be initialized.
 */
enum EcuTasksReturnCode ecu_tasks_api_init(struct EcuTasksConfig *config);

/*!
 * \brief Run the scheduler, executing the tasks that are due.
 *
 * \pre The module has been initialized successfully.
 *
 * \retval ECU_TASKS_RC_OK The routine completed successfully.
 * \retval ECU_TASKS_RC_ERROR The tasks module reported an error.
 */
enum EcuTasksReturnCode ecu_tasks_api_routine(void);

#endif // ECU_TASKS_API_H

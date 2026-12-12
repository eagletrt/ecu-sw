#ifndef ECU_TASKS_API_H
#define ECU_TASKS_API_H

#include "ecu-tasks.h"

enum EcuTasksReturnCode ecu_tasks_api_init(struct EcuTasksConfig *config);

enum EcuTasksReturnCode ecu_tasks_api_routine(void);

#endif // ECU_TASKS_API_H

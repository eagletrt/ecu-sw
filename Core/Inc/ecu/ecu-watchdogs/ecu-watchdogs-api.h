#ifndef ECU_WATCHDOGS_API_H
#define ECU_WATCHDOGS_API_H

#include "ecu-watchdogs.h"
#include "watchdogs.h"

enum EcuWatchdogsReturnCode ecu_watchdogs_api_init(ecu_watchdogs_get_tick_callback get_tick);

enum EcuWatchdogsReturnCode ecu_watchdogs_api_routine(void);

enum EcuWatchdogsReturnCode ecu_watchdogs_api_init_watchdog(struct Watchdog *watchdog,
                                                            uint32_t timeout,
                                                            watchdog_timeout_callback callback,
                                                            void *context);

enum EcuWatchdogsReturnCode ecu_watchdogs_api_start(struct Watchdog *watchdog);

enum EcuWatchdogsReturnCode ecu_watchdogs_api_stop(struct Watchdog *watchdog);

enum EcuWatchdogsReturnCode ecu_watchdogs_api_restart(struct Watchdog *watchdog);

enum EcuWatchdogsReturnCode ecu_watchdogs_api_reset(struct Watchdog *watchdog);

enum EcuWatchdogsReturnCode ecu_watchdogs_api_pet(struct Watchdog *watchdog);

enum EcuWatchdogsReturnCode ecu_watchdogs_api_feed(struct Watchdog *watchdog);

bool ecu_watchdogs_api_is_running(struct Watchdog *watchdog);

bool ecu_watchdogs_api_is_timed_out(struct Watchdog *watchdog);

#endif // ECU_WATCHDOGS_API_H

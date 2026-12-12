#include "ecu-watchdogs-api.h"
#include "watchdogs-api.h"

EAGLETRT_STATIC struct WatchdogHandler ecu_watchdogs_handler;

EAGLETRT_STATIC enum EcuWatchdogsReturnCode prv_ecu_watchdogs_check_return_code(const enum WatchdogReturnCode return_code) {
    switch (return_code) {
        case WATCHDOG_RC_OK:
        case WATCHDOG_RC_BUSY:
        case WATCHDOG_RC_NOT_RUNNING:
        case WATCHDOG_RC_TIMED_OUT:
            return ECU_WATCHDOGS_RC_OK;

        case WATCHDOG_RC_NULL_POINTER:
            return ECU_WATCHDOGS_RC_NULL_POINTER;
        case WATCHDOG_RC_UNINITIALIZED:
        case WATCHDOG_RC_TEMPORAL_DISCONTINUITY:
        case WATCHDOG_RC_ERROR:
        default:
            return ECU_WATCHDOGS_RC_ERROR;
    }
}

enum EcuWatchdogsReturnCode ecu_watchdogs_api_init(ecu_watchdogs_get_tick_callback get_tick) {
    return prv_ecu_watchdogs_check_return_code(
        watchdogs_api_init_pool(&ecu_watchdogs_handler, get_tick));
}

enum EcuWatchdogsReturnCode ecu_watchdogs_api_routine(void) {
    return prv_ecu_watchdogs_check_return_code(
        watchdogs_api_routine(&ecu_watchdogs_handler));
}

enum EcuWatchdogsReturnCode ecu_watchdogs_api_init_watchdog(struct Watchdog *watchdog,
                                                            uint32_t timeout,
                                                            watchdog_timeout_callback callback,
                                                            void *context) {
    return prv_ecu_watchdogs_check_return_code(watchdogs_api_init_watchdog(watchdog, timeout, callback, context));
}

enum EcuWatchdogsReturnCode ecu_watchdogs_api_start(struct Watchdog *watchdog) {
    return prv_ecu_watchdogs_check_return_code(
        watchdogs_api_watchdog_start(&ecu_watchdogs_handler, watchdog));
}

enum EcuWatchdogsReturnCode ecu_watchdogs_api_stop(struct Watchdog *watchdog) {
    return prv_ecu_watchdogs_check_return_code(
        watchdogs_api_watchdog_stop(&ecu_watchdogs_handler, watchdog));
}

enum EcuWatchdogsReturnCode ecu_watchdogs_api_restart(struct Watchdog *watchdog) {
    return prv_ecu_watchdogs_check_return_code(
        watchdogs_api_watchdog_restart(&ecu_watchdogs_handler, watchdog));
}

enum EcuWatchdogsReturnCode ecu_watchdogs_api_reset(struct Watchdog *watchdog) {
    return prv_ecu_watchdogs_check_return_code(
        watchdogs_api_watchdog_reset(&ecu_watchdogs_handler, watchdog));
}

enum EcuWatchdogsReturnCode ecu_watchdogs_api_pet(struct Watchdog *watchdog) {
    return prv_ecu_watchdogs_check_return_code(
        watchdogs_api_watchdog_pet(&ecu_watchdogs_handler, watchdog));
}

enum EcuWatchdogsReturnCode ecu_watchdogs_api_feed(struct Watchdog *watchdog) {
    return prv_ecu_watchdogs_check_return_code(
        watchdogs_api_watchdog_feed(&ecu_watchdogs_handler, watchdog));
}

bool ecu_watchdogs_api_is_running(struct Watchdog *watchdog) {
    return watchdogs_api_watchdog_is_running(watchdog);
}

bool ecu_watchdogs_api_is_timed_out(struct Watchdog *watchdog) {
    return watchdogs_api_watchdog_is_timed_out(watchdog);
}

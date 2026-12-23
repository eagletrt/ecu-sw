#include <string.h>

#include "tsac-api.h"
#include "ecu-watchdogs-api.h"

EAGLETRT_STATIC struct TsacHandler tsac_handler;

EAGLETRT_STATIC void prv_tsac_on_tsac_timeout(void *context) {
    EAGLETRT_API_UNUSED(context);
}

enum TsacReturnCode tsac_api_init(void) {
    memset(&tsac_handler, 0, sizeof(struct TsacHandler));

    tsac_handler.voltage_higher_than_60v = false;
    tsac_handler.ts_state_to_require = CAN_PRIMARY_BMS_SET_STATUS_OFF;

    if (ecu_watchdogs_api_init_watchdog(&tsac_handler.watchdog,
                                        tsac_timeout_ms,
                                        prv_tsac_on_tsac_timeout,
                                        NULL) != ECU_WATCHDOGS_RC_OK) {
        return TSAC_RC_ERROR;
    }

    if (ecu_watchdogs_api_start(&tsac_handler.watchdog) != ECU_WATCHDOGS_RC_OK) {
        return TSAC_RC_ERROR;
    }

    return TSAC_RC_OK;
}

enum TsacReturnCode tsac_api_set_voltage_higher_than_60v(bool is_higher) {
    tsac_handler.voltage_higher_than_60v = is_higher;

    return TSAC_RC_OK;
}

bool tsac_api_get_voltage_higher_than_60v(void) {
    return tsac_handler.voltage_higher_than_60v;
}

enum TsacReturnCode tsac_api_set_ts_state_to_require(enum CanPrimaryBmsSetStatus state) {
    constexpr enum CanPrimaryBmsSetStatus can_primary_bms_set_status_count = CAN_PRIMARY_BMS_SET_STATUS_KEEP + 1;

    if (state >= can_primary_bms_set_status_count) {
        return TSAC_RC_ERROR; // Invalid status
    }

    tsac_handler.ts_state_to_require = state;

    return TSAC_RC_OK;
}

enum CanPrimaryBmsSetStatus tsac_api_get_ts_state_to_require(void) {
    return tsac_handler.ts_state_to_require;
}

enum TsacReturnCode tsac_api_set_tsac_status(enum CanPrimaryTsacMainboardStatus status) {
    if (status >= CAN_PRIMARY_TSAC_MAINBOARD_STATUS_FATAL + 1) {
        return TSAC_RC_ERROR; // Invalid status, do not update
    }

    ecu_watchdogs_api_feed(&tsac_handler.watchdog);

    tsac_handler.tsac_status = status;

    return TSAC_RC_OK;
}

enum CanPrimaryTsacMainboardStatus tsac_api_get_tsac_status(void) {
    return tsac_handler.tsac_status;
}

bool tsac_api_is_tsac_status_timeout(void) {
    return ecu_watchdogs_api_is_timed_out(&tsac_handler.watchdog);
}

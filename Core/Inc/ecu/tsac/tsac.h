#ifndef TSAC_H
#define TSAC_H

#include "can-primary.h"
#include "watchdogs.h"

enum TsacReturnCode {
    TSAC_RC_OK,           /*!< Operation completed successfully. */
    TSAC_RC_ERROR,        /*!< A generic or internal system error occurred. */
    TSAC_RC_NULL_POINTER, /*!< A null pointer was passed to an API function. */
};

/*!< Timeout duration for TSAC status messages in milliseconds. */
constexpr uint32_t tsac_timeout_ms = can_primary_cycle_time_tsacstatus * 3U;

struct TsacHandler {
    /*!
     * \brief Tractive system safety voltage threshold flag.
     * \details Evaluates to true if the DC link or Accumulator voltage exceeds
     * the mandatory safety-critical 60V threshold. Used as a permissive block.
     */
    bool voltage_higher_than_60v;

    /*!
     * \brief Tractive system state to be requested to TSAC.
     * \details Set to true when the FSM requires the tractive system to be enabled.
     */
    enum CanPrimaryBmsSetStatus ts_state_to_require;

    /*!
     * \brief Current status of the TSAC mainboard.
     */
    enum CanPrimaryTsacMainboardStatus tsac_status;

    struct Watchdog watchdog; /*!< TSAC status watchdog */
};

#endif // TSAC_H

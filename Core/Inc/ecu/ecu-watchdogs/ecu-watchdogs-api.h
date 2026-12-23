/*!
 * \file ecu-watchdogs-api.h
 * \date 2026-12-12
 * \authors Thomas Moretti [majorfrost173@gmail.com]
 *
 * \brief Public API of the ECU watchdogs module, a wrapper of the watchdogs library sharing one pool for the whole ECU.
 */

#ifndef ECU_WATCHDOGS_API_H
#define ECU_WATCHDOGS_API_H

#include "ecu-watchdogs.h"
#include "watchdogs.h"

/*!
 * \brief Initialize the shared pool of ECU watchdogs.
 *
 * \param[in] get_tick Callback returning the current tick.
 *
 * \retval ECU_WATCHDOGS_RC_OK Success. Also returned when the watchdog was busy, not running or timed out.
 * \retval ECU_WATCHDOGS_RC_NULL_POINTER A required pointer is NULL.
 * \retval ECU_WATCHDOGS_RC_ERROR The watchdog is uninitialized, the tick went backwards or the library failed.
 */
enum EcuWatchdogsReturnCode ecu_watchdogs_api_init(ecu_watchdogs_get_tick_callback get_tick);

/*!
 * \brief Check the running watchdogs and call the callback of those that timed out.
 *
 * \pre The module has been initialized successfully.
 *
 * \retval ECU_WATCHDOGS_RC_OK Success. Also returned when the watchdog was busy, not running or timed out.
 * \retval ECU_WATCHDOGS_RC_NULL_POINTER A required pointer is NULL.
 * \retval ECU_WATCHDOGS_RC_ERROR The watchdog is uninitialized, the tick went backwards or the library failed.
 */
enum EcuWatchdogsReturnCode ecu_watchdogs_api_routine(void);

/*!
 * \brief Initialize a watchdog. It is left not running.
 *
 * \param[out] watchdog The watchdog to initialize.
 * \param[in] timeout Timeout in milliseconds.
 * \param[in] callback Called when the watchdog times out.
 * \param[in] context Passed to the callback.
 *
 * \retval ECU_WATCHDOGS_RC_OK Success. Also returned when the watchdog was busy, not running or timed out.
 * \retval ECU_WATCHDOGS_RC_NULL_POINTER A required pointer is NULL.
 * \retval ECU_WATCHDOGS_RC_ERROR The watchdog is uninitialized, the tick went backwards or the library failed.
 */
enum EcuWatchdogsReturnCode ecu_watchdogs_api_init_watchdog(struct Watchdog *watchdog,
                                                            uint32_t timeout,
                                                            watchdog_timeout_callback callback,
                                                            void *context);

/*!
 * \brief Start a watchdog that is not running.
 *
 * \details Does nothing if the watchdog is running or timed out.
 *
 * \param[in, out] watchdog The watchdog.
 *
 * \retval ECU_WATCHDOGS_RC_OK Success. Also returned when the watchdog was busy, not running or timed out.
 * \retval ECU_WATCHDOGS_RC_NULL_POINTER A required pointer is NULL.
 * \retval ECU_WATCHDOGS_RC_ERROR The watchdog is uninitialized, the tick went backwards or the library failed.
 */
enum EcuWatchdogsReturnCode ecu_watchdogs_api_start(struct Watchdog *watchdog);

/*!
 * \brief Stop a running watchdog.
 *
 * \details Does nothing if the watchdog is not running or timed out: use \ref ecu_watchdogs_api_reset to clear a timed out watchdog.
 *
 * \param[in, out] watchdog The watchdog.
 *
 * \retval ECU_WATCHDOGS_RC_OK Success. Also returned when the watchdog was busy, not running or timed out.
 * \retval ECU_WATCHDOGS_RC_NULL_POINTER A required pointer is NULL.
 * \retval ECU_WATCHDOGS_RC_ERROR The watchdog is uninitialized, the tick went backwards or the library failed.
 */
enum EcuWatchdogsReturnCode ecu_watchdogs_api_stop(struct Watchdog *watchdog);

/*!
 * \brief Start a watchdog from now, whatever its state.
 *
 * \param[in, out] watchdog The watchdog.
 *
 * \retval ECU_WATCHDOGS_RC_OK Success. Also returned when the watchdog was busy, not running or timed out.
 * \retval ECU_WATCHDOGS_RC_NULL_POINTER A required pointer is NULL.
 * \retval ECU_WATCHDOGS_RC_ERROR The watchdog is uninitialized, the tick went backwards or the library failed.
 */
enum EcuWatchdogsReturnCode ecu_watchdogs_api_restart(struct Watchdog *watchdog);

/*!
 * \brief Bring a watchdog back to not running, whatever its state.
 *
 * \param[in, out] watchdog The watchdog.
 *
 * \retval ECU_WATCHDOGS_RC_OK Success. Also returned when the watchdog was busy, not running or timed out.
 * \retval ECU_WATCHDOGS_RC_NULL_POINTER A required pointer is NULL.
 * \retval ECU_WATCHDOGS_RC_ERROR The watchdog is uninitialized, the tick went backwards or the library failed.
 */
enum EcuWatchdogsReturnCode ecu_watchdogs_api_reset(struct Watchdog *watchdog);

/*!
 * \brief Replenish the time of a running watchdog.
 *
 * \details Does nothing if the watchdog is not running or timed out.
 *
 * \param[in, out] watchdog The watchdog.
 *
 * \retval ECU_WATCHDOGS_RC_OK Success. Also returned when the watchdog was busy, not running or timed out.
 * \retval ECU_WATCHDOGS_RC_NULL_POINTER A required pointer is NULL.
 * \retval ECU_WATCHDOGS_RC_ERROR The watchdog is uninitialized, the tick went backwards or the library failed.
 */
enum EcuWatchdogsReturnCode ecu_watchdogs_api_pet(struct Watchdog *watchdog);

/*!
 * \brief Signal liveness: pet a running watchdog, restart a timed out one, leave a stopped one stopped.
 *
 * \param[in, out] watchdog The watchdog.
 *
 * \retval ECU_WATCHDOGS_RC_OK Success. Also returned when the watchdog was busy, not running or timed out.
 * \retval ECU_WATCHDOGS_RC_NULL_POINTER A required pointer is NULL.
 * \retval ECU_WATCHDOGS_RC_ERROR The watchdog is uninitialized, the tick went backwards or the library failed.
 */
enum EcuWatchdogsReturnCode ecu_watchdogs_api_feed(struct Watchdog *watchdog);

/*!
 * \brief Check if a watchdog is running.
 *
 * \param[in] watchdog The watchdog.
 *
 * \return true if the watchdog is running, false otherwise.
 */
bool ecu_watchdogs_api_is_running(struct Watchdog *watchdog);

/*!
 * \brief Check if a watchdog has timed out.
 *
 * \details A watchdog stays timed out until it is reset or restarted.
 *
 * \param[in] watchdog The watchdog.
 *
 * \return true if the watchdog has timed out, false otherwise.
 */
bool ecu_watchdogs_api_is_timed_out(struct Watchdog *watchdog);

#endif // ECU_WATCHDOGS_API_H

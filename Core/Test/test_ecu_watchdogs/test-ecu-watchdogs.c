/*!
 * \file test-ecu-watchdogs.c
 * \author Thomas Moretti
 * \date 2026-12-19
 *
 * \brief Unit tests using FFF for testing the ECU watchdogs module.
 * \details Checks the return code mapping and the behaviour of each call in every watchdog
 *     state (stopped, running, timed out), on the real library with a fake tick.
 */

#include "unity.h"
#include "fff.h"
#include "ecu-watchdogs-api.h"
#include "watchdogs-api.h"
#include <string.h>

DEFINE_FFF_GLOBALS;

#define TIMEOUT_MS (100U)

extern enum EcuWatchdogsReturnCode prv_ecu_watchdogs_check_return_code(const enum WatchdogReturnCode return_code);

FAKE_VOID_FUNC(fake_timeout_callback, void *);

static uint32_t test_tick = 0U;
static struct Watchdog watchdog;
static int context_value;

static uint32_t prv_test_get_tick(void) {
    return test_tick;
}

/*!
 * \brief Advances the fake tick and runs the watchdog routine.
 *
 * \param ms Time to advance.
 */
static void prv_test_advance(uint32_t ms) {
    test_tick += ms;
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_OK, ecu_watchdogs_api_routine());
}

/*!
 * \brief Starts the watchdog and lets it time out.
 */
static void prv_test_time_out(void) {
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_OK, ecu_watchdogs_api_start(&watchdog));
    prv_test_advance(TIMEOUT_MS);
    TEST_ASSERT_TRUE(ecu_watchdogs_api_is_timed_out(&watchdog));
}

void setUp(void) {
    RESET_FAKE(fake_timeout_callback);
    FFF_RESET_HISTORY();

    test_tick = 0U;
    memset(&watchdog, 0, sizeof(watchdog));
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_OK, ecu_watchdogs_api_init(prv_test_get_tick));
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_OK, ecu_watchdogs_api_init_watchdog(&watchdog, TIMEOUT_MS, fake_timeout_callback, &context_value));
}

void tearDown(void) {
}

/* Return code mapping */

void test_ecu_watchdogs_return_code_ok_cases(void) {
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_OK, prv_ecu_watchdogs_check_return_code(WATCHDOG_RC_OK));
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_OK, prv_ecu_watchdogs_check_return_code(WATCHDOG_RC_BUSY));
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_OK, prv_ecu_watchdogs_check_return_code(WATCHDOG_RC_NOT_RUNNING));
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_OK, prv_ecu_watchdogs_check_return_code(WATCHDOG_RC_TIMED_OUT));
}

void test_ecu_watchdogs_return_code_null_pointer(void) {
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_NULL_POINTER, prv_ecu_watchdogs_check_return_code(WATCHDOG_RC_NULL_POINTER));
}

void test_ecu_watchdogs_return_code_error_cases(void) {
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_ERROR, prv_ecu_watchdogs_check_return_code(WATCHDOG_RC_UNINITIALIZED));
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_ERROR, prv_ecu_watchdogs_check_return_code(WATCHDOG_RC_TEMPORAL_DISCONTINUITY));
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_ERROR, prv_ecu_watchdogs_check_return_code(WATCHDOG_RC_ERROR));
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_ERROR, prv_ecu_watchdogs_check_return_code((enum WatchdogReturnCode)0xFF));
}

/* Init */

void test_ecu_watchdogs_init_null_get_tick_is_rejected(void) {
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_NULL_POINTER, ecu_watchdogs_api_init(NULL));
}

void test_ecu_watchdogs_init_watchdog_null_arguments_are_rejected(void) {
    struct Watchdog other = { 0 };
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_NULL_POINTER, ecu_watchdogs_api_init_watchdog(NULL, TIMEOUT_MS, fake_timeout_callback, NULL));
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_NULL_POINTER, ecu_watchdogs_api_init_watchdog(&other, TIMEOUT_MS, NULL, NULL));
}

void test_ecu_watchdogs_init_watchdog_zero_timeout_is_an_error(void) {
    struct Watchdog other = { 0 };
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_ERROR, ecu_watchdogs_api_init_watchdog(&other, 0U, fake_timeout_callback, NULL));
}

void test_ecu_watchdogs_init_watchdog_twice_is_an_error(void) {
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_ERROR, ecu_watchdogs_api_init_watchdog(&watchdog, TIMEOUT_MS, fake_timeout_callback, NULL));
}

void test_ecu_watchdogs_new_watchdog_is_stopped(void) {
    TEST_ASSERT_FALSE(ecu_watchdogs_api_is_running(&watchdog));
    TEST_ASSERT_FALSE(ecu_watchdogs_api_is_timed_out(&watchdog));
}

void test_ecu_watchdogs_uninitialized_watchdog_is_an_error(void) {
    struct Watchdog other = { 0 };
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_ERROR, ecu_watchdogs_api_start(&other));
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_ERROR, ecu_watchdogs_api_feed(&other));
}

void test_ecu_watchdogs_null_watchdog_is_rejected(void) {
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_NULL_POINTER, ecu_watchdogs_api_start(NULL));
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_NULL_POINTER, ecu_watchdogs_api_stop(NULL));
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_NULL_POINTER, ecu_watchdogs_api_restart(NULL));
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_NULL_POINTER, ecu_watchdogs_api_reset(NULL));
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_NULL_POINTER, ecu_watchdogs_api_pet(NULL));
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_NULL_POINTER, ecu_watchdogs_api_feed(NULL));
    TEST_ASSERT_FALSE(ecu_watchdogs_api_is_running(NULL));
    TEST_ASSERT_FALSE(ecu_watchdogs_api_is_timed_out(NULL));
}

/* Routine */

void test_ecu_watchdogs_routine_with_tick_going_back_is_an_error(void) {
    test_tick = 10U;
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_OK, ecu_watchdogs_api_routine());
    test_tick = 5U;
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_ERROR, ecu_watchdogs_api_routine());
}

/* Timeout */

void test_ecu_watchdogs_start_runs_the_watchdog(void) {
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_OK, ecu_watchdogs_api_start(&watchdog));
    TEST_ASSERT_TRUE(ecu_watchdogs_api_is_running(&watchdog));
}

void test_ecu_watchdogs_does_not_time_out_before_the_timeout(void) {
    ecu_watchdogs_api_start(&watchdog);
    prv_test_advance(TIMEOUT_MS - 1U);
    TEST_ASSERT_TRUE(ecu_watchdogs_api_is_running(&watchdog));
    TEST_ASSERT_EQUAL(0, fake_timeout_callback_fake.call_count);
}

void test_ecu_watchdogs_times_out_at_the_timeout_and_calls_back_once(void) {
    prv_test_time_out();
    TEST_ASSERT_FALSE(ecu_watchdogs_api_is_running(&watchdog));
    TEST_ASSERT_EQUAL(1, fake_timeout_callback_fake.call_count);
    TEST_ASSERT_EQUAL_PTR(&context_value, fake_timeout_callback_fake.arg0_val);

    prv_test_advance(TIMEOUT_MS * 3U);
    TEST_ASSERT_EQUAL(1, fake_timeout_callback_fake.call_count);
}

void test_ecu_watchdogs_stopped_watchdog_never_times_out(void) {
    prv_test_advance(TIMEOUT_MS * 3U);
    TEST_ASSERT_EQUAL(0, fake_timeout_callback_fake.call_count);
}

/* Stopped watchdog */

void test_ecu_watchdogs_stopped_pet_and_feed_do_nothing(void) {
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_OK, ecu_watchdogs_api_pet(&watchdog));
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_OK, ecu_watchdogs_api_feed(&watchdog));
    TEST_ASSERT_FALSE(ecu_watchdogs_api_is_running(&watchdog));
}

void test_ecu_watchdogs_stopped_stop_is_ok(void) {
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_OK, ecu_watchdogs_api_stop(&watchdog));
}

void test_ecu_watchdogs_stopped_restart_starts_it(void) {
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_OK, ecu_watchdogs_api_restart(&watchdog));
    TEST_ASSERT_TRUE(ecu_watchdogs_api_is_running(&watchdog));
}

/* Running watchdog */

void test_ecu_watchdogs_running_start_is_ok_and_keeps_the_deadline(void) {
    ecu_watchdogs_api_start(&watchdog);
    prv_test_advance(TIMEOUT_MS / 2U);
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_OK, ecu_watchdogs_api_start(&watchdog));
    prv_test_advance(TIMEOUT_MS / 2U);
    TEST_ASSERT_TRUE(ecu_watchdogs_api_is_timed_out(&watchdog));
}

void test_ecu_watchdogs_running_pet_pushes_the_deadline(void) {
    ecu_watchdogs_api_start(&watchdog);
    prv_test_advance(TIMEOUT_MS - 1U);
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_OK, ecu_watchdogs_api_pet(&watchdog));
    prv_test_advance(TIMEOUT_MS - 1U);
    TEST_ASSERT_TRUE(ecu_watchdogs_api_is_running(&watchdog));
    prv_test_advance(1U);
    TEST_ASSERT_TRUE(ecu_watchdogs_api_is_timed_out(&watchdog));
}

void test_ecu_watchdogs_running_feed_pushes_the_deadline(void) {
    ecu_watchdogs_api_start(&watchdog);
    prv_test_advance(TIMEOUT_MS - 1U);
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_OK, ecu_watchdogs_api_feed(&watchdog));
    prv_test_advance(TIMEOUT_MS - 1U);
    TEST_ASSERT_TRUE(ecu_watchdogs_api_is_running(&watchdog));
}

void test_ecu_watchdogs_running_stop_prevents_the_timeout(void) {
    ecu_watchdogs_api_start(&watchdog);
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_OK, ecu_watchdogs_api_stop(&watchdog));
    TEST_ASSERT_FALSE(ecu_watchdogs_api_is_running(&watchdog));
    prv_test_advance(TIMEOUT_MS * 2U);
    TEST_ASSERT_EQUAL(0, fake_timeout_callback_fake.call_count);
}

void test_ecu_watchdogs_running_reset_stops_it(void) {
    ecu_watchdogs_api_start(&watchdog);
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_OK, ecu_watchdogs_api_reset(&watchdog));
    TEST_ASSERT_FALSE(ecu_watchdogs_api_is_running(&watchdog));
    prv_test_advance(TIMEOUT_MS * 2U);
    TEST_ASSERT_EQUAL(0, fake_timeout_callback_fake.call_count);
}

void test_ecu_watchdogs_running_restart_pushes_the_deadline(void) {
    ecu_watchdogs_api_start(&watchdog);
    prv_test_advance(TIMEOUT_MS - 1U);
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_OK, ecu_watchdogs_api_restart(&watchdog));
    prv_test_advance(TIMEOUT_MS - 1U);
    TEST_ASSERT_TRUE(ecu_watchdogs_api_is_running(&watchdog));
}

/* Timed-out watchdog */

void test_ecu_watchdogs_timed_out_start_pet_and_stop_do_nothing(void) {
    prv_test_time_out();
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_OK, ecu_watchdogs_api_start(&watchdog));
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_OK, ecu_watchdogs_api_pet(&watchdog));
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_OK, ecu_watchdogs_api_stop(&watchdog));
    TEST_ASSERT_TRUE(ecu_watchdogs_api_is_timed_out(&watchdog));
}

void test_ecu_watchdogs_timed_out_feed_restarts_it(void) {
    prv_test_time_out();
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_OK, ecu_watchdogs_api_feed(&watchdog));
    TEST_ASSERT_TRUE(ecu_watchdogs_api_is_running(&watchdog));
    prv_test_advance(TIMEOUT_MS);
    TEST_ASSERT_EQUAL(2, fake_timeout_callback_fake.call_count);
}

void test_ecu_watchdogs_timed_out_restart_starts_it(void) {
    prv_test_time_out();
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_OK, ecu_watchdogs_api_restart(&watchdog));
    TEST_ASSERT_TRUE(ecu_watchdogs_api_is_running(&watchdog));
}

void test_ecu_watchdogs_timed_out_reset_stops_it(void) {
    prv_test_time_out();
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_OK, ecu_watchdogs_api_reset(&watchdog));
    TEST_ASSERT_FALSE(ecu_watchdogs_api_is_running(&watchdog));
    TEST_ASSERT_FALSE(ecu_watchdogs_api_is_timed_out(&watchdog));

    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_OK, ecu_watchdogs_api_start(&watchdog));
    TEST_ASSERT_TRUE(ecu_watchdogs_api_is_running(&watchdog));
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_ecu_watchdogs_return_code_ok_cases);
    RUN_TEST(test_ecu_watchdogs_return_code_null_pointer);
    RUN_TEST(test_ecu_watchdogs_return_code_error_cases);

    RUN_TEST(test_ecu_watchdogs_init_null_get_tick_is_rejected);
    RUN_TEST(test_ecu_watchdogs_init_watchdog_null_arguments_are_rejected);
    RUN_TEST(test_ecu_watchdogs_init_watchdog_zero_timeout_is_an_error);
    RUN_TEST(test_ecu_watchdogs_init_watchdog_twice_is_an_error);
    RUN_TEST(test_ecu_watchdogs_new_watchdog_is_stopped);
    RUN_TEST(test_ecu_watchdogs_uninitialized_watchdog_is_an_error);
    RUN_TEST(test_ecu_watchdogs_null_watchdog_is_rejected);

    RUN_TEST(test_ecu_watchdogs_routine_with_tick_going_back_is_an_error);

    RUN_TEST(test_ecu_watchdogs_start_runs_the_watchdog);
    RUN_TEST(test_ecu_watchdogs_does_not_time_out_before_the_timeout);
    RUN_TEST(test_ecu_watchdogs_times_out_at_the_timeout_and_calls_back_once);
    RUN_TEST(test_ecu_watchdogs_stopped_watchdog_never_times_out);

    RUN_TEST(test_ecu_watchdogs_stopped_pet_and_feed_do_nothing);
    RUN_TEST(test_ecu_watchdogs_stopped_stop_is_ok);
    RUN_TEST(test_ecu_watchdogs_stopped_restart_starts_it);

    RUN_TEST(test_ecu_watchdogs_running_start_is_ok_and_keeps_the_deadline);
    RUN_TEST(test_ecu_watchdogs_running_pet_pushes_the_deadline);
    RUN_TEST(test_ecu_watchdogs_running_feed_pushes_the_deadline);
    RUN_TEST(test_ecu_watchdogs_running_stop_prevents_the_timeout);
    RUN_TEST(test_ecu_watchdogs_running_reset_stops_it);
    RUN_TEST(test_ecu_watchdogs_running_restart_pushes_the_deadline);

    RUN_TEST(test_ecu_watchdogs_timed_out_start_pet_and_stop_do_nothing);
    RUN_TEST(test_ecu_watchdogs_timed_out_feed_restarts_it);
    RUN_TEST(test_ecu_watchdogs_timed_out_restart_starts_it);
    RUN_TEST(test_ecu_watchdogs_timed_out_reset_stops_it);

    return UNITY_END();
}

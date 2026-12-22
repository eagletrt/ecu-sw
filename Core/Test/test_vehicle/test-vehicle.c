/*!
 * \file test-vehicle.c
 * \author Thomas Moretti
 * \date 2026-12-19
 *
 * \brief Unit tests using FFF for testing the vehicle module.
 * \details Covers the TS ON button state machine (press, hold, release, latch and message
 *     timeout) driven by the real watchdogs on a fake tick, and the PTT callback.
 */

#include "unity.h"
#include "fff.h"
#include "vehicle-api.h"
#include "ecu-watchdogs-api.h"
#include "can-primary.h"
#include <string.h>

DEFINE_FFF_GLOBALS;

#define TRIGGER_TIME_MS (2000U)
#define MESSAGE_TIMEOUT_MS (can_primary_cycle_time_steeringwheelbuttonstatus * 3U)

extern struct VehicleHandler vehicle_handler;

FAKE_VALUE_FUNC(enum VehicleReturnCode, fake_ptt_control, bool);

static uint32_t test_tick = 0U;
static enum VehicleReturnCode init_rc;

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
    ecu_watchdogs_api_routine();
}

/*!
 * \brief Advances time in steps shorter than the message timeout, sending a frame each step.
 *
 * \param ms Total time to advance.
 * \param pressed Button state carried by every frame.
 */
static void prv_test_hold(uint32_t ms, bool pressed) {
    const uint32_t step = can_primary_cycle_time_steeringwheelbuttonstatus;
    for (uint32_t elapsed = 0U; elapsed < ms; elapsed += step) {
        prv_test_advance(step);
        vehicle_api_ts_on_button_handle_press(pressed);
    }
}

void setUp(void) {
    RESET_FAKE(fake_ptt_control);
    FFF_RESET_HISTORY();
    fake_ptt_control_fake.return_val = VEHICLE_RC_OK;

    memset(&vehicle_handler, 0, sizeof(vehicle_handler));
    test_tick = 0U;
    ecu_watchdogs_api_init(prv_test_get_tick);
    init_rc = vehicle_api_init(fake_ptt_control);
}

void tearDown(void) {
}

/* Init */

void test_vehicle_init_null_callback_is_rejected(void) {
    TEST_ASSERT_EQUAL(VEHICLE_RC_NULL_POINTER, vehicle_api_init(NULL));
}

void test_vehicle_init_succeeds(void) {
    TEST_ASSERT_EQUAL(VEHICLE_RC_OK, init_rc);
    TEST_ASSERT_EQUAL(VEHICLE_TS_ON_BUTTON_STATUS_NONE, vehicle_api_ts_on_button_get_status());
}

void test_vehicle_init_starts_message_timeout(void) {
    TEST_ASSERT_TRUE(ecu_watchdogs_api_is_running(&vehicle_handler.ts_on_button_handler.timeout_watchdog));
    TEST_ASSERT_FALSE(ecu_watchdogs_api_is_running(&vehicle_handler.ts_on_button_handler.press_watchdog));
}

/* Press and release */

void test_vehicle_ts_on_button_press_moves_to_pressed(void) {
    TEST_ASSERT_EQUAL(VEHICLE_RC_OK, vehicle_api_ts_on_button_handle_press(true));
    TEST_ASSERT_EQUAL(VEHICLE_TS_ON_BUTTON_STATUS_PRESSED, vehicle_api_ts_on_button_get_status());
    TEST_ASSERT_TRUE(ecu_watchdogs_api_is_running(&vehicle_handler.ts_on_button_handler.press_watchdog));
}

void test_vehicle_ts_on_button_release_from_none_stays_none(void) {
    vehicle_api_ts_on_button_handle_press(false);
    TEST_ASSERT_EQUAL(VEHICLE_TS_ON_BUTTON_STATUS_NONE, vehicle_api_ts_on_button_get_status());
}

void test_vehicle_ts_on_button_release_from_pressed_moves_to_none(void) {
    vehicle_api_ts_on_button_handle_press(true);
    vehicle_api_ts_on_button_handle_press(false);
    TEST_ASSERT_EQUAL(VEHICLE_TS_ON_BUTTON_STATUS_NONE, vehicle_api_ts_on_button_get_status());
    TEST_ASSERT_FALSE(ecu_watchdogs_api_is_running(&vehicle_handler.ts_on_button_handler.press_watchdog));
}

void test_vehicle_ts_on_button_repeated_press_does_not_restart_hold(void) {
    vehicle_api_ts_on_button_handle_press(true);
    prv_test_hold(TRIGGER_TIME_MS - can_primary_cycle_time_steeringwheelbuttonstatus, true);
    TEST_ASSERT_EQUAL(VEHICLE_TS_ON_BUTTON_STATUS_PRESSED, vehicle_api_ts_on_button_get_status());

    prv_test_hold(2U * can_primary_cycle_time_steeringwheelbuttonstatus, true);
    TEST_ASSERT_EQUAL(VEHICLE_TS_ON_BUTTON_STATUS_TRIGGERED, vehicle_api_ts_on_button_get_status());
}

/* Hold timeout */

void test_vehicle_ts_on_button_short_hold_stays_pressed(void) {
    vehicle_api_ts_on_button_handle_press(true);
    prv_test_hold(TRIGGER_TIME_MS / 2U, true);
    TEST_ASSERT_EQUAL(VEHICLE_TS_ON_BUTTON_STATUS_PRESSED, vehicle_api_ts_on_button_get_status());
}

void test_vehicle_ts_on_button_long_hold_moves_to_triggered(void) {
    vehicle_api_ts_on_button_handle_press(true);
    prv_test_hold(TRIGGER_TIME_MS + can_primary_cycle_time_steeringwheelbuttonstatus, true);
    TEST_ASSERT_EQUAL(VEHICLE_TS_ON_BUTTON_STATUS_TRIGGERED, vehicle_api_ts_on_button_get_status());
}

void test_vehicle_ts_on_button_release_from_triggered_moves_to_none(void) {
    vehicle_api_ts_on_button_handle_press(true);
    prv_test_hold(TRIGGER_TIME_MS + can_primary_cycle_time_steeringwheelbuttonstatus, true);
    vehicle_api_ts_on_button_handle_press(false);
    TEST_ASSERT_EQUAL(VEHICLE_TS_ON_BUTTON_STATUS_NONE, vehicle_api_ts_on_button_get_status());
}

void test_vehicle_ts_on_button_hold_after_release_restarts_from_zero(void) {
    vehicle_api_ts_on_button_handle_press(true);
    prv_test_hold(TRIGGER_TIME_MS + can_primary_cycle_time_steeringwheelbuttonstatus, true);
    vehicle_api_ts_on_button_handle_press(false);

    vehicle_api_ts_on_button_handle_press(true);
    prv_test_hold(TRIGGER_TIME_MS / 2U, true);
    TEST_ASSERT_EQUAL(VEHICLE_TS_ON_BUTTON_STATUS_PRESSED, vehicle_api_ts_on_button_get_status());
}

/* Latch */

void test_vehicle_ts_on_button_latch_from_none_does_nothing(void) {
    vehicle_api_ts_on_button_latch();
    TEST_ASSERT_EQUAL(VEHICLE_TS_ON_BUTTON_STATUS_NONE, vehicle_api_ts_on_button_get_status());
}

void test_vehicle_ts_on_button_latch_from_pressed_moves_to_locked(void) {
    vehicle_api_ts_on_button_handle_press(true);
    vehicle_api_ts_on_button_latch();
    TEST_ASSERT_EQUAL(VEHICLE_TS_ON_BUTTON_STATUS_LOCKED, vehicle_api_ts_on_button_get_status());
    TEST_ASSERT_FALSE(ecu_watchdogs_api_is_running(&vehicle_handler.ts_on_button_handler.press_watchdog));
}

void test_vehicle_ts_on_button_latch_from_triggered_moves_to_locked(void) {
    vehicle_api_ts_on_button_handle_press(true);
    prv_test_hold(TRIGGER_TIME_MS + can_primary_cycle_time_steeringwheelbuttonstatus, true);
    vehicle_api_ts_on_button_latch();
    TEST_ASSERT_EQUAL(VEHICLE_TS_ON_BUTTON_STATUS_LOCKED, vehicle_api_ts_on_button_get_status());
}

void test_vehicle_ts_on_button_locked_ignores_press_and_hold(void) {
    vehicle_api_ts_on_button_handle_press(true);
    vehicle_api_ts_on_button_latch();
    prv_test_hold(TRIGGER_TIME_MS * 2U, true);
    TEST_ASSERT_EQUAL(VEHICLE_TS_ON_BUTTON_STATUS_LOCKED, vehicle_api_ts_on_button_get_status());
}

void test_vehicle_ts_on_button_release_from_locked_moves_to_none(void) {
    vehicle_api_ts_on_button_handle_press(true);
    vehicle_api_ts_on_button_latch();
    vehicle_api_ts_on_button_handle_press(false);
    TEST_ASSERT_EQUAL(VEHICLE_TS_ON_BUTTON_STATUS_NONE, vehicle_api_ts_on_button_get_status());
}

/* Message timeout */

void test_vehicle_ts_on_button_frames_keep_message_timeout_alive(void) {
    vehicle_api_ts_on_button_handle_press(true);
    prv_test_hold(MESSAGE_TIMEOUT_MS * 2U, true);
    TEST_ASSERT_NOT_EQUAL(VEHICLE_TS_ON_BUTTON_STATUS_NONE, vehicle_api_ts_on_button_get_status());
}

void test_vehicle_ts_on_button_message_timeout_from_pressed_moves_to_none(void) {
    vehicle_api_ts_on_button_handle_press(true);
    prv_test_advance(MESSAGE_TIMEOUT_MS + 1U);
    TEST_ASSERT_EQUAL(VEHICLE_TS_ON_BUTTON_STATUS_NONE, vehicle_api_ts_on_button_get_status());
    TEST_ASSERT_FALSE(ecu_watchdogs_api_is_running(&vehicle_handler.ts_on_button_handler.press_watchdog));
}

void test_vehicle_ts_on_button_message_timeout_from_triggered_moves_to_none(void) {
    vehicle_api_ts_on_button_handle_press(true);
    prv_test_hold(TRIGGER_TIME_MS + can_primary_cycle_time_steeringwheelbuttonstatus, true);
    prv_test_advance(MESSAGE_TIMEOUT_MS + 1U);
    TEST_ASSERT_EQUAL(VEHICLE_TS_ON_BUTTON_STATUS_NONE, vehicle_api_ts_on_button_get_status());
}

void test_vehicle_ts_on_button_message_timeout_from_locked_moves_to_none(void) {
    vehicle_api_ts_on_button_handle_press(true);
    vehicle_api_ts_on_button_latch();
    prv_test_advance(MESSAGE_TIMEOUT_MS + 1U);
    TEST_ASSERT_EQUAL(VEHICLE_TS_ON_BUTTON_STATUS_NONE, vehicle_api_ts_on_button_get_status());
}

void test_vehicle_ts_on_button_held_after_message_timeout_counts_as_new_press(void) {
    vehicle_api_ts_on_button_handle_press(true);
    vehicle_api_ts_on_button_latch();
    prv_test_advance(MESSAGE_TIMEOUT_MS + 1U);

    vehicle_api_ts_on_button_handle_press(true);
    TEST_ASSERT_EQUAL(VEHICLE_TS_ON_BUTTON_STATUS_PRESSED, vehicle_api_ts_on_button_get_status());
    TEST_ASSERT_TRUE(ecu_watchdogs_api_is_running(&vehicle_handler.ts_on_button_handler.timeout_watchdog));
}

/* PTT */

void test_vehicle_set_ptt_forwards_state_to_callback(void) {
    TEST_ASSERT_EQUAL(VEHICLE_RC_OK, vehicle_api_set_ptt(true));
    TEST_ASSERT_EQUAL(VEHICLE_RC_OK, vehicle_api_set_ptt(false));
    TEST_ASSERT_EQUAL(2, fake_ptt_control_fake.call_count);
    TEST_ASSERT_TRUE(fake_ptt_control_fake.arg0_history[0]);
    TEST_ASSERT_FALSE(fake_ptt_control_fake.arg0_history[1]);
}

void test_vehicle_set_ptt_returns_callback_result(void) {
    fake_ptt_control_fake.return_val = VEHICLE_RC_ERROR;
    TEST_ASSERT_EQUAL(VEHICLE_RC_ERROR, vehicle_api_set_ptt(true));
}

void test_vehicle_set_ptt_without_callback_is_an_error(void) {
    vehicle_handler.ptt_control = NULL;
    TEST_ASSERT_EQUAL(VEHICLE_RC_ERROR, vehicle_api_set_ptt(true));
    TEST_ASSERT_EQUAL(0, fake_ptt_control_fake.call_count);
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_vehicle_init_null_callback_is_rejected);
    RUN_TEST(test_vehicle_init_succeeds);
    RUN_TEST(test_vehicle_init_starts_message_timeout);

    RUN_TEST(test_vehicle_ts_on_button_press_moves_to_pressed);
    RUN_TEST(test_vehicle_ts_on_button_release_from_none_stays_none);
    RUN_TEST(test_vehicle_ts_on_button_release_from_pressed_moves_to_none);
    RUN_TEST(test_vehicle_ts_on_button_repeated_press_does_not_restart_hold);

    RUN_TEST(test_vehicle_ts_on_button_short_hold_stays_pressed);
    RUN_TEST(test_vehicle_ts_on_button_long_hold_moves_to_triggered);
    RUN_TEST(test_vehicle_ts_on_button_release_from_triggered_moves_to_none);
    RUN_TEST(test_vehicle_ts_on_button_hold_after_release_restarts_from_zero);

    RUN_TEST(test_vehicle_ts_on_button_latch_from_none_does_nothing);
    RUN_TEST(test_vehicle_ts_on_button_latch_from_pressed_moves_to_locked);
    RUN_TEST(test_vehicle_ts_on_button_latch_from_triggered_moves_to_locked);
    RUN_TEST(test_vehicle_ts_on_button_locked_ignores_press_and_hold);
    RUN_TEST(test_vehicle_ts_on_button_release_from_locked_moves_to_none);

    RUN_TEST(test_vehicle_ts_on_button_frames_keep_message_timeout_alive);
    RUN_TEST(test_vehicle_ts_on_button_message_timeout_from_pressed_moves_to_none);
    RUN_TEST(test_vehicle_ts_on_button_message_timeout_from_triggered_moves_to_none);
    RUN_TEST(test_vehicle_ts_on_button_message_timeout_from_locked_moves_to_none);
    RUN_TEST(test_vehicle_ts_on_button_held_after_message_timeout_counts_as_new_press);

    RUN_TEST(test_vehicle_set_ptt_forwards_state_to_callback);
    RUN_TEST(test_vehicle_set_ptt_returns_callback_result);
    RUN_TEST(test_vehicle_set_ptt_without_callback_is_an_error);

    return UNITY_END();
}

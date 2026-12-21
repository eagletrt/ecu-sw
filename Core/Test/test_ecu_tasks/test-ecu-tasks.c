/*!
 * \file test-ecu-tasks.c
 * \author Thomas Moretti
 * \date 2026-12-19
 *
 * \brief Unit tests using FFF for testing the ECU tasks module.
 * \details Checks the task table and the schedule. The schedule tests swap every task
 *     function for a fake before init, as the scheduler copies the table, so the real FSM,
 *     CAN, ADC and buzzer code never runs.
 */

#include "unity.h"
#include "fff.h"
#include "ecu-tasks-api.h"
#include <string.h>

DEFINE_FFF_GLOBALS;

extern struct EcuTasksHandler ecu_tasks_handler;
extern TaskList tasks;

extern void prv_ecu_tasks_fsm_run(uint8_t task_id);
extern void prv_ecu_tasks_can_tx(uint8_t task_id);
extern void prv_ecu_tasks_can_rx(uint8_t task_id);
extern void prv_ecu_tasks_adc_run(uint8_t task_id);
extern void prv_ecu_tasks_buzzer_poll(uint8_t task_id);

FAKE_VOID_FUNC(fake_task, uint8_t);

static uint32_t test_tick = 0U;
static uint32_t task_calls[ECU_TASKS_COUNT];
static uint32_t task_first_tick[ECU_TASKS_COUNT];
static struct Task original_tasks[ECU_TASKS_COUNT];
static struct EcuTasksConfig config;

static uint32_t prv_test_get_tick(void) {
    return test_tick;
}

/*!
 * \brief Counts the calls of each task and records the tick of its first call.
 *
 * \param task_id The task being run.
 */
static void prv_test_task_custom_fake(uint8_t task_id) {
    if (task_calls[task_id] == 0U) {
        task_first_tick[task_id] = test_tick;
    }
    task_calls[task_id]++;
}

/*!
 * \brief Replaces every task function with the fake and initializes the module.
 */
static void prv_test_init_with_fake_tasks(void) {
    for (uint8_t id = 0U; id < ECU_TASKS_COUNT; id++) {
        tasks[id].function = fake_task;
    }
    TEST_ASSERT_EQUAL(ECU_TASKS_RC_OK, ecu_tasks_api_init(&config));
}

/*!
 * \brief Runs the routine once per tick until the given tick, included.
 *
 * \param until Last tick to run.
 */
static void prv_test_run_until(uint32_t until) {
    while (test_tick < until) {
        test_tick++;
        TEST_ASSERT_EQUAL(ECU_TASKS_RC_OK, ecu_tasks_api_routine());
    }
}

void setUp(void) {
    static bool saved = false;
    if (!saved) {
        memcpy(original_tasks, tasks, sizeof(original_tasks));
        saved = true;
    }
    memcpy(tasks, original_tasks, sizeof(original_tasks));

    RESET_FAKE(fake_task);
    FFF_RESET_HISTORY();
    fake_task_fake.custom_fake = prv_test_task_custom_fake;

    memset(task_calls, 0, sizeof(task_calls));
    memset(task_first_tick, 0, sizeof(task_first_tick));
    memset(&ecu_tasks_handler, 0, sizeof(ecu_tasks_handler));
    test_tick = 0U;
    config.get_tick = prv_test_get_tick;
}

void tearDown(void) {
}

/* Init */

void test_ecu_tasks_init_null_config_is_rejected(void) {
    TEST_ASSERT_EQUAL(ECU_TASKS_RC_NULL_POINTER, ecu_tasks_api_init(NULL));
}

void test_ecu_tasks_init_null_get_tick_is_rejected(void) {
    config.get_tick = NULL;
    TEST_ASSERT_EQUAL(ECU_TASKS_RC_NULL_POINTER, ecu_tasks_api_init(&config));
}

void test_ecu_tasks_init_succeeds(void) {
    TEST_ASSERT_EQUAL(ECU_TASKS_RC_OK, ecu_tasks_api_init(&config));
    TEST_ASSERT_EQUAL_PTR(&config, ecu_tasks_handler.config);
}

void test_ecu_tasks_routine_before_init_is_an_error(void) {
    TEST_ASSERT_EQUAL(ECU_TASKS_RC_ERROR, ecu_tasks_api_routine());
}

void test_ecu_tasks_routine_with_tick_going_back_is_an_error(void) {
    test_tick = 10U;
    prv_test_init_with_fake_tasks();
    test_tick = 5U;
    TEST_ASSERT_EQUAL(ECU_TASKS_RC_ERROR, ecu_tasks_api_routine());
}

/* Task table */

void test_ecu_tasks_table_ids_match_their_index(void) {
    for (uint8_t id = 0U; id < ECU_TASKS_COUNT; id++) {
        TEST_ASSERT_EQUAL_UINT8(id, tasks[id].task_id);
    }
}

void test_ecu_tasks_table_tasks_are_enabled_and_run_forever(void) {
    for (uint8_t id = 0U; id < ECU_TASKS_COUNT; id++) {
        TEST_ASSERT_EQUAL(TASKS_STATE_ENABLED, tasks[id].state);
        TEST_ASSERT_EQUAL_UINT8(0U, tasks[id].repeats);
    }
}

void test_ecu_tasks_table_start_is_staggered_by_id(void) {
    for (uint8_t id = 0U; id < ECU_TASKS_COUNT; id++) {
        TEST_ASSERT_EQUAL_UINT16(id, tasks[id].start);
    }
}

void test_ecu_tasks_table_functions_and_periods(void) {
    TEST_ASSERT_EQUAL_PTR(prv_ecu_tasks_fsm_run, tasks[ECU_TASKS_FSM_RUN].function);
    TEST_ASSERT_EQUAL_UINT16(ecu_tasks_fsm_period_ms, tasks[ECU_TASKS_FSM_RUN].interval);

    TEST_ASSERT_EQUAL_PTR(prv_ecu_tasks_can_tx, tasks[ECU_TASKS_CAN_TX].function);
    TEST_ASSERT_EQUAL_UINT16(ecu_tasks_can_tx_period_ms, tasks[ECU_TASKS_CAN_TX].interval);

    TEST_ASSERT_EQUAL_PTR(prv_ecu_tasks_can_rx, tasks[ECU_TASKS_CAN_RX].function);
    TEST_ASSERT_EQUAL_UINT16(ecu_tasks_can_rx_period_ms, tasks[ECU_TASKS_CAN_RX].interval);

    TEST_ASSERT_EQUAL_PTR(prv_ecu_tasks_adc_run, tasks[ECU_TASKS_ADC_RUN].function);
    TEST_ASSERT_EQUAL_UINT16(ecu_tasks_adc_period_ms, tasks[ECU_TASKS_ADC_RUN].interval);

    TEST_ASSERT_EQUAL_PTR(prv_ecu_tasks_buzzer_poll, tasks[ECU_TASKS_BUZZER_POLL].function);
    TEST_ASSERT_EQUAL_UINT16(ecu_tasks_buzzer_period_ms, tasks[ECU_TASKS_BUZZER_POLL].interval);
}

/* Schedule */

void test_ecu_tasks_nothing_runs_without_a_routine_call(void) {
    prv_test_init_with_fake_tasks();
    TEST_ASSERT_EQUAL(0, fake_task_fake.call_count);
}

void test_ecu_tasks_each_task_first_runs_at_its_id(void) {
    prv_test_init_with_fake_tasks();
    TEST_ASSERT_EQUAL(ECU_TASKS_RC_OK, ecu_tasks_api_routine()); // tick 0
    prv_test_run_until(ECU_TASKS_COUNT);

    for (uint8_t id = 0U; id < ECU_TASKS_COUNT; id++) {
        TEST_ASSERT_NOT_EQUAL_MESSAGE(0U, task_calls[id], "task never ran");
        TEST_ASSERT_EQUAL_UINT32_MESSAGE(id, task_first_tick[id], "task first ran at the wrong tick");
    }
}

void test_ecu_tasks_one_ms_tasks_run_every_tick(void) {
    prv_test_init_with_fake_tasks();
    TEST_ASSERT_EQUAL(ECU_TASKS_RC_OK, ecu_tasks_api_routine()); // tick 0
    prv_test_run_until(1000U);

    for (uint8_t id = 0U; id < ECU_TASKS_ADC_RUN; id++) {
        // Runs from tick id to tick 1000, both included.
        TEST_ASSERT_EQUAL_UINT32(1001U - id, task_calls[id]);
    }
}

void test_ecu_tasks_adc_runs_every_100_ms(void) {
    prv_test_init_with_fake_tasks();
    prv_test_run_until(1000U);

    // Runs at ticks 3, 103, ..., 903.
    TEST_ASSERT_EQUAL_UINT32(10U, task_calls[ECU_TASKS_ADC_RUN]);
}

void test_ecu_tasks_buzzer_poll_runs_every_10_ms(void) {
    prv_test_init_with_fake_tasks();
    prv_test_run_until(1000U);

    // Runs at ticks 4, 14, ..., 994.
    TEST_ASSERT_EQUAL_UINT32(100U, task_calls[ECU_TASKS_BUZZER_POLL]);
}

void test_ecu_tasks_late_routine_runs_each_task_once(void) {
    prv_test_init_with_fake_tasks();
    test_tick = 500U;
    TEST_ASSERT_EQUAL(ECU_TASKS_RC_OK, ecu_tasks_api_routine());

    for (uint8_t id = 0U; id < ECU_TASKS_COUNT; id++) {
        TEST_ASSERT_EQUAL_UINT32(1U, task_calls[id]);
    }
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_ecu_tasks_init_null_config_is_rejected);
    RUN_TEST(test_ecu_tasks_init_null_get_tick_is_rejected);
    RUN_TEST(test_ecu_tasks_init_succeeds);
    RUN_TEST(test_ecu_tasks_routine_before_init_is_an_error);
    RUN_TEST(test_ecu_tasks_routine_with_tick_going_back_is_an_error);

    RUN_TEST(test_ecu_tasks_table_ids_match_their_index);
    RUN_TEST(test_ecu_tasks_table_tasks_are_enabled_and_run_forever);
    RUN_TEST(test_ecu_tasks_table_start_is_staggered_by_id);
    RUN_TEST(test_ecu_tasks_table_functions_and_periods);

    RUN_TEST(test_ecu_tasks_nothing_runs_without_a_routine_call);
    RUN_TEST(test_ecu_tasks_each_task_first_runs_at_its_id);
    RUN_TEST(test_ecu_tasks_one_ms_tasks_run_every_tick);
    RUN_TEST(test_ecu_tasks_adc_runs_every_100_ms);
    RUN_TEST(test_ecu_tasks_buzzer_poll_runs_every_10_ms);
    RUN_TEST(test_ecu_tasks_late_routine_runs_each_task_once);

    return UNITY_END();
}

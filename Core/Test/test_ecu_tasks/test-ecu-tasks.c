/*!
 * \file test-ecu-tasks.c
 * \author Thomas Moretti
 * \date 2026-12-19
 *
 * \brief Unit tests using FFF for testing the ECU tasks module.
 * \details Checks the task table and the schedule. The schedule tests swap every task
 *     function for a fake before init, as the scheduler copies the table, so the real FSM,
 *     inverters, CAN, ADC and buzzer code never runs. The inverters task tests call the real
 *     task in each FSM state and count the frames that reach a fake CAN send callback.
 */

#include "unity.h"
#include "fff.h"
#include "ecu-tasks-api.h"
#include "ecu-fsm-api.h"
#include "ecu-watchdogs-api.h"
#include "inverters-api.h"
#include "can-communication-api.h"
#include <stdio.h>
#include <string.h>

DEFINE_FFF_GLOBALS;

extern struct EcuTasksHandler ecu_tasks_handler;
extern TaskList tasks;
extern struct EcuFsmHandler ecu_fsm_handler;
extern struct CanCommunicationHandler handler;

extern void prv_ecu_tasks_fsm_run(uint8_t task_id);
extern void prv_ecu_tasks_inverters_run(uint8_t task_id);
extern void prv_ecu_tasks_can_tx(uint8_t task_id);
extern void prv_ecu_tasks_can_rx(uint8_t task_id);
extern void prv_ecu_tasks_adc_run(uint8_t task_id);
extern void prv_ecu_tasks_buzzer_poll(uint8_t task_id);

FAKE_VOID_FUNC(fake_task, uint8_t);
FAKE_VALUE_FUNC(enum CanCommunicationReturnCode, fake_can_send, const struct CanCommunicationFrame *);
FAKE_VALUE_FUNC(enum CanCommunicationReturnCode, fake_can_on_receive, struct CanCommunicationFrame *);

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
    RESET_FAKE(fake_can_send);
    RESET_FAKE(fake_can_on_receive);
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

    TEST_ASSERT_EQUAL_PTR(prv_ecu_tasks_inverters_run, tasks[ECU_TASKS_INVERTERS_RUN].function);
    TEST_ASSERT_EQUAL_UINT16(EPHORUS_TX_PERIOD_MS, tasks[ECU_TASKS_INVERTERS_RUN].interval);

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

    // Each runs from tick id to tick 1000, both included.
    TEST_ASSERT_EQUAL_UINT32(1001U - ECU_TASKS_FSM_RUN, task_calls[ECU_TASKS_FSM_RUN]);
    TEST_ASSERT_EQUAL_UINT32(1001U - ECU_TASKS_CAN_TX, task_calls[ECU_TASKS_CAN_TX]);
    TEST_ASSERT_EQUAL_UINT32(1001U - ECU_TASKS_CAN_RX, task_calls[ECU_TASKS_CAN_RX]);
}

void test_ecu_tasks_inverters_run_every_10_ms(void) {
    prv_test_init_with_fake_tasks();
    prv_test_run_until(1000U);

    // Runs at ticks 1, 11, ..., 991.
    TEST_ASSERT_EQUAL_UINT32(100U, task_calls[ECU_TASKS_INVERTERS_RUN]);
}

void test_ecu_tasks_adc_runs_every_100_ms(void) {
    prv_test_init_with_fake_tasks();
    prv_test_run_until(1000U);

    // Runs at ticks 4, 104, ..., 904.
    TEST_ASSERT_EQUAL_UINT32(10U, task_calls[ECU_TASKS_ADC_RUN]);
}

void test_ecu_tasks_buzzer_poll_runs_every_10_ms(void) {
    prv_test_init_with_fake_tasks();
    prv_test_run_until(1000U);

    // Runs at ticks 5, 15, ..., 995.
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

/* Inverters task */

/*!
 * \brief Initializes the modules that the inverters task uses, with every wheel attached.
 */
static void prv_test_init_inverters(void) {
    static struct CanCommunicationNetworkConfig can_configs[CAN_COMMUNICATION_NETWORK_COUNT];
    for (size_t i = 0U; i < CAN_COMMUNICATION_NETWORK_COUNT; i++) {
        can_configs[i] = (struct CanCommunicationNetworkConfig){ .send = fake_can_send, .on_receive = fake_can_on_receive };
    }
    memset(&handler, 0, sizeof(handler));
    TEST_ASSERT_EQUAL(CAN_COMMUNICATION_RC_OK, can_communication_api_init(can_configs));
    TEST_ASSERT_EQUAL(ECU_WATCHDOGS_RC_OK, ecu_watchdogs_api_init(prv_test_get_tick));
    TEST_ASSERT_EQUAL(INVERTERS_RC_OK, inverters_api_init());
    for (enum EphorusWheel wheel = 0; wheel < EPHORUS_WHEEL_COUNT; wheel++) {
        TEST_ASSERT_EQUAL(INVERTERS_RC_OK, inverters_api_attach(wheel));
    }
}

/*!
 * \brief Returns true if the inverters must receive setpoints in the given state.
 *
 * \param state The FSM state.
 */
static bool prv_test_uses_inverters(enum EcuFsmStateId state) {
    return state == ECU_FSM_STATE_IDLE ||
           state == ECU_FSM_STATE_MANUAL_WAIT_TS_PRECHARGE ||
           state == ECU_FSM_STATE_WAIT_DRIVER ||
           state == ECU_FSM_STATE_MANUAL_WAIT_TS_DISCHARGE ||
           state == ECU_FSM_STATE_MANUAL_WAIT_INV_ENABLE ||
           state == ECU_FSM_STATE_DRIVING ||
           state == ECU_FSM_STATE_MANUAL_WAIT_INV_DISABLE;
}

void test_ecu_tasks_inverters_setpoints_are_sent_only_in_active_states(void) {
    const uint8_t saved = ecu_fsm_handler.internal_handler.current_state;

    for (uint8_t state = 0U; state < ECU_FSM_STATE_COUNT; state++) {
        prv_test_init_inverters();
        RESET_FAKE(fake_can_send);
        ecu_fsm_handler.internal_handler.current_state = state;

        prv_ecu_tasks_inverters_run(ECU_TASKS_INVERTERS_RUN);
        can_communication_api_process_tx(INVERTERS_NETWORK);

        char message[48];
        snprintf(message, sizeof(message), "wrong setpoint count in state %u", (unsigned)state);
        const uint32_t expected = prv_test_uses_inverters(state) ? EPHORUS_WHEEL_COUNT : 0U;
        ecu_fsm_handler.internal_handler.current_state = saved;
        TEST_ASSERT_EQUAL_UINT32_MESSAGE(expected, fake_can_send_fake.call_count, message);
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
    RUN_TEST(test_ecu_tasks_inverters_run_every_10_ms);
    RUN_TEST(test_ecu_tasks_adc_runs_every_100_ms);
    RUN_TEST(test_ecu_tasks_buzzer_poll_runs_every_10_ms);
    RUN_TEST(test_ecu_tasks_late_routine_runs_each_task_once);

    RUN_TEST(test_ecu_tasks_inverters_setpoints_are_sent_only_in_active_states);

    return UNITY_END();
}

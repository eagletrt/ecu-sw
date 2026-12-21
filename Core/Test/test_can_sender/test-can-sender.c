/*!
 * \file test-can-sender.c
 * \author Thomas Moretti
 * \date 2026-12-19
 *
 * \brief Unit tests using FFF for testing the CAN sender module.
 * \details Covers the message builder (can-sender-api) and the periodic sender
 *     (can-sender-tasks-api). The sender runs on a fake tick with a fake get_message
 *     callback, and frames go through the real can-communication queues to a fake send
 *     callback.
 */

#include "unity.h"
#include "fff.h"
#include "can-sender-api.h"
#include "can-sender-tasks-api.h"
#include "can-communication-api.h"
#include "ecu-fsm-api.h"
#include "ecu-version.h"
#include "inverters-api.h"
#include "shutdown-api.h"
#include "tsac-api.h"
#include "temperatures-api.h"
#include <string.h>

DEFINE_FFF_GLOBALS;

#define TEST_MAX_FRAMES (64U)

extern struct CanCommunicationHandler handler;
extern struct CanSenderTasksHandler can_sender_tasks_handler;
extern struct CanSenderTask can_sender_tasks[CAN_SENDER_MESSAGE_COUNT];
extern struct CanSenderMessage messages[CAN_SENDER_MESSAGE_COUNT];

FAKE_VALUE_FUNC(enum CanSenderReturnCode, fake_get_message, enum CanSenderMessageId, struct CanSenderMessage *);
FAKE_VALUE_FUNC(enum CanCommunicationReturnCode, fake_can_send, const struct CanCommunicationFrame *);
FAKE_VALUE_FUNC(enum CanCommunicationReturnCode, fake_can_on_receive, struct CanCommunicationFrame *);

static uint32_t test_tick = 0U;
static struct CanSenderTasksConfig config;
static struct CanCommunicationNetworkConfig can_configs[CAN_COMMUNICATION_NETWORK_COUNT];

static uint32_t get_message_calls[CAN_SENDER_MESSAGE_COUNT];
static uint32_t get_message_first_tick[CAN_SENDER_MESSAGE_COUNT];
static struct CanSenderMessage get_message_last_input[CAN_SENDER_MESSAGE_COUNT];

static struct CanCommunicationFrame sent_frames[TEST_MAX_FRAMES];
static size_t sent_count = 0U;

static uint32_t prv_test_get_tick(void) {
    return test_tick;
}

/*!
 * \brief Records each call per message and returns OK.
 */
static enum CanSenderReturnCode prv_test_get_message_custom_fake(enum CanSenderMessageId message_id, struct CanSenderMessage *message) {
    if (get_message_calls[message_id] == 0U) {
        get_message_first_tick[message_id] = test_tick;
    }
    get_message_calls[message_id]++;
    get_message_last_input[message_id] = *message;
    return CAN_SENDER_RC_OK;
}

/*!
 * \brief Moves the message to an unknown network.
 */
static enum CanSenderReturnCode prv_test_get_message_unknown_network(enum CanSenderMessageId message_id, struct CanSenderMessage *message) {
    EAGLETRT_API_UNUSED(message_id);
    message->network = CAN_COMMUNICATION_NETWORK_COUNT;
    return CAN_SENDER_RC_OK;
}

/*!
 * \brief Captures the frames handed to the CAN driver.
 */
static enum CanCommunicationReturnCode prv_test_can_send_custom_fake(const struct CanCommunicationFrame *frame) {
    if (sent_count < TEST_MAX_FRAMES) {
        sent_frames[sent_count++] = *frame;
    }
    return CAN_COMMUNICATION_RC_OK;
}

/*!
 * \brief Hands every queued frame of every network to the fake driver.
 */
static void prv_test_flush_tx(void) {
    for (enum CanCommunicationNetwork network = 0; network < CAN_COMMUNICATION_NETWORK_COUNT; network++) {
        can_communication_api_process_tx(network);
    }
}

/*!
 * \brief Runs the sender routine once per tick until the given tick, included.
 *
 * \param until Last tick to run.
 */
static void prv_test_run_until(uint32_t until) {
    while (test_tick < until) {
        test_tick++;
        TEST_ASSERT_EQUAL(CAN_SENDER_TASKS_RC_OK, can_sender_tasks_api_routine());
    }
}

/*!
 * \brief Returns true if a frame with the given id was sent.
 */
static bool prv_test_was_sent(uint32_t id) {
    for (size_t i = 0U; i < sent_count; i++) {
        if (sent_frames[i].id == id) {
            return true;
        }
    }
    return false;
}

void setUp(void) {
    RESET_FAKE(fake_get_message);
    RESET_FAKE(fake_can_send);
    RESET_FAKE(fake_can_on_receive);
    FFF_RESET_HISTORY();
    fake_get_message_fake.custom_fake = prv_test_get_message_custom_fake;
    fake_can_send_fake.custom_fake = prv_test_can_send_custom_fake;

    memset(get_message_calls, 0, sizeof(get_message_calls));
    memset(get_message_first_tick, 0, sizeof(get_message_first_tick));
    memset(get_message_last_input, 0, sizeof(get_message_last_input));
    memset(sent_frames, 0, sizeof(sent_frames));
    sent_count = 0U;

    memset(&handler, 0, sizeof(handler));
    for (size_t i = 0U; i < CAN_COMMUNICATION_NETWORK_COUNT; i++) {
        can_configs[i] = (struct CanCommunicationNetworkConfig){ .send = fake_can_send, .on_receive = fake_can_on_receive };
    }
    TEST_ASSERT_EQUAL(CAN_COMMUNICATION_RC_OK, can_communication_api_init(can_configs));

    memset(&can_sender_tasks_handler, 0, sizeof(can_sender_tasks_handler));
    test_tick = 0U;
    config.get_tick = prv_test_get_tick;
    config.get_message = fake_get_message;
}

void tearDown(void) {
}

/* ---------------------------------------------------------------------------------- */
/* Message builder                                                                    */
/* ---------------------------------------------------------------------------------- */

/*!
 * \brief Builds a message from its template.
 */
static enum CanSenderReturnCode prv_test_build(enum CanSenderMessageId id, struct CanSenderMessage *message) {
    *message = messages[id];
    return can_sender_api_get_message(id, message);
}

void test_can_sender_get_message_null_is_rejected(void) {
    TEST_ASSERT_EQUAL(CAN_SENDER_RC_NULL_POINTER, can_sender_api_get_message(CAN_SENDER_MESSAGE_ECU_FSM, NULL));
}

void test_can_sender_get_message_on_unsupported_network_is_rejected(void) {
    struct CanSenderMessage message = { .network = CAN_COMMUNICATION_NETWORK_SECONDARY };
    TEST_ASSERT_EQUAL(CAN_SENDER_RC_INVALID_NETWORK, can_sender_api_get_message(CAN_SENDER_MESSAGE_ECU_FSM, &message));

    message.network = CAN_COMMUNICATION_NETWORK_INVERTER;
    TEST_ASSERT_EQUAL(CAN_SENDER_RC_INVALID_NETWORK, can_sender_api_get_message(CAN_SENDER_MESSAGE_ECU_FSM, &message));
}

void test_can_sender_get_message_unknown_id_is_rejected(void) {
    struct CanSenderMessage message = { .network = CAN_COMMUNICATION_NETWORK_PRIMARY };
    TEST_ASSERT_EQUAL(CAN_SENDER_RC_INVALID_MESSAGE, can_sender_api_get_message(CAN_SENDER_MESSAGE_COUNT, &message));
}

void test_can_sender_get_message_unknown_id_leaves_message_unchanged(void) {
    struct CanSenderMessage message = messages[CAN_SENDER_MESSAGE_ECU_FSM];
    memset(&message.primary.payload, 0xAA, sizeof(message.primary.payload));
    const struct CanSenderMessage expected = message;

    TEST_ASSERT_EQUAL(CAN_SENDER_RC_INVALID_MESSAGE, can_sender_api_get_message(CAN_SENDER_MESSAGE_COUNT, &message));
    TEST_ASSERT_EQUAL_MEMORY(&expected, &message, sizeof(message));
}

void test_can_sender_get_message_clears_payload_and_keeps_id_and_network(void) {
    struct CanSenderMessage message = messages[CAN_SENDER_MESSAGE_ECU_LIBCAN_VERSION_INFO];
    memset(&message.primary.payload, 0xAA, sizeof(message.primary.payload));

    TEST_ASSERT_EQUAL(CAN_SENDER_RC_OK, can_sender_api_get_message(CAN_SENDER_MESSAGE_ECU_LIBCAN_VERSION_INFO, &message));
    TEST_ASSERT_EQUAL(CAN_COMMUNICATION_NETWORK_PRIMARY, message.network);
    TEST_ASSERT_EQUAL(CAN_PRIMARY_MESSAGE_FRAME_ID_ECULIBCANVERSIONINFO, message.primary.id);
    TEST_ASSERT_EQUAL_UINT32(0U, message.primary.payload.eculibcanversioninfo.commit_hash);
    TEST_ASSERT_FALSE(message.primary.payload.eculibcanversioninfo.dirty);
}

void test_can_sender_every_message_builds(void) {
    for (enum CanSenderMessageId id = 0; id < CAN_SENDER_MESSAGE_COUNT; id++) {
        struct CanSenderMessage message;
        TEST_ASSERT_EQUAL_MESSAGE(CAN_SENDER_RC_OK, prv_test_build(id, &message), "message did not build");
    }
}

void test_can_sender_ecu_fsm_message(void) {
    struct CanSenderMessage message;
    prv_test_build(CAN_SENDER_MESSAGE_ECU_FSM, &message);

    const struct EcuFsmInfo info = ecu_fsm_api_get_info();
    TEST_ASSERT_EQUAL(info.as_status, message.primary.payload.ecufsm.as_status);
    TEST_ASSERT_EQUAL(info.kraken_status, message.primary.payload.ecufsm.kraken_status);
    TEST_ASSERT_EQUAL(CAN_PRIMARY_AS_MISSIONS_MANUAL, message.primary.payload.ecufsm.mission);
}

void test_can_sender_ecu_version_message(void) {
    struct CanSenderMessage message;
    prv_test_build(CAN_SENDER_MESSAGE_ECU_VERSION, &message);

    TEST_ASSERT_EQUAL(ECU_VERSION_MAJOR, message.primary.payload.ecuversion.major);
    TEST_ASSERT_EQUAL(ECU_VERSION_MINOR, message.primary.payload.ecuversion.minor);
    TEST_ASSERT_EQUAL(ECU_VERSION_PATCH, message.primary.payload.ecuversion.patch);
}

void test_can_sender_ecu_version_info_message(void) {
    struct CanSenderMessage message;
    prv_test_build(CAN_SENDER_MESSAGE_ECU_VERSION_INFO, &message);

    TEST_ASSERT_EQUAL_UINT32(ECU_BUILD_TIME, message.primary.payload.ecuversioninfo.build_time);
    TEST_ASSERT_EQUAL_UINT32(ECU_VERSION_COMMIT_HASH, message.primary.payload.ecuversioninfo.commit_hash);
    TEST_ASSERT_EQUAL(ECU_VERSION_DIRTY, message.primary.payload.ecuversioninfo.dirty);
}

void test_can_sender_ecu_libcan_version_messages(void) {
    struct CanSenderMessage message;
    prv_test_build(CAN_SENDER_MESSAGE_ECU_LIBCAN_VERSION, &message);
    TEST_ASSERT_EQUAL(can_version_major, message.primary.payload.eculibcanversion.major);
    TEST_ASSERT_EQUAL(can_version_minor, message.primary.payload.eculibcanversion.minor);
    TEST_ASSERT_EQUAL(can_version_patch, message.primary.payload.eculibcanversion.patch);

    prv_test_build(CAN_SENDER_MESSAGE_ECU_LIBCAN_VERSION_INFO, &message);
    TEST_ASSERT_EQUAL(can_generation_time, message.primary.payload.eculibcanversioninfo.generation_time);
}

void test_can_sender_temperature_messages(void) {
    float temperatures[TEMPERATURES_NAME_COUNT] = { 0 };
    temperatures_api_get(temperatures);
    struct CanSenderMessage message;

    prv_test_build(CAN_SENDER_MESSAGE_MOTOR_TEMPERATURE, &message);
    TEST_ASSERT_EQUAL_FLOAT(temperatures[TEMPERATURES_NAME_MOTOR1], message.primary.payload.motortemperature.temperature_fl);
    TEST_ASSERT_EQUAL_FLOAT(temperatures[TEMPERATURES_NAME_MOTOR4], message.primary.payload.motortemperature.temperature_rr);

    prv_test_build(CAN_SENDER_MESSAGE_INVERTER_TEMPERATURE, &message);
    TEST_ASSERT_EQUAL_FLOAT(temperatures[TEMPERATURES_NAME_INVERTER1], message.primary.payload.invertertemperature.temperature_fl);
    TEST_ASSERT_EQUAL_FLOAT(temperatures[TEMPERATURES_NAME_INVERTER4], message.primary.payload.invertertemperature.temperature_rr);
}

void test_can_sender_bms_set_message(void) {
    tsac_api_set_ts_state_to_require(CAN_PRIMARY_BMS_SET_STATUS_ON);
    struct CanSenderMessage message;
    prv_test_build(CAN_SENDER_MESSAGE_BMS_SET, &message);
    TEST_ASSERT_EQUAL(CAN_PRIMARY_BMS_SET_STATUS_ON, message.primary.payload.bmsset.status);

    tsac_api_set_ts_state_to_require(CAN_PRIMARY_BMS_SET_STATUS_OFF);
    prv_test_build(CAN_SENDER_MESSAGE_BMS_SET, &message);
    TEST_ASSERT_EQUAL(CAN_PRIMARY_BMS_SET_STATUS_OFF, message.primary.payload.bmsset.status);
}

void test_can_sender_shutdown_ecu_message(void) {
    struct CanSenderMessage message;
    prv_test_build(CAN_SENDER_MESSAGE_SHUTDOWN_ECU, &message);
    TEST_ASSERT_EQUAL_FLOAT(shutdown_api_get_voltage(SHUTDOWN_NAME_BEFORE_ECU), message.primary.payload.shutdownecu.voltage_in);
    TEST_ASSERT_EQUAL_FLOAT(shutdown_api_get_voltage(SHUTDOWN_NAME_AFTER_ECU), message.primary.payload.shutdownecu.voltage_out);
}

void test_can_sender_inverter_messages(void) {
    struct CanSenderMessage message;
    const struct EphorusWheelTelemetry *fl = inverters_api_get_wheel_telemetry(EPHORUS_WHEEL_FRONT_LEFT);
    const struct EphorusWheelTelemetry *rr = inverters_api_get_wheel_telemetry(EPHORUS_WHEEL_REAR_RIGHT);

    prv_test_build(CAN_SENDER_MESSAGE_INVERTER_TELEMETRY, &message);
    TEST_ASSERT_EQUAL_FLOAT(inverters_api_get_general_telemetry()->dclink_voltage_12_v, message.primary.payload.invertertelemetry.dc_link);
    TEST_ASSERT_EQUAL(fl->state, message.primary.payload.invertertelemetry.inverter1_status);

    prv_test_build(CAN_SENDER_MESSAGE_ECU_TORQUE_REQUESTED, &message);
    TEST_ASSERT_EQUAL_FLOAT(inverters_api_get_wheel_cutoff_torque(EPHORUS_WHEEL_FRONT_LEFT), message.primary.payload.ecutorquerequested.torque_fl);
    TEST_ASSERT_EQUAL_FLOAT(inverters_api_get_wheel_cutoff_torque(EPHORUS_WHEEL_REAR_RIGHT), message.primary.payload.ecutorquerequested.torque_rr);

    prv_test_build(CAN_SENDER_MESSAGE_MOTOR_TORQUE_READINGS, &message);
    TEST_ASSERT_EQUAL_FLOAT(fl->torque_nm, message.primary.payload.motortorquereadings.torque_fl);
    TEST_ASSERT_EQUAL_FLOAT(rr->torque_nm, message.primary.payload.motortorquereadings.torque_rr);

    prv_test_build(CAN_SENDER_MESSAGE_MOTOR_SPEED, &message);
    TEST_ASSERT_EQUAL(fl->speed_rpm, message.primary.payload.motorspeed.speed_fl);
    TEST_ASSERT_EQUAL(rr->speed_rpm, message.primary.payload.motorspeed.speed_rr);
}

/* ---------------------------------------------------------------------------------- */
/* Sender tasks                                                                       */
/* ---------------------------------------------------------------------------------- */

void test_can_sender_tasks_init_null_arguments_are_rejected(void) {
    TEST_ASSERT_EQUAL(CAN_SENDER_TASKS_RC_NULL_POINTER, can_sender_tasks_api_init(NULL));

    config.get_tick = NULL;
    TEST_ASSERT_EQUAL(CAN_SENDER_TASKS_RC_NULL_POINTER, can_sender_tasks_api_init(&config));

    config.get_tick = prv_test_get_tick;
    config.get_message = NULL;
    TEST_ASSERT_EQUAL(CAN_SENDER_TASKS_RC_NULL_POINTER, can_sender_tasks_api_init(&config));
}

void test_can_sender_tasks_init_zero_period_is_rejected(void) {
    const uint16_t saved = can_sender_tasks[CAN_SENDER_MESSAGE_BMS_SET].period_ms;
    can_sender_tasks[CAN_SENDER_MESSAGE_BMS_SET].period_ms = 0U;
    const enum CanSenderTasksReturnCode rc = can_sender_tasks_api_init(&config);
    can_sender_tasks[CAN_SENDER_MESSAGE_BMS_SET].period_ms = saved;

    TEST_ASSERT_EQUAL(CAN_SENDER_TASKS_RC_INVALID_PERIOD, rc);
}

void test_can_sender_tasks_init_succeeds(void) {
    TEST_ASSERT_EQUAL(CAN_SENDER_TASKS_RC_OK, can_sender_tasks_api_init(&config));
    TEST_ASSERT_EQUAL_PTR(&config, can_sender_tasks_handler.config);
}

void test_can_sender_tasks_routine_with_tick_going_back_is_an_error(void) {
    test_tick = 10U;
    can_sender_tasks_api_init(&config);
    test_tick = 5U;
    TEST_ASSERT_EQUAL(CAN_SENDER_TASKS_RC_ERROR, can_sender_tasks_api_routine());
}

void test_can_sender_tasks_table_priorities(void) {
    for (enum CanSenderMessageId id = 0; id < CAN_SENDER_MESSAGE_COUNT; id++) {
        const bool is_version = id == CAN_SENDER_MESSAGE_ECU_VERSION ||
                                id == CAN_SENDER_MESSAGE_ECU_VERSION_INFO ||
                                id == CAN_SENDER_MESSAGE_ECU_LIBCAN_VERSION ||
                                id == CAN_SENDER_MESSAGE_ECU_LIBCAN_VERSION_INFO;
        TEST_ASSERT_EQUAL(is_version ? CAN_SENDER_TASKS_PRIORITY_LOW : CAN_SENDER_TASKS_PRIORITY_HIGH, can_sender_tasks[id].priority);
    }
}

void test_can_sender_tasks_table_periods_are_not_zero(void) {
    for (enum CanSenderMessageId id = 0; id < CAN_SENDER_MESSAGE_COUNT; id++) {
        TEST_ASSERT_NOT_EQUAL(0U, can_sender_tasks[id].period_ms);
    }
}

void test_can_sender_tasks_templates_are_on_primary(void) {
    for (enum CanSenderMessageId id = 0; id < CAN_SENDER_MESSAGE_COUNT; id++) {
        TEST_ASSERT_EQUAL(CAN_COMMUNICATION_NETWORK_PRIMARY, messages[id].network);
    }
    TEST_ASSERT_EQUAL(CAN_PRIMARY_MESSAGE_FRAME_ID_ECUFSM, messages[CAN_SENDER_MESSAGE_ECU_FSM].primary.id);
    TEST_ASSERT_EQUAL(CAN_PRIMARY_MESSAGE_FRAME_ID_BMSSET, messages[CAN_SENDER_MESSAGE_BMS_SET].primary.id);
    TEST_ASSERT_EQUAL(CAN_PRIMARY_MESSAGE_FRAME_ID_MOTORSPEED, messages[CAN_SENDER_MESSAGE_MOTOR_SPEED].primary.id);
}

void test_can_sender_tasks_each_message_first_runs_at_its_id(void) {
    can_sender_tasks_api_init(&config);
    TEST_ASSERT_EQUAL(CAN_SENDER_TASKS_RC_OK, can_sender_tasks_api_routine()); // tick 0
    prv_test_run_until(CAN_SENDER_MESSAGE_COUNT);

    for (enum CanSenderMessageId id = 0; id < CAN_SENDER_MESSAGE_COUNT; id++) {
        TEST_ASSERT_NOT_EQUAL_MESSAGE(0U, get_message_calls[id], "message never built");
        TEST_ASSERT_EQUAL_UINT32_MESSAGE(id, get_message_first_tick[id], "message first built at the wrong tick");
    }
}

void test_can_sender_tasks_get_message_receives_the_template(void) {
    can_sender_tasks_api_init(&config);
    prv_test_run_until(CAN_SENDER_MESSAGE_COUNT);

    for (enum CanSenderMessageId id = 0; id < CAN_SENDER_MESSAGE_COUNT; id++) {
        TEST_ASSERT_EQUAL(messages[id].network, get_message_last_input[id].network);
        TEST_ASSERT_EQUAL(messages[id].primary.id, get_message_last_input[id].primary.id);
    }
}

void test_can_sender_tasks_message_runs_at_its_period(void) {
    can_sender_tasks_api_init(&config);
    const uint16_t period = can_sender_tasks[CAN_SENDER_MESSAGE_ECU_FSM].period_ms;
    TEST_ASSERT_EQUAL(CAN_SENDER_TASKS_RC_OK, can_sender_tasks_api_routine()); // tick 0
    prv_test_run_until(period * 10U - 1U);

    TEST_ASSERT_EQUAL_UINT32(10U, get_message_calls[CAN_SENDER_MESSAGE_ECU_FSM]);
}

void test_can_sender_tasks_built_message_is_sent(void) {
    can_sender_tasks_api_init(&config);
    prv_test_run_until(CAN_SENDER_MESSAGE_COUNT);
    prv_test_flush_tx();

    TEST_ASSERT_TRUE(prv_test_was_sent(CAN_PRIMARY_MESSAGE_FRAME_ID_ECUFSM));
    TEST_ASSERT_TRUE(prv_test_was_sent(CAN_PRIMARY_MESSAGE_FRAME_ID_BMSSET));
}

void test_can_sender_tasks_message_failing_to_build_is_not_sent(void) {
    fake_get_message_fake.custom_fake = NULL;
    fake_get_message_fake.return_val = CAN_SENDER_RC_ERROR;
    can_sender_tasks_api_init(&config);
    prv_test_run_until(CAN_SENDER_MESSAGE_COUNT);
    prv_test_flush_tx();

    TEST_ASSERT_NOT_EQUAL(0, fake_get_message_fake.call_count);
    TEST_ASSERT_EQUAL(0U, sent_count);
}

void test_can_sender_tasks_message_on_unknown_network_is_not_sent(void) {
    fake_get_message_fake.custom_fake = prv_test_get_message_unknown_network;
    can_sender_tasks_api_init(&config);
    prv_test_run_until(CAN_SENDER_MESSAGE_COUNT);
    prv_test_flush_tx();

    TEST_ASSERT_EQUAL(0U, sent_count);
}

void test_can_sender_tasks_silence_low_priority(void) {
    can_sender_tasks_api_init(&config);
    TEST_ASSERT_EQUAL(CAN_SENDER_TASKS_RC_OK, can_sender_tasks_api_silence_by_priority(CAN_SENDER_TASKS_PRIORITY_LOW, true));
    prv_test_run_until(CAN_SENDER_MESSAGE_COUNT);

    TEST_ASSERT_EQUAL_UINT32(0U, get_message_calls[CAN_SENDER_MESSAGE_ECU_VERSION]);
    TEST_ASSERT_EQUAL_UINT32(0U, get_message_calls[CAN_SENDER_MESSAGE_ECU_LIBCAN_VERSION_INFO]);
    TEST_ASSERT_NOT_EQUAL(0U, get_message_calls[CAN_SENDER_MESSAGE_ECU_FSM]);
    TEST_ASSERT_NOT_EQUAL(0U, get_message_calls[CAN_SENDER_MESSAGE_BMS_SET]);
}

void test_can_sender_tasks_unsilence_priority_resumes(void) {
    can_sender_tasks_api_init(&config);
    can_sender_tasks_api_silence_by_priority(CAN_SENDER_TASKS_PRIORITY_LOW, true);
    prv_test_run_until(CAN_SENDER_MESSAGE_COUNT);
    TEST_ASSERT_EQUAL(CAN_SENDER_TASKS_RC_OK, can_sender_tasks_api_silence_by_priority(CAN_SENDER_TASKS_PRIORITY_LOW, false));
    prv_test_run_until(test_tick + CAN_SENDER_MESSAGE_COUNT);

    TEST_ASSERT_NOT_EQUAL(0U, get_message_calls[CAN_SENDER_MESSAGE_ECU_VERSION]);
}

void test_can_sender_tasks_silence_network_before_init_is_rejected(void) {
    TEST_ASSERT_EQUAL(CAN_SENDER_TASKS_RC_NULL_POINTER, can_sender_tasks_api_silence_by_network(CAN_COMMUNICATION_NETWORK_PRIMARY, true));
}

void test_can_sender_tasks_silence_primary_network_stops_everything(void) {
    can_sender_tasks_api_init(&config);
    TEST_ASSERT_EQUAL(CAN_SENDER_TASKS_RC_OK, can_sender_tasks_api_silence_by_network(CAN_COMMUNICATION_NETWORK_PRIMARY, true));
    prv_test_run_until(CAN_SENDER_MESSAGE_COUNT);

    TEST_ASSERT_EQUAL(0, fake_get_message_fake.call_count);
}

void test_can_sender_tasks_silence_other_network_changes_nothing(void) {
    can_sender_tasks_api_init(&config);
    TEST_ASSERT_EQUAL(CAN_SENDER_TASKS_RC_OK, can_sender_tasks_api_silence_by_network(CAN_COMMUNICATION_NETWORK_SECONDARY, true));
    prv_test_run_until(CAN_SENDER_MESSAGE_COUNT);

    for (enum CanSenderMessageId id = 0; id < CAN_SENDER_MESSAGE_COUNT; id++) {
        TEST_ASSERT_NOT_EQUAL(0U, get_message_calls[id]);
    }
}

void test_can_sender_tasks_last_silence_call_wins(void) {
    can_sender_tasks_api_init(&config);
    can_sender_tasks_api_silence_by_network(CAN_COMMUNICATION_NETWORK_PRIMARY, true);
    can_sender_tasks_api_silence_by_priority(CAN_SENDER_TASKS_PRIORITY_HIGH, false);
    prv_test_run_until(CAN_SENDER_MESSAGE_COUNT);

    TEST_ASSERT_NOT_EQUAL(0U, get_message_calls[CAN_SENDER_MESSAGE_ECU_FSM]);
    TEST_ASSERT_EQUAL_UINT32(0U, get_message_calls[CAN_SENDER_MESSAGE_ECU_VERSION]);
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_can_sender_get_message_null_is_rejected);
    RUN_TEST(test_can_sender_get_message_on_unsupported_network_is_rejected);
    RUN_TEST(test_can_sender_get_message_unknown_id_is_rejected);
    RUN_TEST(test_can_sender_get_message_unknown_id_leaves_message_unchanged);
    RUN_TEST(test_can_sender_get_message_clears_payload_and_keeps_id_and_network);
    RUN_TEST(test_can_sender_every_message_builds);
    RUN_TEST(test_can_sender_ecu_fsm_message);
    RUN_TEST(test_can_sender_ecu_version_message);
    RUN_TEST(test_can_sender_ecu_version_info_message);
    RUN_TEST(test_can_sender_ecu_libcan_version_messages);
    RUN_TEST(test_can_sender_temperature_messages);
    RUN_TEST(test_can_sender_bms_set_message);
    RUN_TEST(test_can_sender_shutdown_ecu_message);
    RUN_TEST(test_can_sender_inverter_messages);

    RUN_TEST(test_can_sender_tasks_init_null_arguments_are_rejected);
    RUN_TEST(test_can_sender_tasks_init_zero_period_is_rejected);
    RUN_TEST(test_can_sender_tasks_init_succeeds);
    RUN_TEST(test_can_sender_tasks_routine_with_tick_going_back_is_an_error);
    RUN_TEST(test_can_sender_tasks_table_priorities);
    RUN_TEST(test_can_sender_tasks_table_periods_are_not_zero);
    RUN_TEST(test_can_sender_tasks_templates_are_on_primary);
    RUN_TEST(test_can_sender_tasks_each_message_first_runs_at_its_id);
    RUN_TEST(test_can_sender_tasks_get_message_receives_the_template);
    RUN_TEST(test_can_sender_tasks_message_runs_at_its_period);
    RUN_TEST(test_can_sender_tasks_built_message_is_sent);
    RUN_TEST(test_can_sender_tasks_message_failing_to_build_is_not_sent);
    RUN_TEST(test_can_sender_tasks_message_on_unknown_network_is_not_sent);
    RUN_TEST(test_can_sender_tasks_silence_low_priority);
    RUN_TEST(test_can_sender_tasks_unsilence_priority_resumes);
    RUN_TEST(test_can_sender_tasks_silence_network_before_init_is_rejected);
    RUN_TEST(test_can_sender_tasks_silence_primary_network_stops_everything);
    RUN_TEST(test_can_sender_tasks_silence_other_network_changes_nothing);
    RUN_TEST(test_can_sender_tasks_last_silence_call_wins);

    return UNITY_END();
}

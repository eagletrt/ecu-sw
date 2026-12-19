/*!
 * \file test_post.c
 * \author Dorijan Di Zepp
 * \date 2026-07-01
 * \brief Unit tests using FFF for structural configuration verification of the POST module initialization.
 */

#include <unity.h>
#include <string.h>
#include "post-api.h"
#include "fff.h"
#include "eagletrt.h"

DEFINE_FFF_GLOBALS;

// Mocks for individual module dependency callbacks passed through PostConfig
FAKE_VALUE_FUNC(enum ASDriverReturnCode, mock_air_release_from_line, enum ASDriverAirLine);
FAKE_VALUE_FUNC(enum BuzzerReturnCode, mock_buzzer_on, uint32_t, float);
FAKE_VALUE_FUNC(enum BuzzerReturnCode, mock_buzzer_off);
FAKE_VALUE_FUNC(enum BuzzerReturnCode, mock_buzzer_delay, uint32_t, float, uint32_t);
FAKE_VALUE_FUNC(uint32_t, mock_buzzer_tick);
FAKE_VALUE_FUNC(enum CanCommunicationReturnCode, mock_can_send, const struct CanCommunicationFrame *);
FAKE_VALUE_FUNC(enum CanCommunicationReturnCode, mock_can_on_receive, struct CanCommunicationFrame *);
FAKE_VALUE_FUNC(uint32_t, mock_can_sender_tasks_get_tick);
FAKE_VALUE_FUNC(enum CanSenderReturnCode, mock_can_sender_tasks_get_message, enum CanSenderMessageId, struct CanSenderMessage *);
FAKE_VALUE_FUNC(uint32_t, mock_ecu_tasks_get_tick);
FAKE_VALUE_FUNC(uint32_t, mock_ecu_watchdogs_get_tick);
FAKE_VALUE_FUNC(enum RaspberryReturnCode, mock_raspberry_pin_control, enum RaspberryControlPinState);
FAKE_VALUE_FUNC(enum ShutdownReturnCode, mock_shutdown_control_relay, enum ShutdownRelayState);
FAKE_VALUE_FUNC(enum ShutdownReturnCode, mock_shutdown_run_conversion);
FAKE_VALUE_FUNC(uint32_t, mock_pedals_get_tick);
FAKE_VALUE_FUNC(uint32_t, mock_tsac_get_tick);
FAKE_VALUE_FUNC(uint32_t, mock_inverters_get_tick);
FAKE_VALUE_FUNC(enum VehicleReturnCode, mock_vehicle_ptt_control, bool);
FAKE_VALUE_FUNC(enum LightsReturnCode, mock_lights_set_state, enum LightsName, bool);
FAKE_VOID_FUNC(mock_flashing_system_reset);

/*!
 * \brief Global configuration block instance managed per-test scenario execution frame.
 */
EAGLETRT_STATIC struct PostConfig post_config;

/*!
 * \brief Local utility function that populates a \ref PostConfig instance with functional mock callbacks.
 *
 * This routine iterates through all configuration struct dependencies and maps function pointers
 * over to FFF's mock handlers.
 *
 * \param[out] cfg Pointer to the target configuration structure initialization target block.
 */
EAGLETRT_STATIC void build_default_valid_config(struct PostConfig *cfg) {
    // prepare CAN communication network configs
    for (size_t i = 0; i < CAN_COMMUNICATION_NETWORK_COUNT; i++) {
        cfg->can_networks[i].send = mock_can_send;
        cfg->can_networks[i].on_receive = mock_can_on_receive;
        cfg->can_networks[i].cs_enter = NULL;
        cfg->can_networks[i].cs_exit = NULL;
    }

    cfg->as_air_release = mock_air_release_from_line;

    // prepare buzzer callbacks arrays
    for (size_t i = 0; i < (size_t)BUZZER_TYPE_COUNT; i++) {
        cfg->buzzer_on_ptrs[i] = mock_buzzer_on;
        cfg->buzzer_off_ptrs[i] = mock_buzzer_off;
        cfg->buzzer_delay_ptrs[i] = mock_buzzer_delay;
        cfg->buzzer_tick_ptrs[i] = mock_buzzer_tick;
    }

    cfg->can_sender_tasks_config.get_message = mock_can_sender_tasks_get_message;
    cfg->can_sender_tasks_config.get_tick = mock_can_sender_tasks_get_tick;
    cfg->ecu_tasks_config.get_tick = mock_ecu_tasks_get_tick;
    cfg->ecu_watchdogs_get_tick = mock_ecu_watchdogs_get_tick;
    cfg->raspberry_pin_control = mock_raspberry_pin_control;
    cfg->raspberry_initial_state = RASPBERRY_CONTROL_PIN_STATE_ON;
    cfg->shutdown_config.control_relay = mock_shutdown_control_relay;
    cfg->shutdown_config.run_conversion = mock_shutdown_run_conversion;
    cfg->pedals_get_tick = mock_pedals_get_tick;
    cfg->tsac_get_tick = mock_tsac_get_tick;
    cfg->inverters_get_tick = mock_inverters_get_tick;
    cfg->vehicle_ptt_control = mock_vehicle_ptt_control;
    cfg->lights_set_state = mock_lights_set_state;
    cfg->flashing_system_reset = mock_flashing_system_reset;
}

void setUp(void) {
    // Reset dependency callback mocks
    RESET_FAKE(mock_air_release_from_line);
    RESET_FAKE(mock_buzzer_on);
    RESET_FAKE(mock_buzzer_off);
    RESET_FAKE(mock_buzzer_delay);
    RESET_FAKE(mock_buzzer_tick);
    RESET_FAKE(mock_raspberry_pin_control);

    // Reset CAN callbacks mocks
    RESET_FAKE(mock_can_send);
    RESET_FAKE(mock_can_on_receive);

    FFF_RESET_HISTORY();

    // Default configuration simulation setups
    mock_can_send_fake.return_val = CAN_COMMUNICATION_RC_OK;
    mock_can_on_receive_fake.return_val = CAN_COMMUNICATION_RC_OK;

    // Prepare post configuration structure
    memset(&post_config, 0, sizeof(post_config));
    build_default_valid_config(&post_config);
}

/* --- Test Cases --- */

/*!
 * \defgroup post_api_do_init Tests for post_api_do_init
 * \{
 */

void test_post_do_init_should_fail_if_configuration_pointer_is_null(void) {
    enum PostReturnCode rc = post_api_do_init(NULL);

    TEST_ASSERT_EQUAL_INT_MESSAGE(POST_RC_ERROR, rc, "POST initialization should immediately reject a NULL context configuration pointer.");
}

void test_post_do_init_should_return_ok_when_given_completely_valid_config(void) {
    enum PostReturnCode rc = post_api_do_init(&post_config);

    TEST_ASSERT_EQUAL_INT_MESSAGE(POST_RC_OK, rc, "POST initialization did not return POST_RC_OK when given a complete, verified callback configuration struct.");
}

void test_post_do_init_should_fail_if_as_air_release_callback_is_null(void) {
    post_config.as_air_release = NULL;

    enum PostReturnCode rc = post_api_do_init(&post_config);

    TEST_ASSERT_EQUAL_INT_MESSAGE(POST_RC_ERROR, rc, "POST initialization should fail validation if the AS driver air release safety callback is missing.");
}

void test_post_do_init_should_fail_if_a_buzzer_on_pointer_is_null(void) {
    post_config.buzzer_on_ptrs[BUZZER_TYPE_COUNT / 2] = NULL;

    enum PostReturnCode rc = post_api_do_init(&post_config);

    TEST_ASSERT_EQUAL_INT_MESSAGE(POST_RC_ERROR, rc, "POST initialization should fail validation if any entry in the buzzer_on_ptrs array is NULL.");
}

void test_post_do_init_should_fail_if_a_buzzer_off_pointer_is_null(void) {
    post_config.buzzer_off_ptrs[BUZZER_TYPE_COUNT / 2] = NULL;

    enum PostReturnCode rc = post_api_do_init(&post_config);

    TEST_ASSERT_EQUAL_INT_MESSAGE(POST_RC_ERROR, rc, "POST initialization should fail validation if any entry in the buzzer_off_ptrs array is NULL.");
}

void test_post_do_init_should_fail_if_a_buzzer_delay_pointer_is_null(void) {
    post_config.buzzer_delay_ptrs[BUZZER_TYPE_COUNT / 2] = NULL;

    enum PostReturnCode rc = post_api_do_init(&post_config);

    TEST_ASSERT_EQUAL_INT_MESSAGE(POST_RC_ERROR, rc, "POST initialization should fail validation if any entry in the buzzer_delay_ptrs array is NULL.");
}

void test_post_do_init_should_fail_if_can_communication_callback_is_null(void) {
    post_config.can_networks[CAN_COMMUNICATION_NETWORK_PRIMARY].send = NULL;

    enum PostReturnCode rc = post_api_do_init(&post_config);

    TEST_ASSERT_EQUAL_INT_MESSAGE(POST_RC_ERROR, rc, "POST initialization should bubble up errors if underlying CAN network initialization metrics fail verification checks.");
}

void test_post_do_init_should_fail_if_raspberry_pin_control_callback_is_null(void) {
    post_config.raspberry_pin_control = NULL;

    enum PostReturnCode rc = post_api_do_init(&post_config);

    TEST_ASSERT_EQUAL_INT_MESSAGE(POST_RC_ERROR, rc, "POST initialization should fail validation if the Raspberry Pi pin control callback is missing.");
}

void test_post_do_init_should_fail_if_raspberry_initial_state_is_out_of_bounds(void) {
    // Force an out-of-bounds value onto the initial pin state configuration
    post_config.raspberry_initial_state = RASPBERRY_CONTROL_PIN_STATE_COUNT;

    enum PostReturnCode rc = post_api_do_init(&post_config);

    TEST_ASSERT_EQUAL_INT_MESSAGE(POST_RC_ERROR, rc, "POST initialization should return an error if configured with an invalid Raspberry state enum.");
}
/*! \} */

int main(void) {
    UNITY_BEGIN();

    /*!
     * \addtogroup post_api_do_init
     * \{
     */
    RUN_TEST(test_post_do_init_should_fail_if_configuration_pointer_is_null);
    RUN_TEST(test_post_do_init_should_return_ok_when_given_completely_valid_config);

    RUN_TEST(test_post_do_init_should_fail_if_as_air_release_callback_is_null);
    RUN_TEST(test_post_do_init_should_fail_if_a_buzzer_on_pointer_is_null);
    RUN_TEST(test_post_do_init_should_fail_if_a_buzzer_off_pointer_is_null);
    RUN_TEST(test_post_do_init_should_fail_if_a_buzzer_delay_pointer_is_null);
    RUN_TEST(test_post_do_init_should_fail_if_can_communication_callback_is_null);
    RUN_TEST(test_post_do_init_should_fail_if_raspberry_pin_control_callback_is_null);

    RUN_TEST(test_post_do_init_should_fail_if_raspberry_initial_state_is_out_of_bounds);
    /*! \} */

    return UNITY_END();
}

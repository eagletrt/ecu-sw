/*!
 * \file test_raspberry.c
 * \author Thomas Moretti [majorfrost173@gmail.com]
 * \date 2026-12-19
 * \brief Unit tests using for testing the raspberry module
 *
 * \note The module is WIP because it's pretty bad at the moment.
 */

#include <unity.h>
#include "raspberry-api.h"
#include "fff.h"

extern struct RaspberryHandler raspberry_handler;

DEFINE_FFF_GLOBALS;

// mocks for raspberry
FAKE_VALUE_FUNC(enum RaspberryReturnCode, pin_control, enum RaspberryControlPinState);

void setUp(void) {
    // initialize raspberry module
    raspberry_api_init(pin_control, RASPBERRY_CONTROL_PIN_STATE_ON);

    // reset mock state
    RESET_FAKE(pin_control);

    FFF_RESET_HISTORY();
}

/* --- Test Cases --- */

/*!
 * \defgroup raspberry_api_init Tests for raspberry_api_init function
 * \{
 */

void test_raspberry_api_init_null_pin_control(void) {
    enum RaspberryReturnCode rc = raspberry_api_init(NULL, RASPBERRY_CONTROL_PIN_STATE_ON);

    TEST_ASSERT_EQUAL_MESSAGE(RASPBERRY_RC_ERROR, rc, "Init should fail if pin_control is NULL");
    TEST_ASSERT_EQUAL_MESSAGE(RASPBERRY_CONTROL_PIN_STATE_UNKNOWN, raspberry_handler.current_pin_state, "The current pin state is unknown as it is not possible to set an initial state through the callback");
}

/*! \} */

int main(void) {
    UNITY_BEGIN();

    /*!
     * \addtogroup rasp_api_init
     * \{
     */

    RUN_TEST(test_raspberry_api_init_null_pin_control);

    /*! \} */

    return UNITY_END();
}

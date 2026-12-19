#include <string.h>

#include "temperatures-api.h"
#include "inverters-api.h"
#include "eagletrt.h"

EAGLETRT_STATIC struct TemperaturesHandler temperatures_handler;

enum TemperaturesReturnCode temperatures_api_init(void) {
    memset(&temperatures_handler, 0, sizeof(temperatures_handler));

    return TEMPERATURES_RC_OK;
}

enum TemperaturesReturnCode temperatures_api_update(enum TemperaturesName temperature_name, float temperature_value) {
    if (temperature_name >= TEMPERATURES_NAME_COUNT) {
        return TEMPERATURES_RC_ERROR;
    }

    temperatures_handler.temperatures[temperature_name] = temperature_value;

    return TEMPERATURES_RC_OK;
}

enum TemperaturesReturnCode temperatures_api_get(float temperatures[TEMPERATURES_NAME_COUNT]) {
    for (enum EphorusWheel wheel = EPHORUS_WHEEL_FRONT_LEFT; wheel < EPHORUS_WHEEL_COUNT; wheel++) {
        const struct EphorusWheelTelemetry *telemetry = inverters_api_get_wheel_telemetry(wheel);

        if (telemetry == NULL) {
            return TEMPERATURES_RC_ERROR;
        }

        temperatures[wheel + TEMPERATURES_NAME_MOTOR1] = telemetry->temp_motor_c;
        temperatures[wheel + TEMPERATURES_NAME_INVERTER1] = telemetry->temp_switches_c;
    }

    return TEMPERATURES_RC_OK;
}

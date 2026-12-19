/*!
 * \file can-sender-api.c
 * \date 2026-12-12
 * \authors Thomas Moretti [majorfrost173@gmail.com]
 *
 * \brief Implementation of the CAN sender module.
 */

#include <string.h>
#include <time.h>

#include "can-sender-api.h"
#include "ecu-fsm-api.h"
#include "ecu-version.h"
#include "inverters-api.h"
#include "shutdown-api.h"
#include "tsac-api.h"
#include "temperatures-api.h"

/*! \brief Internal state of the CAN sender module. */
EAGLETRT_STATIC struct CanSenderHandler can_sender_handler;

/*!
 * \brief Clear a primary network message, preserving its frame identifier.
 *
 * \param[in, out] message Message to reset.
 */
EAGLETRT_STATIC void prv_can_sender_reset_message_primary(struct CanSenderPrimaryMessage *message) {
    const enum CanPrimaryMessageFrameId id = message->id;

    memset(message, 0, sizeof(*message));
    message->id = id;
}

/*!
 * \brief Clear a secondary network message, preserving its frame identifier.
 *
 * \param[in, out] message Message to reset.
 */
EAGLETRT_STATIC void prv_can_sender_reset_message_secondary(struct CanSenderSecondaryMessage *message) {
    const enum CanSecondaryMessageFrameId id = message->id;

    memset(message, 0, sizeof(*message));
    message->id = id;
}

/*!
 * \brief Clear an inverters network message, preserving its frame identifier.
 *
 * \param[in, out] message Message to reset.
 */
EAGLETRT_STATIC void prv_can_sender_reset_message_inverters(struct CanSenderInvertersMessage *message) {
    const enum CanInvertersMessageFrameId id = message->id;

    memset(message, 0, sizeof(*message));
    message->id = id;
}

/*!
 * \brief Clear a message according to its network, preserving network and frame identifier.
 *
 * \details Messages with an unknown network are left unchanged.
 *
 * \param[in, out] message Message to reset.
 */
EAGLETRT_STATIC void prv_can_sender_reset_message(struct CanSenderMessage *message) {
    const enum CanCommunicationNetwork network = message->network;

    switch (message->network) {
        case CAN_COMMUNICATION_NETWORK_PRIMARY:
            prv_can_sender_reset_message_primary(&message->primary);
            break;

        case CAN_COMMUNICATION_NETWORK_SECONDARY:
            prv_can_sender_reset_message_secondary(&message->secondary);
            break;

        case CAN_COMMUNICATION_NETWORK_INVERTER:
            prv_can_sender_reset_message_inverters(&message->inverters);
            break;

        default:
            break;
    }

    message->network = network;
}

/*!
 * \brief Fill the ECU FSM message.
 *
 * \details The mission is currently always set to manual.
 *
 * \param[out] message Message whose payload is filled.
 *
 * \retval CAN_SENDER_RC_OK The payload has been filled.
 */
EAGLETRT_STATIC enum CanSenderReturnCode prv_can_sender_api_get_ecu_fsm_message(struct CanSenderPrimaryMessage *message) {
    struct CanPrimaryEcufsm *payload = &message->payload.ecufsm;

    payload->as_status = ecu_fsm_api_get_info().as_status;
    payload->kraken_status = ecu_fsm_api_get_info().kraken_status;
    payload->mission = CAN_PRIMARY_AS_MISSIONS_MANUAL; // always set to manual for now

    return CAN_SENDER_RC_OK;
}

/*!
 * \brief Fill the ECU version message.
 *
 * \param[out] message Message whose payload is filled.
 *
 * \retval CAN_SENDER_RC_OK The payload has been filled.
 */
EAGLETRT_STATIC enum CanSenderReturnCode prv_can_sender_api_get_ecu_version_message(struct CanSenderPrimaryMessage *message) {
    struct CanPrimaryEcuversion *payload = &message->payload.ecuversion;

    payload->major = ECU_VERSION_MAJOR;
    payload->minor = ECU_VERSION_MINOR;
    payload->patch = ECU_VERSION_PATCH;

    return CAN_SENDER_RC_OK;
}

/*!
 * \brief Fill the ECU version info message with build time, commit hash and dirty flag.
 *
 * \param[out] message Message whose payload is filled.
 *
 * \retval CAN_SENDER_RC_OK The payload has been filled.
 */
EAGLETRT_STATIC enum CanSenderReturnCode prv_can_sender_api_get_ecu_version_info_message(struct CanSenderPrimaryMessage *message) {
    struct CanPrimaryEcuversioninfo *payload = &message->payload.ecuversioninfo;

    payload->build_time = can_sender_handler.build_time;
    payload->commit_hash = ECU_VERSION_COMMIT_HASH;
    payload->dirty = ECU_VERSION_DIRTY;

    return CAN_SENDER_RC_OK;
}

/*!
 * \brief Fill the CAN library version message.
 *
 * \param[out] message Message whose payload is filled.
 *
 * \retval CAN_SENDER_RC_OK The payload has been filled.
 */
EAGLETRT_STATIC enum CanSenderReturnCode prv_can_sender_api_get_ecu_libcan_version_message(struct CanSenderPrimaryMessage *message) {
    struct CanPrimaryEculibcanversion *payload = &message->payload.eculibcanversion;

    payload->major = can_version_major;
    payload->minor = can_version_minor;
    payload->patch = can_version_patch;

    return CAN_SENDER_RC_OK;
}

/*!
 * \brief Fill the CAN library version info message.
 *
 * \note Commit hash and dirty status are placeholders until they become available.
 *
 * \param[out] message Message whose payload is filled.
 *
 * \retval CAN_SENDER_RC_OK The payload has been filled.
 */
EAGLETRT_STATIC enum CanSenderReturnCode prv_can_sender_api_get_ecu_libcan_version_info_message(struct CanSenderPrimaryMessage *message) {
    struct CanPrimaryEculibcanversioninfo *payload = &message->payload.eculibcanversioninfo;

    // TODO: make commit hash and dirty status meaningful once they are available
    payload->commit_hash = 0U;
    payload->dirty = false;
    payload->generation_time = can_generation_time;

    return CAN_SENDER_RC_OK;
}

/*!
 * \brief Fill the motor temperature message.
 *
 * \param[out] message Message whose payload is filled.
 *
 * \retval CAN_SENDER_RC_OK Always returned.
 */
EAGLETRT_STATIC enum CanSenderReturnCode prv_can_sender_api_get_motor_temperature_message(struct CanSenderPrimaryMessage *message) {
    struct CanPrimaryMotortemperature *payload = &message->payload.motortemperature;

    float temperatures[TEMPERATURES_NAME_COUNT] = { 0 };
    EAGLETRT_API_UNUSED(temperatures_api_get(temperatures));

    payload->temperature_fl = temperatures[TEMPERATURES_NAME_MOTOR1];
    payload->temperature_fr = temperatures[TEMPERATURES_NAME_MOTOR2];
    payload->temperature_rl = temperatures[TEMPERATURES_NAME_MOTOR3];
    payload->temperature_rr = temperatures[TEMPERATURES_NAME_MOTOR4];

    return CAN_SENDER_RC_OK;
}

/*!
 * \brief Fill the inverter temperature message.
 *
 * \param[out] message Message whose payload is filled.
 *
 * \retval CAN_SENDER_RC_OK Always returned.
 */
EAGLETRT_STATIC enum CanSenderReturnCode prv_can_sender_api_get_inverter_temperature_message(struct CanSenderPrimaryMessage *message) {
    struct CanPrimaryInvertertemperature *payload = &message->payload.invertertemperature;

    float temperatures[TEMPERATURES_NAME_COUNT] = { 0 };
    EAGLETRT_API_UNUSED(temperatures_api_get(temperatures));

    payload->temperature_fl = temperatures[TEMPERATURES_NAME_INVERTER1];
    payload->temperature_fr = temperatures[TEMPERATURES_NAME_INVERTER2];
    payload->temperature_rl = temperatures[TEMPERATURES_NAME_INVERTER3];
    payload->temperature_rr = temperatures[TEMPERATURES_NAME_INVERTER4];

    return CAN_SENDER_RC_OK;
}

/*!
 * \brief Fill the inverter telemetry message.
 *
 * \param[out] message Message whose payload is filled.
 *
 * \retval CAN_SENDER_RC_OK Always returned.
 */
EAGLETRT_STATIC enum CanSenderReturnCode prv_can_sender_api_get_inverter_telemetry_message(struct CanSenderPrimaryMessage *message) {
    struct CanPrimaryInvertertelemetry *payload = &message->payload.invertertelemetry;

    const struct EphorusGeneralTelemetry *telemetry = inverters_api_get_general_telemetry();
    const struct EphorusWheelTelemetry *front_left = inverters_api_get_wheel_telemetry(EPHORUS_WHEEL_FRONT_LEFT);
    const struct EphorusWheelTelemetry *front_right = inverters_api_get_wheel_telemetry(EPHORUS_WHEEL_FRONT_RIGHT);
    const struct EphorusWheelTelemetry *rear_left = inverters_api_get_wheel_telemetry(EPHORUS_WHEEL_REAR_LEFT);
    const struct EphorusWheelTelemetry *rear_right = inverters_api_get_wheel_telemetry(EPHORUS_WHEEL_REAR_RIGHT);

    payload->control_enable = telemetry->enable_mirror;
    // For now just send the DC link voltage between the first two wheels
    payload->dc_link = telemetry->dclink_voltage_12_v;
    payload->inverter1_status = (enum CanPrimaryInverterStatus)front_left->state;
    payload->inverter2_status = (enum CanPrimaryInverterStatus)front_right->state;
    payload->inverter3_status = (enum CanPrimaryInverterStatus)rear_left->state;
    payload->inverter4_status = (enum CanPrimaryInverterStatus)rear_right->state;

    return CAN_SENDER_RC_OK;
}

/*!
 * \brief Fill the ECU's requested torque message.
 *
 * \param[out] message Message whose payload is filled.
 *
 * \retval CAN_SENDER_RC_OK Always returned.
 */
EAGLETRT_STATIC enum CanSenderReturnCode prv_can_sender_api_get_ecu_torque_requested_message(struct CanSenderPrimaryMessage *message) {
    struct CanPrimaryEcutorquerequested *payload = &message->payload.ecutorquerequested;

    payload->torque_fl = inverters_api_get_wheel_cutoff_torque(EPHORUS_WHEEL_FRONT_LEFT);
    payload->torque_fr = inverters_api_get_wheel_cutoff_torque(EPHORUS_WHEEL_FRONT_RIGHT);
    payload->torque_rl = inverters_api_get_wheel_cutoff_torque(EPHORUS_WHEEL_REAR_LEFT);
    payload->torque_rr = inverters_api_get_wheel_cutoff_torque(EPHORUS_WHEEL_REAR_RIGHT);

    return CAN_SENDER_RC_OK;
}

/*!
 * \brief Fill the motors' torque readings message.
 *
 * \param[out] message Message whose payload is filled.
 *
 * \retval CAN_SENDER_RC_OK Always returned.
 */
EAGLETRT_STATIC enum CanSenderReturnCode prv_can_sender_api_get_motor_torque_readings_message(struct CanSenderPrimaryMessage *message) {
    struct CanPrimaryMotortorquereadings *payload = &message->payload.motortorquereadings;

    const struct EphorusWheelTelemetry *front_left = inverters_api_get_wheel_telemetry(EPHORUS_WHEEL_FRONT_LEFT);
    const struct EphorusWheelTelemetry *front_right = inverters_api_get_wheel_telemetry(EPHORUS_WHEEL_FRONT_RIGHT);
    const struct EphorusWheelTelemetry *rear_left = inverters_api_get_wheel_telemetry(EPHORUS_WHEEL_REAR_LEFT);
    const struct EphorusWheelTelemetry *rear_right = inverters_api_get_wheel_telemetry(EPHORUS_WHEEL_REAR_RIGHT);

    payload->torque_fl = front_left->torque_nm;
    payload->torque_fr = front_right->torque_nm;
    payload->torque_rl = rear_left->torque_nm;
    payload->torque_rr = rear_right->torque_nm;

    return CAN_SENDER_RC_OK;
}

/*!
 * \brief Fill the motors' speed message.
 *
 * \param[out] message Message whose payload is filled.
 *
 * \retval CAN_SENDER_RC_OK Always returned.
 */
EAGLETRT_STATIC enum CanSenderReturnCode prv_can_sender_api_get_motor_speed_message(struct CanSenderPrimaryMessage *message) {
    struct CanPrimaryMotorspeed *payload = &message->payload.motorspeed;

    const struct EphorusWheelTelemetry *front_left = inverters_api_get_wheel_telemetry(EPHORUS_WHEEL_FRONT_LEFT);
    const struct EphorusWheelTelemetry *front_right = inverters_api_get_wheel_telemetry(EPHORUS_WHEEL_FRONT_RIGHT);
    const struct EphorusWheelTelemetry *rear_left = inverters_api_get_wheel_telemetry(EPHORUS_WHEEL_REAR_LEFT);
    const struct EphorusWheelTelemetry *rear_right = inverters_api_get_wheel_telemetry(EPHORUS_WHEEL_REAR_RIGHT);

    payload->speed_fl = front_left->speed_rpm;
    payload->speed_fr = front_right->speed_rpm;
    payload->speed_rl = rear_left->speed_rpm;
    payload->speed_rr = rear_right->speed_rpm;

    return CAN_SENDER_RC_OK;
}

/*!
 * \brief Fill the BMS set message with the tractive system state to require.
 *
 * \param[out] message Message whose payload is filled.
 *
 * \retval CAN_SENDER_RC_OK The payload has been filled.
 */
EAGLETRT_STATIC enum CanSenderReturnCode prv_can_sender_api_get_bms_set_message(struct CanSenderPrimaryMessage *message) {
    struct CanPrimaryBmsset *payload = &message->payload.bmsset;

    payload->status = tsac_api_get_ts_state_to_require();

    return CAN_SENDER_RC_OK;
}

/*!
 * \brief Fill the shutdown message with the voltages before and after the ECU.
 *
 * \param[out] message Message whose payload is filled.
 *
 * \retval CAN_SENDER_RC_OK The payload has been filled.
 */
EAGLETRT_STATIC enum CanSenderReturnCode prv_can_sender_api_get_shutdown_ecu_message(struct CanSenderPrimaryMessage *message) {
    struct CanPrimaryShutdownecu *payload = &message->payload.shutdownecu;

    payload->voltage_in = shutdown_api_get_voltage(SHUTDOWN_NAME_BEFORE_ECU);
    payload->voltage_out = shutdown_api_get_voltage(SHUTDOWN_NAME_AFTER_ECU);

    return CAN_SENDER_RC_OK;
}

enum CanSenderReturnCode can_sender_api_init(void) {
    memset(&can_sender_handler, 0, sizeof(can_sender_handler));

    // __DATE__ and __TIME__ are in the local time of the build machine, mktime treats them as the local time of the target
    struct tm time = { 0 };
    if (strptime(__DATE__ " " __TIME__, "%b %d %Y %H:%M:%S", &time) != NULL) {
        const time_t build_time = mktime(&time);
        can_sender_handler.build_time = (build_time < 0) ? 0U : (uint32_t)build_time;
    }

    return CAN_SENDER_RC_OK;
}

enum CanSenderReturnCode can_sender_api_get_message(enum CanSenderMessageId message_id, struct CanSenderMessage *message) {
    if (message == NULL) {
        return CAN_SENDER_RC_NULL_POINTER;
    }

    prv_can_sender_reset_message(message);

    switch (message->network) {
        case CAN_COMMUNICATION_NETWORK_PRIMARY: {
            struct CanSenderPrimaryMessage *primary_message = &message->primary;

            switch (message_id) {
                case CAN_SENDER_MESSAGE_ECU_FSM:
                    return prv_can_sender_api_get_ecu_fsm_message(primary_message);

                case CAN_SENDER_MESSAGE_ECU_VERSION:
                    return prv_can_sender_api_get_ecu_version_message(primary_message);

                case CAN_SENDER_MESSAGE_ECU_VERSION_INFO:
                    return prv_can_sender_api_get_ecu_version_info_message(primary_message);

                case CAN_SENDER_MESSAGE_ECU_LIBCAN_VERSION:
                    return prv_can_sender_api_get_ecu_libcan_version_message(primary_message);

                case CAN_SENDER_MESSAGE_ECU_LIBCAN_VERSION_INFO:
                    return prv_can_sender_api_get_ecu_libcan_version_info_message(primary_message);

                case CAN_SENDER_MESSAGE_MOTOR_TEMPERATURE:
                    return prv_can_sender_api_get_motor_temperature_message(primary_message);

                case CAN_SENDER_MESSAGE_INVERTER_TEMPERATURE:
                    return prv_can_sender_api_get_inverter_temperature_message(primary_message);

                case CAN_SENDER_MESSAGE_BMS_SET:
                    return prv_can_sender_api_get_bms_set_message(primary_message);

                case CAN_SENDER_MESSAGE_SHUTDOWN_ECU:
                    return prv_can_sender_api_get_shutdown_ecu_message(primary_message);

                case CAN_SENDER_MESSAGE_INVERTER_TELEMETRY:
                    return prv_can_sender_api_get_inverter_telemetry_message(primary_message);

                case CAN_SENDER_MESSAGE_ECU_TORQUE_REQUESTED:
                    return prv_can_sender_api_get_ecu_torque_requested_message(primary_message);

                case CAN_SENDER_MESSAGE_MOTOR_TORQUE_READINGS:
                    return prv_can_sender_api_get_motor_torque_readings_message(primary_message);

                case CAN_SENDER_MESSAGE_MOTOR_SPEED:
                    return prv_can_sender_api_get_motor_speed_message(primary_message);

                default:
                    return CAN_SENDER_RC_INVALID_MESSAGE;
            }
        }
        default:
            return CAN_SENDER_RC_INVALID_NETWORK;
    }
}

/*!
 * \file can-sender-api.c
 * \date 2026-12-12
 * \authors Thomas Moretti [majorfrost173@gmail.com]
 *
 * \brief Implementation of the CAN sender module.
 */

#include <string.h>

#include "can-sender-api.h"
#include "ecu-fsm-api.h"
#include "ecu-version.h"
#include "inverters-api.h"
#include "shutdown-api.h"
#include "tsac-api.h"
#include "temperatures-api.h"
#include "controls-api.h"
#include "can-communication-api.h"
#include "can-primary-api.h"
#include "can-secondary-api.h"
#include "can-inverters-api.h"

/*!
 * \brief Message to be sent on the primary CAN network.
 */
struct CanSenderPrimaryMessage {
    enum CanPrimaryMessageFrameId id; /*!< CAN frame identifier */
    union CanPrimaryMessage payload;  /*!< Payload of the message */
};

/*!
 * \brief Message to be sent on the secondary CAN network.
 */
struct CanSenderSecondaryMessage {
    enum CanSecondaryMessageFrameId id; /*!< CAN frame identifier */
    union CanSecondaryMessage payload;  /*!< Payload of the message */
};

/*!
 * \brief Message to be sent on the inverters CAN network.
 */
struct CanSenderInvertersMessage {
    enum CanInvertersMessageFrameId id; /*!< CAN frame identifier */
    union CanInvertersMessage payload;  /*!< Payload of the message */
};

/*!
 * \brief Fills the payload of a primary network message.
 *
 * \param[out] primary_message Message whose payload is filled.
 *
 * \return The result of the build.
 */
typedef enum CanSenderReturnCode (*can_sender_build_primary_message_callback)(struct CanSenderPrimaryMessage *primary_message);

/*!
 * \brief Fills the payload of a secondary network message.
 *
 * \param[out] secondary_message Message whose payload is filled.
 *
 * \return The result of the build.
 */
typedef enum CanSenderReturnCode (*can_sender_build_secondary_message_callback)(struct CanSenderSecondaryMessage *secondary_message);

/*!
 * \brief Fills the payload of an inverters network message.
 *
 * \param[out] inverters_message Message whose payload is filled.
 *
 * \return The result of the build.
 */
typedef enum CanSenderReturnCode (*can_sender_build_inverters_message_callback)(struct CanSenderInvertersMessage *inverters_message);

/*!
 * \brief Network of a message and the builder that fills its payload.
 */
struct CanSenderRoute {
    union {
        can_sender_build_primary_message_callback primary_builder;     /*!< Valid for the primary network */
        can_sender_build_secondary_message_callback secondary_builder; /*!< Valid for the secondary network */
        can_sender_build_inverters_message_callback inverters_builder; /*!< Valid for the inverters network */
    }; /*!< Builder of the message, selected by the network */
    enum CanCommunicationNetwork network; /*!< CAN network of the message */
};

/*!
 * \brief Generic message for any of the CAN networks.
 *
 * \details The route network selects which member of the message union is valid.
 */
struct CanSenderMessage {
    union {
        struct CanSenderPrimaryMessage primary;     /*!< Valid for the primary network */
        struct CanSenderSecondaryMessage secondary; /*!< Valid for the secondary network */
        struct CanSenderInvertersMessage inverters; /*!< Valid for the inverters network */
    }; /*!< Network specific message */
    struct CanSenderRoute route; /*!< Network and builder of the message */
};

/*!
 * \brief Clear the payload of a message according to its network.
 *
 * \details The frame identifier and route are preserved. Messages with an unknown network are left unchanged.
 *
 * \param[in, out] message Message to reset.
 */
EAGLETRT_STATIC void prv_can_sender_reset_message_payload(struct CanSenderMessage *message) {
    switch (message->route.network) {
        case CAN_COMMUNICATION_NETWORK_PRIMARY:
            memset(&message->primary.payload, 0, sizeof(message->primary.payload));
            break;

        case CAN_COMMUNICATION_NETWORK_SECONDARY:
            memset(&message->secondary.payload, 0, sizeof(message->secondary.payload));
            break;

        case CAN_COMMUNICATION_NETWORK_INVERTER:
            memset(&message->inverters.payload, 0, sizeof(message->inverters.payload));
            break;

        default:
            break;
    }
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
EAGLETRT_STATIC enum CanSenderReturnCode prv_can_sender_build_ecu_fsm_message(struct CanSenderPrimaryMessage *message) {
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
EAGLETRT_STATIC enum CanSenderReturnCode prv_can_sender_build_ecu_version_message(struct CanSenderPrimaryMessage *message) {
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
EAGLETRT_STATIC enum CanSenderReturnCode prv_can_sender_build_ecu_version_info_message(struct CanSenderPrimaryMessage *message) {
    struct CanPrimaryEcuversioninfo *payload = &message->payload.ecuversioninfo;

    payload->build_time = ECU_BUILD_TIME;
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
EAGLETRT_STATIC enum CanSenderReturnCode prv_can_sender_build_ecu_libcan_version_message(struct CanSenderPrimaryMessage *message) {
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
EAGLETRT_STATIC enum CanSenderReturnCode prv_can_sender_build_ecu_libcan_version_info_message(struct CanSenderPrimaryMessage *message) {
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
EAGLETRT_STATIC enum CanSenderReturnCode prv_can_sender_build_motor_temperature_message(struct CanSenderPrimaryMessage *message) {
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
EAGLETRT_STATIC enum CanSenderReturnCode prv_can_sender_build_inverter_temperature_message(struct CanSenderPrimaryMessage *message) {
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
EAGLETRT_STATIC enum CanSenderReturnCode prv_can_sender_build_inverter_telemetry_message(struct CanSenderPrimaryMessage *message) {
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
EAGLETRT_STATIC enum CanSenderReturnCode prv_can_sender_build_ecu_torque_requested_message(struct CanSenderPrimaryMessage *message) {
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
EAGLETRT_STATIC enum CanSenderReturnCode prv_can_sender_build_motor_torque_readings_message(struct CanSenderPrimaryMessage *message) {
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
EAGLETRT_STATIC enum CanSenderReturnCode prv_can_sender_build_motor_speed_message(struct CanSenderPrimaryMessage *message) {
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
EAGLETRT_STATIC enum CanSenderReturnCode prv_can_sender_build_bms_set_message(struct CanSenderPrimaryMessage *message) {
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
EAGLETRT_STATIC enum CanSenderReturnCode prv_can_sender_build_shutdown_ecu_message(struct CanSenderPrimaryMessage *message) {
    struct CanPrimaryShutdownecu *payload = &message->payload.shutdownecu;

    payload->voltage_in = shutdown_api_get_voltage(SHUTDOWN_NAME_BEFORE_ECU);
    payload->voltage_out = shutdown_api_get_voltage(SHUTDOWN_NAME_AFTER_ECU);

    return CAN_SENDER_RC_OK;
}

/*!
 * \brief Fill the control maps message with the control values.
 *
 * \param[out] message Message whose payload is filled.
 *
 * \retval CAN_SENDER_RC_OK The payload has been filled.
 */
EAGLETRT_STATIC enum CanSenderReturnCode prv_can_sender_build_control_maps_message(struct CanSenderPrimaryMessage *message) {
    struct CanPrimaryControlmaps *payload = &message->payload.controlmaps;

    payload->power = controls_api_get_control_level(CONTROLS_LEVEL_POWER);
    payload->regen = controls_api_get_control_level(CONTROLS_LEVEL_REGEN);
    payload->torque_vectoring = controls_api_get_control_level(CONTROLS_LEVEL_TORQUE_VECTORING);
    payload->slip = controls_api_get_slip_control();

    return CAN_SENDER_RC_OK;
}

/*!
 * \brief Initialize the template of a primary network message.
 *
 * \param sender_id Identifier of the message in CanSenderMessageId.
 * \param frame_id CAN frame identifier.
 * \param builder The function that fills the payload.
 */
#define PRIMARY_MESSAGE(sender_id, frame_id, builder)     \
    [(sender_id)] = {                                     \
        .primary.id = (frame_id),                         \
        .route = {                                        \
            .primary_builder = (builder),                 \
            .network = CAN_COMMUNICATION_NETWORK_PRIMARY, \
        },                                                \
    }

/*!
 * \brief Initialize the template of a secondary network message.
 *
 * \param sender_id Identifier of the message in CanSenderMessageId.
 * \param frame_id CAN frame identifier.
 * \param builder The function that fills the payload.
 */
#define SECONDARY_MESSAGE(sender_id, frame_id, builder)     \
    [(sender_id)] = {                                       \
        .secondary.id = (frame_id),                         \
        .route = {                                          \
            .secondary_builder = (builder),                 \
            .network = CAN_COMMUNICATION_NETWORK_SECONDARY, \
        },                                                  \
    }

/*!
 * \brief Initialize the template of an inverters network message.
 *
 * \param sender_id Identifier of the message in CanSenderMessageId.
 * \param frame_id CAN frame identifier.
 * \param builder The function that fills the payload.
 */
#define INVERTERS_MESSAGE(sender_id, frame_id, builder)    \
    [(sender_id)] = {                                      \
        .inverters.id = (frame_id),                        \
        .route = {                                         \
            .inverters_builder = (builder),                \
            .network = CAN_COMMUNICATION_NETWORK_INVERTER, \
        },                                                 \
    }

/*!
 * \brief Every message sent by the ECU, indexed by CanSenderMessageId.
 *
 * \details Holds the frame identifier and route of each message, and the payload of its last build.
 */
EAGLETRT_STATIC struct CanSenderMessage prv_can_sender_message_table[CAN_SENDER_MESSAGE_COUNT] = {
    // clang-format off
    PRIMARY_MESSAGE(CAN_SENDER_MESSAGE_ECU_FSM,                 CAN_PRIMARY_MESSAGE_FRAME_ID_ECUFSM,               prv_can_sender_build_ecu_fsm_message),
    PRIMARY_MESSAGE(CAN_SENDER_MESSAGE_ECU_VERSION,             CAN_PRIMARY_MESSAGE_FRAME_ID_ECUVERSION,           prv_can_sender_build_ecu_version_message),
    PRIMARY_MESSAGE(CAN_SENDER_MESSAGE_ECU_VERSION_INFO,        CAN_PRIMARY_MESSAGE_FRAME_ID_ECUVERSIONINFO,       prv_can_sender_build_ecu_version_info_message),
    PRIMARY_MESSAGE(CAN_SENDER_MESSAGE_ECU_LIBCAN_VERSION,      CAN_PRIMARY_MESSAGE_FRAME_ID_ECULIBCANVERSION,     prv_can_sender_build_ecu_libcan_version_message),
    PRIMARY_MESSAGE(CAN_SENDER_MESSAGE_ECU_LIBCAN_VERSION_INFO, CAN_PRIMARY_MESSAGE_FRAME_ID_ECULIBCANVERSIONINFO, prv_can_sender_build_ecu_libcan_version_info_message),
    PRIMARY_MESSAGE(CAN_SENDER_MESSAGE_MOTOR_TEMPERATURE,       CAN_PRIMARY_MESSAGE_FRAME_ID_MOTORTEMPERATURE,     prv_can_sender_build_motor_temperature_message),
    PRIMARY_MESSAGE(CAN_SENDER_MESSAGE_INVERTER_TEMPERATURE,    CAN_PRIMARY_MESSAGE_FRAME_ID_INVERTERTEMPERATURE,  prv_can_sender_build_inverter_temperature_message),
    PRIMARY_MESSAGE(CAN_SENDER_MESSAGE_BMS_SET,                 CAN_PRIMARY_MESSAGE_FRAME_ID_BMSSET,               prv_can_sender_build_bms_set_message),
    PRIMARY_MESSAGE(CAN_SENDER_MESSAGE_SHUTDOWN_ECU,            CAN_PRIMARY_MESSAGE_FRAME_ID_SHUTDOWNECU,          prv_can_sender_build_shutdown_ecu_message),
    PRIMARY_MESSAGE(CAN_SENDER_MESSAGE_INVERTER_TELEMETRY,      CAN_PRIMARY_MESSAGE_FRAME_ID_INVERTERTELEMETRY,    prv_can_sender_build_inverter_telemetry_message),
    PRIMARY_MESSAGE(CAN_SENDER_MESSAGE_ECU_TORQUE_REQUESTED,    CAN_PRIMARY_MESSAGE_FRAME_ID_ECUTORQUEREQUESTED,   prv_can_sender_build_ecu_torque_requested_message),
    PRIMARY_MESSAGE(CAN_SENDER_MESSAGE_MOTOR_TORQUE_READINGS,   CAN_PRIMARY_MESSAGE_FRAME_ID_MOTORTORQUEREADINGS,  prv_can_sender_build_motor_torque_readings_message),
    PRIMARY_MESSAGE(CAN_SENDER_MESSAGE_MOTOR_SPEED,             CAN_PRIMARY_MESSAGE_FRAME_ID_MOTORSPEED,           prv_can_sender_build_motor_speed_message),
    PRIMARY_MESSAGE(CAN_SENDER_MESSAGE_CONTROL_MAPS,            CAN_PRIMARY_MESSAGE_FRAME_ID_CONTROLMAPS,          prv_can_sender_build_control_maps_message),
    // clang-format on
};

#undef PRIMARY_MESSAGE
#undef SECONDARY_MESSAGE
#undef INVERTERS_MESSAGE

/*!
 * \brief Serialize a primary network message and add it to the transmission queue.
 *
 * \param[in] message Message to send.
 *
 * \retval CAN_SENDER_RC_OK The frame has been queued.
 * \retval CAN_SENDER_RC_ERROR The payload cannot be serialized or the frame cannot be queued.
 */
EAGLETRT_STATIC enum CanSenderReturnCode prv_can_sender_send_primary(struct CanSenderPrimaryMessage *message) {
    struct CanCommunicationFrame frame = { .id = (uint32_t)message->id };

    const int8_t length = can_primary_api_serialize_from_id(message->id, &message->payload, frame.data);

    if (length < 0 || length > (int8_t)CAN_COMMUNICATION_FRAME_DATA_SIZE) {
        return CAN_SENDER_RC_ERROR;
    }

    frame.length = (uint8_t)length;

    if (can_communication_api_add_to_tx(CAN_COMMUNICATION_NETWORK_PRIMARY, &frame) != CAN_COMMUNICATION_RC_OK) {
        return CAN_SENDER_RC_ERROR;
    }

    return CAN_SENDER_RC_OK;
}

/*!
 * \brief Serialize a secondary network message and add it to the transmission queue.
 *
 * \param[in] message Message to send.
 *
 * \retval CAN_SENDER_RC_OK The frame has been queued.
 * \retval CAN_SENDER_RC_ERROR The payload cannot be serialized or the frame cannot be queued.
 */
EAGLETRT_STATIC enum CanSenderReturnCode prv_can_sender_send_secondary(struct CanSenderSecondaryMessage *message) {
    struct CanCommunicationFrame frame = { .id = (uint32_t)message->id };

    const int8_t length = can_secondary_api_serialize_from_id(message->id, &message->payload, frame.data);

    if (length < 0 || length > (int8_t)CAN_COMMUNICATION_FRAME_DATA_SIZE) {
        return CAN_SENDER_RC_ERROR;
    }

    frame.length = (uint8_t)length;

    if (can_communication_api_add_to_tx(CAN_COMMUNICATION_NETWORK_SECONDARY, &frame) != CAN_COMMUNICATION_RC_OK) {
        return CAN_SENDER_RC_ERROR;
    }

    return CAN_SENDER_RC_OK;
}

/*!
 * \brief Serialize an inverters network message and add it to the transmission queue.
 *
 * \param[in] message Message to send.
 *
 * \retval CAN_SENDER_RC_OK The frame has been queued.
 * \retval CAN_SENDER_RC_ERROR The payload cannot be serialized or the frame cannot be queued.
 */
EAGLETRT_STATIC enum CanSenderReturnCode prv_can_sender_send_inverters(struct CanSenderInvertersMessage *message) {
    struct CanCommunicationFrame frame = { .id = (uint32_t)message->id };

    const int8_t length = can_inverters_api_serialize_from_id(message->id, &message->payload, frame.data);

    if (length < 0 || length > (int8_t)CAN_COMMUNICATION_FRAME_DATA_SIZE) {
        return CAN_SENDER_RC_ERROR;
    }

    frame.length = (uint8_t)length;

    if (can_communication_api_add_to_tx(CAN_COMMUNICATION_NETWORK_INVERTER, &frame) != CAN_COMMUNICATION_RC_OK) {
        return CAN_SENDER_RC_ERROR;
    }

    return CAN_SENDER_RC_OK;
}

/*!
 * \brief Clear the payload of a message and fill it with the current data.
 *
 * \param[in, out] message Message to build.
 *
 * \retval CAN_SENDER_RC_OK The message has been built.
 * \retval CAN_SENDER_RC_NULL_POINTER The message has no builder.
 * \retval CAN_SENDER_RC_INVALID_NETWORK The network of the message is not supported.
 * \return Any other code returned by the builder.
 */
EAGLETRT_STATIC enum CanSenderReturnCode prv_can_sender_build_message(struct CanSenderMessage *message) {
    prv_can_sender_reset_message_payload(message);

    switch (message->route.network) {
        case CAN_COMMUNICATION_NETWORK_PRIMARY: {
            if (message->route.primary_builder == NULL) {
                return CAN_SENDER_RC_NULL_POINTER;
            }

            struct CanSenderPrimaryMessage *primary_message = &message->primary;

            return message->route.primary_builder(primary_message);
        }

        case CAN_COMMUNICATION_NETWORK_SECONDARY: {
            if (message->route.secondary_builder == NULL) {
                return CAN_SENDER_RC_NULL_POINTER;
            }

            struct CanSenderSecondaryMessage *secondary_message = &message->secondary;

            return message->route.secondary_builder(secondary_message);
        }

        case CAN_COMMUNICATION_NETWORK_INVERTER: {
            if (message->route.inverters_builder == NULL) {
                return CAN_SENDER_RC_NULL_POINTER;
            }

            struct CanSenderInvertersMessage *inverters_message = &message->inverters;

            return message->route.inverters_builder(inverters_message);
        }

        default:
            return CAN_SENDER_RC_INVALID_NETWORK;
    }
}

enum CanSenderReturnCode can_sender_api_send_message(enum CanSenderMessageId message_id) {
    if (message_id >= CAN_SENDER_MESSAGE_COUNT) {
        return CAN_SENDER_RC_INVALID_MESSAGE;
    }

    struct CanSenderMessage *message = &prv_can_sender_message_table[message_id];

    const enum CanSenderReturnCode build_rc = prv_can_sender_build_message(message);

    if (build_rc != CAN_SENDER_RC_OK) {
        return build_rc;
    }

    switch (message->route.network) {
        case CAN_COMMUNICATION_NETWORK_PRIMARY: {
            return prv_can_sender_send_primary(&message->primary);
        }
        case CAN_COMMUNICATION_NETWORK_SECONDARY: {
            return prv_can_sender_send_secondary(&message->secondary);
        }
        case CAN_COMMUNICATION_NETWORK_INVERTER: {
            return prv_can_sender_send_inverters(&message->inverters);
        }
        default:
            return CAN_SENDER_RC_INVALID_NETWORK;
    }
}

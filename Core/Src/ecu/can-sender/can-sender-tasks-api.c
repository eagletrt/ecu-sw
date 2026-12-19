/*!
 * \file can-sender-tasks-api.c
 * \date 2026-12-12
 * \authors Thomas Moretti [majorfrost173@gmail.com]
 *
 * \brief Implementation of the CAN sender tasks module.
 */

#include "can-sender-tasks-api.h"
#include "can-primary-api.h"
#include "can-secondary-api.h"
#include "can-inverters-api.h"
#include "can-communication-api.h"
#include "tasks-api.h"

static_assert(CAN_SENDER_MESSAGE_COUNT <= TASKS_MAX_COUNT, "The task count exceeds the maximum amount of tasks allowed. Increase TASKS_MAX_COUNT or remove some task.");

/*! \brief Internal state of the CAN sender tasks module. */
EAGLETRT_STATIC struct CanSenderTasksHandler can_sender_tasks_handler;

/*!
 * \brief Initialize the template of a primary network message.
 *
 * \param sender_id Identifier of the message in CanSenderMessageId.
 * \param frame_id CAN frame identifier.
 */
#define PRIMARY_MESSAGE(sender_id, frame_id)         \
    [(sender_id)] = {                                \
        .primary = { .id = (frame_id) },             \
        .network = CAN_COMMUNICATION_NETWORK_PRIMARY \
    }

/*!
 * \brief Initialize the template of a secondary network message.
 *
 * \param sender_id Identifier of the message in CanSenderMessageId.
 * \param frame_id CAN frame identifier.
 */
#define SECONDARY_MESSAGE(sender_id, frame_id)         \
    [(sender_id)] = {                                  \
        .secondary = { .id = (frame_id) },             \
        .network = CAN_COMMUNICATION_NETWORK_SECONDARY \
    }

/*!
 * \brief Initialize the template of an inverters network message.
 *
 * \param sender_id Identifier of the message in CanSenderMessageId.
 * \param frame_id CAN frame identifier.
 */
#define INVERTERS_MESSAGE(sender_id, frame_id)        \
    [(sender_id)] = {                                 \
        .inverters = { .id = (frame_id) },            \
        .network = CAN_COMMUNICATION_NETWORK_INVERTER \
    }

/*! \brief Message templates holding the network and frame identifier of each message. */
EAGLETRT_STATIC struct CanSenderMessage messages[CAN_SENDER_MESSAGE_COUNT] = {
    PRIMARY_MESSAGE(CAN_SENDER_MESSAGE_ECU_FSM, CAN_PRIMARY_MESSAGE_FRAME_ID_ECUFSM),
    PRIMARY_MESSAGE(CAN_SENDER_MESSAGE_ECU_VERSION, CAN_PRIMARY_MESSAGE_FRAME_ID_ECUVERSION),
    PRIMARY_MESSAGE(CAN_SENDER_MESSAGE_ECU_VERSION_INFO, CAN_PRIMARY_MESSAGE_FRAME_ID_ECUVERSIONINFO),
    PRIMARY_MESSAGE(CAN_SENDER_MESSAGE_ECU_LIBCAN_VERSION, CAN_PRIMARY_MESSAGE_FRAME_ID_ECULIBCANVERSION),
    PRIMARY_MESSAGE(CAN_SENDER_MESSAGE_ECU_LIBCAN_VERSION_INFO, CAN_PRIMARY_MESSAGE_FRAME_ID_ECULIBCANVERSIONINFO),
    PRIMARY_MESSAGE(CAN_SENDER_MESSAGE_MOTOR_TEMPERATURE, CAN_PRIMARY_MESSAGE_FRAME_ID_MOTORTEMPERATURE),
    PRIMARY_MESSAGE(CAN_SENDER_MESSAGE_INVERTER_TEMPERATURE, CAN_PRIMARY_MESSAGE_FRAME_ID_INVERTERTEMPERATURE),
    PRIMARY_MESSAGE(CAN_SENDER_MESSAGE_BMS_SET, CAN_PRIMARY_MESSAGE_FRAME_ID_BMSSET),
    PRIMARY_MESSAGE(CAN_SENDER_MESSAGE_SHUTDOWN_ECU, CAN_PRIMARY_MESSAGE_FRAME_ID_SHUTDOWNECU),
    PRIMARY_MESSAGE(CAN_SENDER_MESSAGE_INVERTER_TELEMETRY, CAN_PRIMARY_MESSAGE_FRAME_ID_INVERTERTELEMETRY),
    PRIMARY_MESSAGE(CAN_SENDER_MESSAGE_ECU_TORQUE_REQUESTED, CAN_PRIMARY_MESSAGE_FRAME_ID_ECUTORQUEREQUESTED),
    PRIMARY_MESSAGE(CAN_SENDER_MESSAGE_MOTOR_TORQUE_READINGS, CAN_PRIMARY_MESSAGE_FRAME_ID_MOTORTORQUEREADINGS),
    PRIMARY_MESSAGE(CAN_SENDER_MESSAGE_MOTOR_SPEED, CAN_PRIMARY_MESSAGE_FRAME_ID_MOTORSPEED),
};

#undef PRIMARY_MESSAGE
#undef SECONDARY_MESSAGE
#undef INVERTERS_MESSAGE

/*!
 * \brief Initialize the settings of a sender task.
 *
 * \param id Identifier of the message in CanSenderMessageId.
 * \param prio Priority suffix, LOW or HIGH.
 * \param period Sending period in milliseconds.
 */
#define TASK(id, prio, period)                          \
    [(id)] = {                                          \
        .priority = (CAN_SENDER_TASKS_PRIORITY_##prio), \
        .period_ms = (period),                          \
    }

/*! \brief Priority and period of each sender task, indexed by CanSenderMessageId. */
EAGLETRT_STATIC struct CanSenderTask can_sender_tasks[CAN_SENDER_MESSAGE_COUNT] = {
    TASK(CAN_SENDER_MESSAGE_ECU_FSM, HIGH, can_primary_cycle_time_ecufsm),
    TASK(CAN_SENDER_MESSAGE_ECU_VERSION, LOW, can_primary_cycle_time_ecuversion),
    TASK(CAN_SENDER_MESSAGE_ECU_VERSION_INFO, LOW, can_primary_cycle_time_ecuversioninfo),
    TASK(CAN_SENDER_MESSAGE_ECU_LIBCAN_VERSION, LOW, can_primary_cycle_time_eculibcanversion),
    TASK(CAN_SENDER_MESSAGE_ECU_LIBCAN_VERSION_INFO, LOW, can_primary_cycle_time_eculibcanversioninfo),
    TASK(CAN_SENDER_MESSAGE_MOTOR_TEMPERATURE, HIGH, can_primary_cycle_time_motortemperature),
    TASK(CAN_SENDER_MESSAGE_INVERTER_TEMPERATURE, HIGH, can_primary_cycle_time_invertertemperature),
    TASK(CAN_SENDER_MESSAGE_BMS_SET, HIGH, can_primary_cycle_time_bmsset),
    TASK(CAN_SENDER_MESSAGE_SHUTDOWN_ECU, HIGH, can_primary_cycle_time_shutdownecu),
    TASK(CAN_SENDER_MESSAGE_INVERTER_TELEMETRY, HIGH, can_primary_cycle_time_invertertelemetry),
    TASK(CAN_SENDER_MESSAGE_ECU_TORQUE_REQUESTED, HIGH, can_primary_cycle_time_ecutorquerequested),
    TASK(CAN_SENDER_MESSAGE_MOTOR_TORQUE_READINGS, HIGH, can_primary_cycle_time_motortorquereadings),
    TASK(CAN_SENDER_MESSAGE_MOTOR_SPEED, HIGH, can_primary_cycle_time_motorspeed),
};

#undef TASK

/*!
 * \brief Serialize a primary network message and add it to the transmission queue.
 *
 * \details The message is dropped if it cannot be serialized or queued.
 *
 * \param[in] message Message to send.
 */
EAGLETRT_STATIC void prv_can_sender_tasks_send_primary(struct CanSenderPrimaryMessage *message) {
    struct CanCommunicationFrame frame = { .id = (uint32_t)message->id };

    const int8_t length = can_primary_api_serialize_from_id(message->id, &message->payload, frame.data);
    if (length < 0 || length > (int8_t)CAN_COMMUNICATION_FRAME_DATA_SIZE) {
        return;
    }
    frame.length = (uint8_t)length;

    EAGLETRT_API_UNUSED(can_communication_api_add_to_tx(CAN_COMMUNICATION_NETWORK_PRIMARY, &frame));
}

/*!
 * \brief Serialize a secondary network message and add it to the transmission queue.
 *
 * \details The message is dropped if it cannot be serialized or queued.
 *
 * \param[in] message Message to send.
 */
EAGLETRT_STATIC void prv_can_sender_tasks_send_secondary(struct CanSenderSecondaryMessage *message) {
    struct CanCommunicationFrame frame = { .id = (uint32_t)message->id };

    const int8_t length = can_secondary_api_serialize_from_id(message->id, &message->payload, frame.data);
    if (length < 0 || length > (int8_t)CAN_COMMUNICATION_FRAME_DATA_SIZE) {
        return;
    }
    frame.length = (uint8_t)length;

    EAGLETRT_API_UNUSED(can_communication_api_add_to_tx(CAN_COMMUNICATION_NETWORK_SECONDARY, &frame));
}

/*!
 * \brief Serialize an inverters network message and add it to the transmission queue.
 *
 * \details The message is dropped if it cannot be serialized or queued.
 *
 * \param[in] message Message to send.
 */
EAGLETRT_STATIC void prv_can_sender_tasks_send_inverters(struct CanSenderInvertersMessage *message) {
    struct CanCommunicationFrame frame = { .id = (uint32_t)message->id };

    const int8_t length = can_inverters_api_serialize_from_id(message->id, &message->payload, frame.data);
    if (length < 0 || length > (int8_t)CAN_COMMUNICATION_FRAME_DATA_SIZE) {
        return;
    }
    frame.length = (uint8_t)length;

    EAGLETRT_API_UNUSED(can_communication_api_add_to_tx(CAN_COMMUNICATION_NETWORK_INVERTER, &frame));
}

/*!
 * \brief Send a message on its network.
 *
 * \details Messages with an unknown network are ignored.
 *
 * \param[in] message Message to send.
 */
EAGLETRT_STATIC void prv_can_sender_tasks_send(struct CanSenderMessage *message) {
    switch (message->network) {
        case CAN_COMMUNICATION_NETWORK_PRIMARY: {
            prv_can_sender_tasks_send_primary(&message->primary);
            break;
        }
        case CAN_COMMUNICATION_NETWORK_SECONDARY: {
            prv_can_sender_tasks_send_secondary(&message->secondary);
            break;
        }
        case CAN_COMMUNICATION_NETWORK_INVERTER: {
            prv_can_sender_tasks_send_inverters(&message->inverters);
            break;
        }
        default:
            break;
    }
}

/*!
 * \brief Task function that builds and sends one message.
 *
 * \details Works on a copy of the template. Nothing is sent if the message cannot be built.
 *
 * \param[in] task_id Task identifier, equal to the CanSenderMessageId of the message.
 */
EAGLETRT_STATIC void prv_can_sender_tasks_run(uint8_t task_id) {
    if (task_id >= CAN_SENDER_MESSAGE_COUNT) {
        return;
    }

    struct CanSenderMessage message = can_sender_tasks_handler.messages[task_id];

    if (can_sender_tasks_handler.config->get_message(task_id, &message) == CAN_SENDER_RC_OK) {
        prv_can_sender_tasks_send(&message);
    }
}

enum CanSenderTasksReturnCode can_sender_tasks_api_init(struct CanSenderTasksConfig *config) {
    if (config == NULL || config->get_tick == NULL || config->get_message == NULL) {
        return CAN_SENDER_TASKS_RC_NULL_POINTER;
    }

    memset(&can_sender_tasks_handler, 0U, sizeof(struct CanSenderTasksHandler));

    can_sender_tasks_handler.config = config;
    can_sender_tasks_handler.messages = messages;

    TaskList tasks = { 0 };

    for (uint8_t i = 0U; i < CAN_SENDER_MESSAGE_COUNT; ++i) {
        const uint32_t period_ms = can_sender_tasks[i].period_ms;

        if (period_ms == 0U) {
            return CAN_SENDER_TASKS_RC_INVALID_PERIOD;
        }

        tasks[i].task_id = i;
        tasks[i].state = TASKS_STATE_ENABLED;
        tasks[i].repeats = 0U; // Run forever
        tasks[i].function = prv_can_sender_tasks_run;
        tasks[i].interval = period_ms;
        tasks[i].start = i; // Spread the first executions over consecutive ticks
    }

    if (tasks_api_init(&can_sender_tasks_handler.tasks_handler, tasks, CAN_SENDER_MESSAGE_COUNT, can_sender_tasks_handler.config->get_tick) != TASKS_RC_OK) {
        return CAN_SENDER_TASKS_RC_ERROR;
    }

    return CAN_SENDER_TASKS_RC_OK;
}

enum CanSenderTasksReturnCode can_sender_tasks_api_routine(void) {
    if (tasks_api_routine(&can_sender_tasks_handler.tasks_handler) != TASKS_RC_OK) {
        return CAN_SENDER_TASKS_RC_ERROR;
    }

    return CAN_SENDER_TASKS_RC_OK;
}

enum CanSenderTasksReturnCode can_sender_tasks_api_silence_by_priority(enum CanSenderTasksPriority priority, bool silence) {
    enum CanSenderTasksReturnCode rc = CAN_SENDER_TASKS_RC_OK;

    // Keep going on failure so a single task does not leave the others in the wrong state
    for (uint8_t i = 0U; i < CAN_SENDER_MESSAGE_COUNT; ++i) {
        if (can_sender_tasks[i].priority != priority) {
            continue;
        }

        const enum TasksReturnCode task_rc = silence ? tasks_api_disable_task(&can_sender_tasks_handler.tasks_handler, i)
                                                     : tasks_api_enable_task(&can_sender_tasks_handler.tasks_handler, i);
        if (task_rc != TASKS_RC_OK) {
            rc = CAN_SENDER_TASKS_RC_ERROR;
        }
    }

    return rc;
}

enum CanSenderTasksReturnCode can_sender_tasks_api_silence_by_network(enum CanCommunicationNetwork network, bool silence) {
    if (can_sender_tasks_handler.messages == NULL) {
        return CAN_SENDER_TASKS_RC_NULL_POINTER;
    }

    enum CanSenderTasksReturnCode rc = CAN_SENDER_TASKS_RC_OK;

    for (uint8_t i = 0U; i < CAN_SENDER_MESSAGE_COUNT; ++i) {
        if (can_sender_tasks_handler.messages[i].network != network) {
            continue;
        }

        const enum TasksReturnCode task_rc = silence ? tasks_api_disable_task(&can_sender_tasks_handler.tasks_handler, i)
                                                     : tasks_api_enable_task(&can_sender_tasks_handler.tasks_handler, i);
        if (task_rc != TASKS_RC_OK) {
            rc = CAN_SENDER_TASKS_RC_ERROR;
        }
    }

    return rc;
}

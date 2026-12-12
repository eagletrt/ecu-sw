/*!
 * \file fsm.h
 * \date 2026-10-24
 * \authors Thomas Moretti [majorfrost173@gmail.com]
 *
 * \brief Function declarations for the ECU's FSM
 */

#include "ecu-fsm.h"

/*!
 * \brief Initialise the FSM
 */
enum EcuFsmReturnCode ecu_fsm_api_init(ecu_fsm_get_tick_callback get_tick);

/*!
 * \brief Run the FSM
 *
 * \param[in, out] data A pointer to some data
 */
enum EcuFsmReturnCode ecu_fsm_api_run(void *context);

enum EcuFsmReturnCode ecu_fsm_api_transition_to(enum EcuFsmStateId state);

enum EcuFsmStateId ecu_fsm_api_get_state(void);

struct EcuFsmInfo ecu_fsm_api_get_info(void);

/*!
 * \file ecu-fsm-api.h
 * \date 2026-10-24
 * \authors Thomas Moretti [majorfrost173@gmail.com]
 *
 * \brief Public functions for the ECU's FSM
 */

#include "ecu-fsm.h"

/*!
 * \brief Initialise the FSM.
 *
 * \param[in] config Configuration for the FSM
 */
enum EcuFsmReturnCode ecu_fsm_api_init(struct EcuFsmConfig *config);

/*!
 * \brief Run the FSM.
 *
 * \param[in, out] context The context.
 */
enum EcuFsmReturnCode ecu_fsm_api_run(void *context);

/*!
 * \brief Get the current state of the FSM.
 */
enum EcuFsmStateId ecu_fsm_api_get_state(void);

/*!
 * \brief Get information about the FSM (Vehicle status, AS status).
 */
struct EcuFsmInfo ecu_fsm_api_get_info(void);

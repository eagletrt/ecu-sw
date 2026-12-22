#ifndef TEMPERATURES_API_H
#define TEMPERATURES_API_H

#include "temperatures.h"
#include <stdint.h>

/*!
 * \brief Initializes the temperatures API.
 *
 * \return Returns TEMPERATURES_RC_OK if the initialization was successful, TEMPERATURES_RC_ERROR otherwise.
 */
enum TemperaturesReturnCode temperatures_api_init(void);

/*!
 * \brief Updates the temperatures API.
 *
 * \param temperature_name The name of the temperature to update.
 * \param temperature_value The new value of the temperature.
 *
 * \return Returns TEMPERATURES_RC_OK if the update was successful, TEMPERATURES_RC_ERROR otherwise.
 */
enum TemperaturesReturnCode temperatures_api_update(enum TemperaturesName temperature_name, float temperature_value);

/*!
 * \brief Get the temperature values.
 *
 * \param[out] temperatures The buffer where to put the temperature values.
 *
 * \return Returns TEMPERATURES_OK if the fetch was successful, TEMPERATURES_RC_ERROR
 */
enum TemperaturesReturnCode temperatures_api_get(float temperatures[TEMPERATURES_NAME_COUNT]);

#endif // TEMPERATURES_API_H

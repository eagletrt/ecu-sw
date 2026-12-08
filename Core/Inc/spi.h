/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    spi.h
  * @brief   This file contains all the function prototypes for
  *          the spi.c file
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __SPI_H__
#define __SPI_H__

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

extern SPI_HandleTypeDef hspi2;

extern SPI_HandleTypeDef hspi3;

/* USER CODE BEGIN Private defines */

#include "ecu-common.h"

/* USER CODE END Private defines */

void MX_SPI2_Init(void);
void MX_SPI3_Init(void);

/* USER CODE BEGIN Prototypes */

/*!
 * \brief Send data via an SPI network
 *
 * \param[in] network The SPI network to select
 * \param[in] data A pointer to the data to send
 * \param[in] size The length of data in bytes
 */
void spi_send(enum SpiNetwork network, const uint8_t *data, size_t size);

/*!
 * \brief Send and receive data via an SPI network
 *
 * \param[in] network The SPI network to select
 * \param[in] data A pointer to the data to send
 * \param[out] out A pointer to the array where the received data is stored
 * \param[in] size The length of data in bytes
 * \param[in] out_size The number of bytes that should be received
 */
void spi_send_receive(enum SpiNetwork network,
                      const uint8_t *data,
                      uint8_t *out,
                      size_t size,
                      size_t out_size);

/*!
 * \brief Send data to the Raspberry Pi via the SPI network
 *
 * Wrapper around spi_send() that targets the SPI network connected to the Raspberry Pi.
 *
 * \param[in] data A pointer to the data to send
 * \param[in] size The length of \p data in bytes
 */
void spi_send_raspberry(const uint8_t *data, size_t size);

/*!
 * \brief Send data to the Raspberry Pi and receive a response via the SPI network
 *
 * Wrapper around spi_send_receive() that targets the SPI network connected to the Raspberry Pi.
 *
 * \param[in] data A pointer to the data to send
 * \param[out] out A pointer to the array where the received data is stored
 * \param[in] size The length of \p data in bytes
 * \param[in] out_size The number of bytes that should be received
 */
void spi_send_receive_raspberry(const uint8_t *data,
                                uint8_t *out,
                                size_t size,
                                size_t out_size);

/* USER CODE END Prototypes */

#ifdef __cplusplus
}
#endif

#endif /* __SPI_H__ */

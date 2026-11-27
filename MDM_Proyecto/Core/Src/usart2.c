/*
 * usart2.c
 *
 *  Created on: 24 nov 2026
 *      Author: diego
 */


#include <stdio.h>
#include <string.h>

#include "usart2.h"
#include "main.h"


// enviar texto por la USART2 y espera a que termine
void uart_print(UART_HandleTypeDef *huart2, const char * txt)
{
	HAL_UART_Transmit(huart2, (uint8_t *)txt, strlen(txt), HAL_MAX_DELAY);
}


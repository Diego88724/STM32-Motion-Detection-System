/*
 * adc1.h
 *
 *  Created on: 24 nov 2026
 *      Author: diego
 */

#ifndef INC_ADC1_H_
#define INC_ADC1_H_

#include "main.h"

//static uint32_t adc_to_mv(uint32_t adc_binary);
uint16_t leer_ADC(ADC_HandleTypeDef *hadc, uint32_t canal);




#endif /* INC_ADC1_H_ */

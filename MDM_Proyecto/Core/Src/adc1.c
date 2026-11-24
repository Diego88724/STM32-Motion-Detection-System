/*
 * ADC1.c
 *
 *  Created on: 24 nov 2026
 *      Author: diego
 */


#include "main.h"
#include "adc1.h"




//// para cambiar entre el canal 0 y 1
uint16_t leer_ADC(ADC_HandleTypeDef *hadc, uint32_t canal)
{
    ADC_ChannelConfTypeDef s = {0};

    s.Channel = canal;
    s.Rank = 1;
    s.SamplingTime = ADC_SAMPLETIME_28CYCLES;

    HAL_ADC_ConfigChannel(hadc, &s);	// aplicar configuracion

    HAL_ADC_Start(hadc);	// iniciar nueva conversion

    HAL_ADC_PollForConversion(hadc, 100);	// esperar a que finalice

     uint16_t valor =  HAL_ADC_GetValue(hadc);	// obtiene resultado digital

     HAL_ADC_Stop(hadc);	// detener ADC

    return valor;
}




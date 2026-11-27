/*
 * adc1.h
 *
 *  Created on: 24 nov 2026
 *      Author: diego
 */

#ifndef INC_ADC1_H_
#define INC_ADC1_H_

#include "main.h"

#define CANALES_ADC      3U
#define TAM_BUFFER_TOTAL 96U


extern volatile uint16_t eje_x;
extern volatile uint16_t eje_y;
extern volatile uint16_t eje_z;
extern volatile uint8_t medir;
extern uint8_t calibrando;

//static uint32_t adc_to_mv(uint32_t adc_binary);
uint16_t leer_ADC(ADC_HandleTypeDef *hadc, uint32_t canal);

void ADC_Arrancar(ADC_HandleTypeDef *hadc, TIM_HandleTypeDef *htim);           // Arrancar ADC con TIM2
//oid HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc);

void Iniciar_Calibracion(void);                                                // Activar flag y resetear sumas para calibrar
uint8_t Procesar_Nueva_Muestra_ADC(uint16_t x, uint16_t y, uint16_t z);        // Realizar 16 medidas para calibrar
uint32_t Calcular_Distancia(uint16_t x, uint16_t y, uint16_t z);               // Bastante intuitivo el nombre

#endif /* INC_ADC1_H_ */

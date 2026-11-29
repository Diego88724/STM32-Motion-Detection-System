/*
 * adc1.h
 *
 *  Created on: 24 nov 2026
 *      Author: Diego Fernandez & Alain Irizar
 */

#ifndef INC_ADC1_H_
#define INC_ADC1_H_

#include "main.h"

#define CANALES_ADC      3U		// Numero de canales del ADC (x,y,z)
#define TAM_BUFFER_TOTAL 96U	// tamaño del buffer DMA -> 32 grupos de 3 medidas


extern volatile uint16_t eje_x;
extern volatile uint16_t eje_y;
extern volatile uint16_t eje_z;
extern volatile uint8_t medir;
extern uint8_t calibrando;


void ADC_Arrancar(ADC_HandleTypeDef *hadc, TIM_HandleTypeDef *htim);           // Arrancar ADC con TIM2

void Iniciar_Calibracion(void);                                                // Activar flag y resetear sumas para calibrar
uint8_t Procesar_Nueva_Muestra_ADC(uint16_t x, uint16_t y, uint16_t z);        // Realizar 16 medidas para calibrar
uint32_t Calcular_Distancia(uint16_t x, uint16_t y, uint16_t z);               // Bastante intuitivo el nombre

#endif /* INC_ADC1_H_ */

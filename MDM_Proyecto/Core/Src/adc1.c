/*
 * ADC1.c
 *
 *  Created on: 24 nov 2026
 *      Author: Diego Fernandez & Alain Irizar
 */


#include "main.h"
#include "adc1.h"
#include <math.h>


static volatile uint16_t adc_buf[TAM_BUFFER_TOTAL] = {0};


static uint32_t ref_x = 0;     // Posicion de referencia del acelerometro
static uint32_t ref_y = 0;
static uint32_t ref_z = 0;


volatile uint16_t eje_x = 0;   // Medida del ADC raw
volatile uint16_t eje_y = 0;
volatile uint16_t eje_z = 0;
volatile uint8_t medir = 0;    // Flag que salta al terminar de leer los 3 canales
uint8_t calibrando = 0;        // Flag que activa la calibración desde el while



static void Procesar_Mitad_Buffer(volatile uint16_t *mitad)
{
    uint32_t suma_x = 0, suma_y = 0, suma_z = 0;

    for (uint8_t i = 0; i < TAM_BUFFER_TOTAL / 6; i++)
    {
        suma_x += mitad[i * CANALES_ADC];
        suma_y += mitad[i * CANALES_ADC + 1U];
        suma_z += mitad[i * CANALES_ADC + 2U];
    }

    eje_x = (uint16_t)((suma_x + 8U) >> 4);
    eje_y = (uint16_t)((suma_y + 8U) >> 4);
    eje_z = (uint16_t)((suma_z + 8U) >> 4);
    medir = 1;
}




void ADC_Arrancar(ADC_HandleTypeDef *hadc, TIM_HandleTypeDef *htim)
{
	HAL_ADC_Start_DMA(hadc, (uint32_t *)adc_buf, TAM_BUFFER_TOTAL);
	HAL_TIM_Base_Start(htim);
}



void HAL_ADC_ConvHalfCpltCallback(ADC_HandleTypeDef *hadc)
{
    if (hadc->Instance == ADC1)
    {
        Procesar_Mitad_Buffer(&adc_buf[0]);
    }
}


void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc)
{
    if (hadc->Instance == ADC1)
    {
        Procesar_Mitad_Buffer(&adc_buf[TAM_BUFFER_TOTAL / 2]);
    }
}



void Iniciar_Calibracion(void)
{
    calibrando = 1;
}

uint8_t Procesar_Nueva_Muestra_ADC(uint16_t x, uint16_t y, uint16_t z)
{

	if (calibrando == 1)
	    {
	        ref_x = x;
	        ref_y = y;
	        ref_z = z;
	        calibrando = 0;
	        return 1;
	    }

	return 0;
}

uint32_t Calcular_Distancia(uint16_t x, uint16_t y, uint16_t z)
{
	int32_t dx = (int32_t)x - (int32_t)ref_x;
    int32_t dy = (int32_t)y - (int32_t)ref_y;
    int32_t dz = (int32_t)z - (int32_t)ref_z;

    return (uint32_t)sqrtf((dx * dx) + (dy * dy) + (dz * dz));
}





/*
 * boton.h
 *
 *  Created on: 24 nov 2026
 *      Author: diego
 */

#ifndef INC_BOTON_H_
#define INC_BOTON_H_

#include <stdint.h>
#include "main.h"

/* Reloj: milisegundos desde el arranque */
#define BOTON_TIEMPO_MS()    HAL_GetTick()

/* Dónde está cada botón: registro de entrada (IDR) y número de bit.
   Pulsador a GND con pull-up: apretado = bit a 0 */
#define BOTON_B2_REGISTRO    (&(GPIOA->IDR))     /* B2 = PA8 */
#define BOTON_B2_BIT         8U
#define BOTON_B3_REGISTRO    (&(GPIOB->IDR))     /* B3 = PB10 */
#define BOTON_B3_BIT         10U

/* Tiempo que se deja pasar para que acabe el rebote */
#define BOTON_MS_REBOTE  20U

/* Los cuatro estados de la máquina */
typedef enum
{
	BOTON_REPOSO = 0,
	BOTON_POSIBLE_PULSACION,
	BOTON_PULSADO,
	BOTON_POSIBLE_LIBERACION
} boton_estado_t;

/* Cada pulsador guarda dónde está, su estado y cuándo entró en él */
typedef struct
{
    const volatile uint32_t *entrada;   /* registro de entrada del puerto */
    uint8_t bit;                    /* número de bit del pulsador */
    boton_estado_t estado;
    uint32_t t_inicio;
} boton_t;

void Boton_Init(boton_t *b, const volatile uint32_t *entrada, uint8_t bit);
uint8_t Boton_Actualizar(boton_t *b);


#endif /* INC_BOTON_H_ */

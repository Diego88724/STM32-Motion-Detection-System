/*
 * boton.c
 *
 * Fichero con la definicion de las funciones de los pulsadores
 *
 *  Created on: 24 nov 2026
 *      Author: Diego Fernandez & Alain Irizar
 */


#include "boton.h"
#include "main.h"



void Boton_Init(boton_t *b, const volatile uint32_t *entrada, uint8_t bit)
{
    b->entrada = entrada;
    b->bit = bit;
    b->estado = BOTON_REPOSO;
    b->t_inicio = 0U;
}

/* Devuelve 1 una sola vez por pulsacion, cuando ya no hay rebote */
uint8_t Boton_Actualizar(boton_t *b)
{
    uint8_t pulsacion = 0U;
    uint8_t apretado = 0U;
    uint32_t ahora;

    ahora = BOTON_TIEMPO_MS();

    /* boton a GND con pull-up: apretado = bit a 0 */
    if ((*(b->entrada) & (1U << b->bit)) == 0U)
    {
        apretado = 1U;
    }

    switch (b->estado)
    {
    case BOTON_REPOSO:
        if (apretado == 1U)
        {
            b->t_inicio = ahora;
            b->estado = BOTON_POSIBLE_PULSACION;
        }
        break;

    case BOTON_POSIBLE_PULSACION:
        if ((ahora - b->t_inicio) >= BOTON_MS_REBOTE)
        {
            if (apretado == 1U)
            {
                pulsacion = 1U;                     /* evento: pulsacion confirmada */
                b->estado = BOTON_PULSADO;
            }
            else
            {
                b->estado = BOTON_REPOSO;        /* era ruido */
            }
        }
        break;

    case BOTON_PULSADO:
        if (apretado == 0U)
        {
            b->t_inicio = ahora;
            b->estado = BOTON_POSIBLE_LIBERACION;
        }
        break;

    case BOTON_POSIBLE_LIBERACION:
        if ((ahora - b->t_inicio) >= BOTON_MS_REBOTE)
        {
            if (apretado == 0U)
            {
                b->estado = BOTON_REPOSO;
            }
            else
            {
                b->estado = BOTON_PULSADO;       /* era rebote al soltar */
            }
        }
        break;

    default:
        b->estado = BOTON_REPOSO;        /* estado no previsto: al seguro */
        break;
    }
    return pulsacion;
}




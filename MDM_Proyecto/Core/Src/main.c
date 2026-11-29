/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  *
  * Author: Diego Fernandez & Alain Irizar
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "boton.h"
#include "adc1.h"

#include "stdint.h"
#include "stdio.h"
#include "string.h"
#include <math.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
// Definicion de los estados de la maquina
typedef enum
{
    START,
    TEST,
    MONITORING,
    WAIT,
    ALARM
} estado_t;
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define TEST_MS              1500U		// Duracion del estado test
#define PARPADEO_MS          150U		// Periodo de parpadeo de LEDs durante test
#define UMBRAL_MOVIMIENTO    150U		// Valor de distancia que hace saltar la alarma
#define ALARM_MS             65U		// Periodo de pitido del buzzer
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
ADC_HandleTypeDef hadc1;
DMA_HandleTypeDef hdma_adc1;

TIM_HandleTypeDef htim2;
TIM_HandleTypeDef htim3;
TIM_HandleTypeDef htim4;

UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */
volatile estado_t estado = START;		// Estado actual del sistema
estado_t estado_anterior = MONITORING;	// Estado al que volver tras finalizar TEST
uint32_t t_estado = 0;					// Marca de tiempo al entrar en el estado actual
volatile uint32_t tiempo_ms = 0;		// Base de tiempos global incrementada cada 10 ms por TIM3

boton_t b3;

volatile uint8_t evento_b2 = 0;			// flag activada por interrupcion al pulsar B2
volatile uint32_t t_b2 = 0;				// Marca de tiempo del flanco de B2 para confirmar antirrebote

uint32_t distancia = 0;					// Distancia respecto a la posicion calibrada
uint8_t armado = 0;						// 1 cuando el sensor esta calibrado y vigilando

uint16_t test_lecturas = 0; 			// Contador de muestras validas del ADC durante el estado TEST


uint8_t rx_byte;						// Ultimo byte recibido por interrupción UART
char comando[16];						// Buffer para almacenar la cadena de comando recibida
volatile uint8_t comando_listo = 0;		// 1 cuando llega un '\r' o '\n' y el comando esta listo para leer
uint8_t indice_uart = 0;				// Indice de escritura dentro del buffer

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_DMA_Init(void);
static void MX_ADC1_Init(void);
static void MX_USART2_UART_Init(void);
static void MX_TIM2_Init(void);
static void MX_TIM3_Init(void);
static void MX_TIM4_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

// enviar texto por la USART2 y espera a que termine
void uart_print(UART_HandleTypeDef *huart2, const char * txt)
{
	HAL_UART_Transmit(huart2, (uint8_t *)txt, strlen(txt), HAL_MAX_DELAY);
}


void Entrar_Estado(estado_t nuevo)
{
    estado = nuevo;
    t_estado = tiempo_ms;
    armado = 0;

    // apagar todos los LEDs y el zumbador
    HAL_GPIO_WritePin(GPIOC, LED0_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOC, LED1_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOC, LED2_Pin, GPIO_PIN_RESET);

    HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_RESET);
    HAL_TIM_PWM_Stop(&htim4, TIM_CHANNEL_1); // se apaga al entrar a cualquier estado

    switch (estado)
    {
    	// LED verde de la placa encendido y envio por uart
    	case START:
    		HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_SET);
    		uart_print(&huart2, "[START] Esperando B1\r\n");
    		break;

    	// Reiniciar contador de lecturas validas en TEST y envio por uart
    	case TEST:
    		test_lecturas = 0;
    		uart_print(&huart2, "[TEST] Comprobando ADC\r\n");
    		break;

    	// LED PC0 verde encendido y envio por uart
    	case MONITORING:
    		HAL_GPIO_WritePin(GPIOC, LED0_Pin, GPIO_PIN_SET);
    		Iniciar_Calibracion();
    		uart_print(&huart2, "[MONITORING] Calibrando...\r\n");
    		break;

    	// LED PC1 ambar encendido y envio por uart
    	case WAIT:
    		HAL_GPIO_WritePin(GPIOC, LED1_Pin, GPIO_PIN_SET);
    		uart_print(&huart2, "[WAIT] Pausado\r\n");
    		break;

    	// envio de alerta por uart
    	case ALARM:
    		uart_print(&huart2, "[ALARM] Movimiento detectado!!\r\n");
    		break;
    }
}

/* Mantiene la base de tiempos global del sistema */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM3)
    {
        tiempo_ms += 10;
    }
}



/* Capturar la pulsacion de B2 */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    static uint32_t ultimo_b2 = 0;

    if (GPIO_Pin == B2_Pin)
    {
        uint32_t ahora = HAL_GetTick();

        // Ignora rebotes y evita pisar un evento aun pendiente
        if ((ahora - ultimo_b2) >= 50U && evento_b2 == 0)
        {
            evento_b2 = 1;
            t_b2 = ahora;
            ultimo_b2 = ahora;
        }
    }
}




/* Callback de recepcion UART */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
	if (huart->Instance == USART2)
	{
		if (rx_byte == '\r' || rx_byte == '\n')		// verificacion de fin de comando recibido
		{
			if (indice_uart > 0U && comando_listo == 0U)
			{
				comando[indice_uart] = '\0';		// cerrar el string
			    comando_listo = 1;					// Avisar al main para procesar el comando
			}

			indice_uart = 0;						// Reiniciar el indice para el siguiente mensaje
		}
		else if (!comando_listo)					// Ignora nuevos bytes hasta procesar el comando actual
		{
			 if (indice_uart < sizeof(comando) - 1U)
			 {
			     comando[indice_uart++] = rx_byte;	// Guarda el caracter y avanza
			 }
			 else
			 {
			     indice_uart = 0;					// Descarta si supera el tamaño maximo
			 }
		}

		// Reactiva la escucha por interrupcion para recibir el siguiente byte
		HAL_UART_Receive_IT(huart, &rx_byte, 1);
	}
}

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */
  static uint32_t ultimo_envio;		// Marca de tiempo del ultimo envio de datos del acelerometro por UART
  char mensaje[64];					// Buffer temporal para formatear las cadenas enviadas por UART
  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_ADC1_Init();
  MX_USART2_UART_Init();
  MX_TIM2_Init();
  MX_TIM3_Init();
  MX_TIM4_Init();
  /* USER CODE BEGIN 2 */

  HAL_TIM_Base_Start_IT(&htim3);
  HAL_UART_Receive_IT(&huart2, &rx_byte, 1);


  Boton_Init(&b3, BOTON_B3_REGISTRO, BOTON_B3_BIT);

  Entrar_Estado(START);		// estado inicial START

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
      uint32_t ahora = tiempo_ms;

      /* gestion del pulsador B2 */
      if (evento_b2 && (HAL_GetTick() - t_b2 >= 30U))
      {
          evento_b2 = 0;

          // Confirma tras 30 ms que el pin sigue estable (no fue ruido)
          if (HAL_GPIO_ReadPin(B2_GPIO_Port, B2_Pin) == GPIO_PIN_RESET)
          {
              if (estado == MONITORING || estado == ALARM) {
                  Entrar_Estado(WAIT);				// Pausa la vigilancia o silencia la alarma activa
              }
              else if (estado == WAIT) {
                  Entrar_Estado(MONITORING);		// Reanuda la vigilancia y recalibra el sensor
              }
          }

      }
      /* Gestion del ppulsaador B3 */
      if (Boton_Actualizar(&b3) == 1U)
      {
          if (estado == MONITORING || estado == WAIT)
          {
        	  estado_anterior = estado;				// Guarda el estado actual para regresar al terminar el test
              Entrar_Estado(TEST);
          }
      }


      /* Gestion de comandos por UART */
      if (comando_listo)
      {
    	  if (strcmp(comando, "TEST") == 0)
    	  {
    		  // Solo permite entrar en TEST si el sistema esta en MONITORING o en WAIT
    		  if (estado == MONITORING || estado == WAIT)
    		  {
    			  estado_anterior = estado;			// Guarda el estado actual para volver al acabar el test
    			  Entrar_Estado(TEST);
    		  }
    	  }
    	  else if (strcmp(comando, "WAIT") == 0)
    	  {
    		  // Permite pausar la vigilancia o desactivar la alarma
    	       if (estado == MONITORING || estado == ALARM)
    	       {
    	           Entrar_Estado(WAIT);
    	       }
    	   }
    	   else if (strcmp(comando, "MONITORING") == 0)
    	   {
    		   // Reanuda la vigilancia solo si el sistema estaba en WAIT
    	        if (estado == WAIT)
    	        {
    	            Entrar_Estado(MONITORING);
    	        }
    	    }

    	    comando_listo = 0;						// Liberar el flag para permitir la recepcion del siguiente comando
      }



      /* Maquina de estados */
      switch (estado)
      {
          case START:
        	  // espera pulsacion de B1 para arrancar
              if (HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_13) == GPIO_PIN_RESET)
              {
            	  ADC_Arrancar(&hadc1, &htim2);
                  Entrar_Estado(TEST);
              }
              break;

          case TEST:
				/* parpadeo de los 3 LEDs cada 250 ms */
				if (((ahora - t_estado) / PARPADEO_MS) % 2U == 0)
				{
				    HAL_GPIO_WritePin(GPIOC, LED0_Pin, GPIO_PIN_SET);
				    HAL_GPIO_WritePin(GPIOC, LED1_Pin, GPIO_PIN_SET);
				    HAL_GPIO_WritePin(GPIOC, LED2_Pin, GPIO_PIN_SET);
				}
				else
				{
				    HAL_GPIO_WritePin(GPIOC, LED0_Pin, GPIO_PIN_RESET);
				    HAL_GPIO_WritePin(GPIOC, LED1_Pin, GPIO_PIN_RESET);
				    HAL_GPIO_WritePin(GPIOC, LED2_Pin, GPIO_PIN_RESET);
				}

				/* pitido intermitente cada 65 ms */
				if (((ahora - t_estado) / ALARM_MS) % 2U == 0)
				{
					HAL_TIM_PWM_Start(&htim4, TIM_CHANNEL_1);
				}
				else
				{
					HAL_TIM_PWM_Stop(&htim4, TIM_CHANNEL_1);
				}

				// Comprobar funcionamiento del ADC
				if (medir)
				{
					medir = 0;
					if (eje_x <= 4095 && eje_y <= 4095 && eje_z <= 4095)
					{
						test_lecturas++;
					}
				}

				// Mostrar estado del ADC por UART
				if ((ahora - t_estado) >= TEST_MS)
				{
					if (test_lecturas > 0){
						uart_print(&huart2,"[TEST] OK\r\n");
					}
					else{
						uart_print(&huart2,"[TEST] Error ADC\r\n");
					}
					Entrar_Estado(estado_anterior);
				}
              break;

          case MONITORING:
              if (medir)
              {
                  medir = 0;

                  // Calibracion
                  if (eje_x <= 4095 && eje_y <= 4095 && eje_z <= 4095)
                  {
                      if (calibrando)
                      {
                          if (Procesar_Nueva_Muestra_ADC(eje_x, eje_y, eje_z) == 1)
                          {
                              armado = 1;
                              uart_print(&huart2, "[MONITORING] Armado\r\n");
                          }
                      }
                      // Calcular distancia y comparar con umbral
                      else if (armado)
                      {
                          distancia = Calcular_Distancia(eje_x, eje_y, eje_z);
                          if (distancia > UMBRAL_MOVIMIENTO)
                          {
                              Entrar_Estado(ALARM);
                          }
                      }

                      // Enviar mediciones del ADC cada 100ms por UART
                      if ((HAL_GetTick() - ultimo_envio) >= 100U)
                      {
                    	  distancia = Calcular_Distancia(eje_x, eje_y, eje_z);
                          snprintf(mensaje, sizeof(mensaje),"X: %u Y: %u Z: %u | Distancia: %lu\r\n", eje_x, eje_y, eje_z, distancia);
                          uart_print(&huart2, mensaje);

                          ultimo_envio = HAL_GetTick();
                      }
                  }

              }
              break;

          case WAIT:
              /* esperando a B2 */
              break;

          case ALARM:
                /* parpadeo LED rojo cada 250 ms */
				if (((ahora - t_estado) / PARPADEO_MS) % 2U == 0)
				{
					HAL_GPIO_WritePin(GPIOC, LED2_Pin, GPIO_PIN_SET);
				}
				else
				{
					HAL_GPIO_WritePin(GPIOC, LED2_Pin, GPIO_PIN_RESET);
				}

				// pitido del buzzer cada 65 ms
				if (((ahora - t_estado) / ALARM_MS) % 2U == 0)
				{
					HAL_TIM_PWM_Start(&htim4, TIM_CHANNEL_1);
				}
				else
				{
					HAL_TIM_PWM_Stop(&htim4, TIM_CHANNEL_1);
				}
				break;
      }

  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 16;
  RCC_OscInitStruct.PLL.PLLN = 336;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV4;
  RCC_OscInitStruct.PLL.PLLQ = 4;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief ADC1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_ADC1_Init(void)
{

  /* USER CODE BEGIN ADC1_Init 0 */

  /* USER CODE END ADC1_Init 0 */

  ADC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN ADC1_Init 1 */

  /* USER CODE END ADC1_Init 1 */

  /** Configure the global features of the ADC (Clock, Resolution, Data Alignment and number of conversion)
  */
  hadc1.Instance = ADC1;
  hadc1.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4;
  hadc1.Init.Resolution = ADC_RESOLUTION_12B;
  hadc1.Init.ScanConvMode = ENABLE;
  hadc1.Init.ContinuousConvMode = DISABLE;
  hadc1.Init.DiscontinuousConvMode = DISABLE;
  hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_RISING;
  hadc1.Init.ExternalTrigConv = ADC_EXTERNALTRIGCONV_T2_TRGO;
  hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc1.Init.NbrOfConversion = 3;
  hadc1.Init.DMAContinuousRequests = ENABLE;
  hadc1.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
  if (HAL_ADC_Init(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure for the selected ADC regular channel its corresponding rank in the sequencer and its sample time.
  */
  sConfig.Channel = ADC_CHANNEL_0;
  sConfig.Rank = 1;
  sConfig.SamplingTime = ADC_SAMPLETIME_28CYCLES;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure for the selected ADC regular channel its corresponding rank in the sequencer and its sample time.
  */
  sConfig.Channel = ADC_CHANNEL_1;
  sConfig.Rank = 2;
  sConfig.SamplingTime = ADC_SAMPLETIME_3CYCLES;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure for the selected ADC regular channel its corresponding rank in the sequencer and its sample time.
  */
  sConfig.Channel = ADC_CHANNEL_4;
  sConfig.Rank = 3;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN ADC1_Init 2 */

  /* USER CODE END ADC1_Init 2 */

}

/**
  * @brief TIM2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM2_Init(void)
{

  /* USER CODE BEGIN TIM2_Init 0 */

  /* USER CODE END TIM2_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM2_Init 1 */

  /* USER CODE END TIM2_Init 1 */
  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 8399;
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 49;
  htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim2, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_UPDATE;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM2_Init 2 */

  /* USER CODE END TIM2_Init 2 */

}

/**
  * @brief TIM3 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM3_Init(void)
{

  /* USER CODE BEGIN TIM3_Init 0 */

  /* USER CODE END TIM3_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM3_Init 1 */

  /* USER CODE END TIM3_Init 1 */
  htim3.Instance = TIM3;
  htim3.Init.Prescaler = 8399;
  htim3.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim3.Init.Period = 99;
  htim3.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim3) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim3, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_UPDATE;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim3, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM3_Init 2 */

  /* USER CODE END TIM3_Init 2 */

}

/**
  * @brief TIM4 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM4_Init(void)
{

  /* USER CODE BEGIN TIM4_Init 0 */

  /* USER CODE END TIM4_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_OC_InitTypeDef sConfigOC = {0};

  /* USER CODE BEGIN TIM4_Init 1 */

  /* USER CODE END TIM4_Init 1 */
  htim4.Instance = TIM4;
  htim4.Init.Prescaler = 83;
  htim4.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim4.Init.Period = 249;
  htim4.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim4.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim4) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim4, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_TIM_PWM_Init(&htim4) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim4, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 125;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  if (HAL_TIM_PWM_ConfigChannel(&htim4, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM4_Init 2 */

  /* USER CODE END TIM4_Init 2 */
  HAL_TIM_MspPostInit(&htim4);

}

/**
  * @brief USART2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART2_UART_Init(void)
{

  /* USER CODE BEGIN USART2_Init 0 */

  /* USER CODE END USART2_Init 0 */

  /* USER CODE BEGIN USART2_Init 1 */

  /* USER CODE END USART2_Init 1 */
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 115200;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART2_Init 2 */

  /* USER CODE END USART2_Init 2 */

}

/**
  * Enable DMA controller clock
  */
static void MX_DMA_Init(void)
{

  /* DMA controller clock enable */
  __HAL_RCC_DMA2_CLK_ENABLE();

  /* DMA interrupt init */
  /* DMA2_Stream0_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA2_Stream0_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA2_Stream0_IRQn);

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOH_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOC, LED0_Pin|LED1_Pin|LED2_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin : B1_Pin */
  GPIO_InitStruct.Pin = B1_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(B1_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : LED0_Pin LED1_Pin LED2_Pin */
  GPIO_InitStruct.Pin = LED0_Pin|LED1_Pin|LED2_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

  /*Configure GPIO pin : LD2_Pin */
  GPIO_InitStruct.Pin = LD2_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(LD2_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : B3_Pin */
  GPIO_InitStruct.Pin = B3_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(B3_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : B2_Pin */
  GPIO_InitStruct.Pin = B2_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_FALLING;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(B2_GPIO_Port, &GPIO_InitStruct);

  /* EXTI interrupt init*/
  HAL_NVIC_SetPriority(EXTI9_5_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(EXTI9_5_IRQn);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */

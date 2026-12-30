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
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "OLED.h"
#include <stdio.h>

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
ADC_HandleTypeDef hadc1;

I2C_HandleTypeDef hi2c1;

/* USER CODE BEGIN PV */
enum
{
  APP_ERROR_ADC_CALIBRATION = 1U,
  APP_ERROR_OLED_NOT_FOUND = 2U,
  APP_ERROR_ADC_CONVERSION = 3U
};

static const uint32_t SAMPLE_WINDOW_MS = 90U;
static const uint32_t DISPLAY_UPDATE_MS = 200U;
static const uint32_t SCOPE_SAMPLE_COUNT = 64U;
static const uint32_t SCOPE_WINDOW_US = 20000U;
static const uint8_t SCOPE_LEFT_X = 96U;
static const uint8_t SCOPE_RIGHT_X = 127U;
static const uint8_t SCOPE_ZERO_X = 111U;
static const uint32_t MIN_GAIN_LEVEL = 1U;
static const uint32_t MIN_FLICKER_AMPLITUDE = 20U;
static const uint32_t ADC_MAX_GAIN_CONTROL_TOP = 3000U;
static const uint32_t ADC_MAX_GAIN_CONTROL_BOT = 1000U;

static uint32_t gain_level = 0U;
static uint32_t adc_threshold_min = 1000U;
static uint32_t adc_threshold_max = 3000U;
static volatile uint32_t app_error_code = 0U;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_I2C1_Init(void);
static void MX_ADC1_Init(void);
/* USER CODE BEGIN PFP */
static void init(void);
static void loop(void);
static uint32_t ReadADC(void);
static void SetGainLevel(uint32_t level);
static void GainDecrease(void);
static void GainIncrease(void);
static void StopWithError(uint32_t error_code);
static void DrawScope(const uint16_t *samples);

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
static uint32_t ReadADC(void)
{
  if (HAL_ADC_Start(&hadc1) != HAL_OK)
  {
    StopWithError(APP_ERROR_ADC_CONVERSION);
  }

  if (HAL_ADC_PollForConversion(&hadc1, 10U) != HAL_OK)
  {
    (void)HAL_ADC_Stop(&hadc1);
    StopWithError(APP_ERROR_ADC_CONVERSION);
  }

  uint32_t value = HAL_ADC_GetValue(&hadc1);
  if (HAL_ADC_Stop(&hadc1) != HAL_OK)
  {
    StopWithError(APP_ERROR_ADC_CONVERSION);
  }
  return value;
}

static void SetGainLevel(uint32_t level)
{
  GPIO_InitTypeDef gpio_init = {0};

  gpio_init.Pin = GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3 | GPIO_PIN_4;
  gpio_init.Mode = GPIO_MODE_INPUT;
  gpio_init.Pull = GPIO_NOPULL;
  gpio_init.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &gpio_init);

  if (level > 0U)
  {
    gpio_init.Pin = GPIO_PIN_1;
    gpio_init.Mode = GPIO_MODE_INPUT;
    gpio_init.Pull = GPIO_PULLDOWN;
    HAL_GPIO_Init(GPIOA, &gpio_init);
  }
  if (level > 1U)
  {
    gpio_init.Pin = GPIO_PIN_2;
    HAL_GPIO_Init(GPIOA, &gpio_init);
  }
  if (level > 2U)
  {
    gpio_init.Pin = GPIO_PIN_3;
    HAL_GPIO_Init(GPIOA, &gpio_init);
  }
  if (level > 3U)
  {
    gpio_init.Pin = GPIO_PIN_4;
    HAL_GPIO_Init(GPIOA, &gpio_init);
  }

  gain_level = level;
}

static void GainDecrease(void)
{
  if (gain_level < 4U)
  {
    SetGainLevel(gain_level + 1U);
  }
}

static void GainIncrease(void)
{
  if (gain_level > MIN_GAIN_LEVEL)
  {
    SetGainLevel(gain_level - 1U);
  }
}

static void StopWithError(uint32_t error_code)
{
  app_error_code = error_code;
  Error_Handler();
}

static void DrawScope(const uint16_t *samples)
{
  uint16_t scope_min = UINT16_MAX;
  uint16_t scope_max = 0U;

  for (uint32_t i = 0U; i < SCOPE_SAMPLE_COUNT; i++)
  {
    if (samples[i] < scope_min)
    {
      scope_min = samples[i];
    }
    if (samples[i] > scope_max)
    {
      scope_max = samples[i];
    }
  }

  uint32_t scope_amplitude = (uint32_t)scope_max - scope_min;
  int32_t zero_level = ((int32_t)scope_max + scope_min) / 2;
  uint32_t horizontal_span = SCOPE_ZERO_X - SCOPE_LEFT_X;

  OLED_DrawVLine(SCOPE_ZERO_X, 0U, OLED_HEIGHT);

  int16_t previous_x = SCOPE_ZERO_X;
  for (uint32_t i = 0U; i < SCOPE_SAMPLE_COUNT; i++)
  {
    int32_t delta = (int32_t)samples[i] - zero_level;
    int16_t x = SCOPE_ZERO_X;
    if (scope_amplitude > 0U)
    {
      x = (int16_t)(SCOPE_ZERO_X +
          (delta * (int32_t)horizontal_span * 2) / (int32_t)scope_amplitude);
    }

    if (x < (int16_t)SCOPE_LEFT_X)
    {
      x = SCOPE_LEFT_X;
    }
    else if (x > (int16_t)SCOPE_RIGHT_X)
    {
      x = SCOPE_RIGHT_X;
    }

    uint8_t y = (uint8_t)((i * (OLED_HEIGHT - 1U)) / (SCOPE_SAMPLE_COUNT - 1U));
    if (i > 0U)
    {
      uint8_t previous_y = (uint8_t)(((i - 1U) * (OLED_HEIGHT - 1U)) / (SCOPE_SAMPLE_COUNT - 1U));
      OLED_DrawLine(previous_x, previous_y, x, y);
    }
    else
    {
      OLED_DrawPixel((uint8_t)x, y);
    }
    previous_x = x;
  }
}

static void init(void)
{
  HAL_Delay(100U);

  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
  DWT->CYCCNT = 0U;
  DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

  if (HAL_ADCEx_Calibration_Start(&hadc1) != HAL_OK)
  {
    StopWithError(APP_ERROR_ADC_CALIBRATION);
  }

  SetGainLevel(MIN_GAIN_LEVEL);

  uint8_t oled_ready = 0U;
  for (uint32_t attempt = 0U; attempt < 5U && oled_ready == 0U; attempt++)
  {
    oled_ready = OLED_Init(&hi2c1);
    if (oled_ready == 0U)
    {
      HAL_Delay(100U);
    }
  }
  if (oled_ready == 0U)
  {
    StopWithError(APP_ERROR_OLED_NOT_FOUND);
  }

  OLED_Clear(0U);
  FontSet(Segoe_UI_Eng_12);
  OLED_DrawStr("LampPulseMeter", 0U, 0U, 1U);
  OLED_UpdateScreen();
  FontSet(Segoe_UI_Eng_10);
}

static void loop(void)
{
  uint32_t frame_start = HAL_GetTick();
  uint32_t sample_start = frame_start;
  uint32_t adc_min = 4096U;
  uint32_t adc_max = 0U;
  uint32_t frequency_counter = 0U;
  uint32_t sine_upper_level = 0U;
  uint16_t scope_samples[SCOPE_SAMPLE_COUNT];
  uint32_t scope_sample_index = 0U;
  uint32_t scope_start_cycles = DWT->CYCCNT;
  uint32_t scope_window_cycles = (SystemCoreClock * SCOPE_WINDOW_US) / 1000000U;

  do
  {
    uint32_t adc_value = ReadADC();

    if (adc_value < adc_min)
    {
      adc_min = adc_value;
    }
    if (adc_value > adc_max)
    {
      adc_max = adc_value;
    }

    if ((adc_value < adc_threshold_min) && sine_upper_level)
    {
      sine_upper_level = 0U;
      frequency_counter++;
    }
    if ((adc_value > adc_threshold_max) && !sine_upper_level)
    {
      sine_upper_level = 1U;
      frequency_counter++;
    }

    uint32_t scope_elapsed_cycles = DWT->CYCCNT - scope_start_cycles;
    while (scope_sample_index < SCOPE_SAMPLE_COUNT &&
        scope_elapsed_cycles >= (scope_window_cycles * scope_sample_index) / (SCOPE_SAMPLE_COUNT - 1U))
    {
      scope_samples[scope_sample_index] = (uint16_t)adc_value;
      scope_sample_index++;
    }
  }
  while ((HAL_GetTick() - sample_start) < SAMPLE_WINDOW_MS);

  uint32_t sample_time_ms = HAL_GetTick() - sample_start;
  if (adc_max > adc_min)
  {
    adc_threshold_min = adc_min + ((adc_max - adc_min) / 3U);
    adc_threshold_max = adc_max - ((adc_max - adc_min) / 3U);
  }

  uint32_t adc_amplitude = adc_max - adc_min;
  uint32_t pulse_percent = (adc_max != 0U && adc_amplitude >= MIN_FLICKER_AMPLITUDE)
      ? (adc_amplitude * 100U) / adc_max
      : 0U;
  uint32_t frequency = (adc_amplitude >= MIN_FLICKER_AMPLITUDE && sample_time_ms)
      ? (frequency_counter * 500U) / sample_time_ms
      : 0U;

  char text[32];
  OLED_Clear(0U);

  snprintf(text, sizeof(text), "Flicker: %lu%%", pulse_percent);
  OLED_DrawStr(text, 0U, 0U, 1U);

  snprintf(text, sizeof(text), "Light: %lu", adc_max);
  OLED_DrawStr(text, 0U, 14U, 1U);

  snprintf(text, sizeof(text), "Freq: %lu Hz", frequency);
  OLED_DrawStr(text, 0U, 28U, 1U);

  snprintf(text, sizeof(text), "AGC: %lu", gain_level);
  OLED_DrawStr(text, 0U, 42U, 1U);

  DrawScope(scope_samples);
  OLED_UpdateScreen();

  if (adc_max > ADC_MAX_GAIN_CONTROL_TOP)
  {
    GainDecrease();
  }
  if (adc_max < ADC_MAX_GAIN_CONTROL_BOT)
  {
    GainIncrease();
  }

  uint32_t frame_time_ms = HAL_GetTick() - frame_start;
  if (frame_time_ms < DISPLAY_UPDATE_MS)
  {
    HAL_Delay(DISPLAY_UPDATE_MS - frame_time_ms);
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
  MX_I2C1_Init();
  MX_ADC1_Init();
  /* USER CODE BEGIN 2 */

  init();
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    loop();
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
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
  {
    Error_Handler();
  }
  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_ADC;
  PeriphClkInit.AdcClockSelection = RCC_ADCPCLK2_DIV2;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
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

  /* USER CODE BEGIN ADC1_Init 1 */

  /* USER CODE END ADC1_Init 1 */

  /** Common config
  */
  hadc1.Instance = ADC1;
  hadc1.Init.ScanConvMode = ADC_SCAN_DISABLE;
  hadc1.Init.ContinuousConvMode = DISABLE;
  hadc1.Init.DiscontinuousConvMode = DISABLE;
  hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc1.Init.NbrOfConversion = 1;
  if (HAL_ADC_Init(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  ADC_ChannelConfTypeDef channel_config = {0};
  channel_config.Channel = ADC_CHANNEL_0;
  channel_config.Rank = ADC_REGULAR_RANK_1;
  channel_config.SamplingTime = ADC_SAMPLETIME_239CYCLES_5;
  if (HAL_ADC_ConfigChannel(&hadc1, &channel_config) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN ADC1_Init 2 */

  /* USER CODE END ADC1_Init 2 */

}

/**
  * @brief I2C1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C1_Init(void)
{

  /* USER CODE BEGIN I2C1_Init 0 */

  /* USER CODE END I2C1_Init 0 */

  /* USER CODE BEGIN I2C1_Init 1 */

  /* USER CODE END I2C1_Init 1 */
  hi2c1.Instance = I2C1;
  hi2c1.Init.ClockSpeed = 400000;
  hi2c1.Init.DutyCycle = I2C_DUTYCYCLE_2;
  hi2c1.Init.OwnAddress1 = 0;
  hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c1.Init.OwnAddress2 = 0;
  hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN I2C1_Init 2 */

  /* USER CODE END I2C1_Init 2 */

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
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pins : GAIN_1_Pin GAIN_2_Pin GAIN_3_Pin GAIN_4_Pin */
  GPIO_InitStruct.Pin = GAIN_1_Pin|GAIN_2_Pin|GAIN_3_Pin|GAIN_4_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLDOWN;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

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

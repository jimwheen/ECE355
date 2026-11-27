//
// This file is part of the GNU ARM Eclipse distribution.
// Copyright (c) 2014 Liviu Ionescu.
//
// ----------------------------------------------------------------------------
// School: University of Victoria, Canada.
// Course: ECE 355 "Microprocessor-Based Systems".
// This is template code for Part 2 of Introductory Lab.
//
// See "system/include/cmsis/stm32f051x8.h" for register/bit definitions.
// See "system/src/cmsis/vectors_stm32f051x8.c" for handler declarations.
// ----------------------------------------------------------------------------
#include <stdio.h>
#include "diag/Trace.h"
#include "cmsis/cmsis_device.h"
// ----------------------------------------------------------------------------
//
// STM32F0 empty sample (trace via $(trace)).
//
// Trace support is enabled by adding the TRACE macro definition.
// By default the trace messages are forwarded to the $(trace) output,
// but can be rerouted to any device or completely suppressed, by
// changing the definitions required in system/src/diag/trace_impl.c
// (currently OS_USE_TRACE_ITM, OS_USE_TRACE_SEMIHOSTING_DEBUG/_STDOUT).
//
// ----- main() ---------------------------------------------------------------
// Sample pragmas to cope with warnings. Please note the related line at
// the end of this function, used to pop the compiler diagnostics status.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wmissing-declarations"
#pragma GCC diagnostic ignored "-Wreturn-type"
/* Definitions of registers and their bits are
  given in system/include/cmsis/stm32f051x8.h */
/* Clock prescaler for TIM2 timer: no prescaling */
#define myTIM2_PRESCALER ((uint16_t)0x0000)
/* Maximum possible setting for overflow */
#define myTIM2_PERIOD ((uint32_t)0xFFFFFFFF)


//added for push button
void myGPIOA_Init(void);


void myGPIOB_Init(void);
void myTIM2_Init(void);
void myEXTI_Init(void);
// Declare/initialize your global variables here...
// NOTE: You'll need at least one global variable
// (say, timerTriggered = 0 or 1) to indicate
// whether TIM2 has started counting or not.
volatile uint8_t sourceFreq = 0;
volatile uint16_t edgeCount = 0;
/*** Call this function to boost the STM32F0xx clock to 48 MHz ***/
void SystemClock48MHz( void )
{
	//
	// Disable the PLL
	//
	RCC->CR &= ~(RCC_CR_PLLON);
	//
	// Wait for the PLL to unlock
	//
	while (( RCC->CR & RCC_CR_PLLRDY ) != 0 );
	//
	// Configure the PLL for 48-MHz system clock
	//
	RCC->CFGR = 0x00280000;
	//
	// Enable the PLL
	//
	RCC->CR |= RCC_CR_PLLON;
	//
	// Wait for the PLL to lock
	//
	while (( RCC->CR & RCC_CR_PLLRDY ) != RCC_CR_PLLRDY );
	//
	// Switch the processor to the PLL clock source
	//
	RCC->CFGR = ( RCC->CFGR & (~RCC_CFGR_SW_Msk)) | RCC_CFGR_SW_PLL;
	//
	// Update the system with the new clock frequency
	//
	SystemCoreClockUpdate();
}
/*****************************************************************/
int main(int argc, char* argv[])
{
	SystemClock48MHz();
	trace_printf("This is Part 2 of Introductory Lab...\n");
	trace_printf("System clock: %u Hz\n", SystemCoreClock);
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGCOMPEN;  /* Enable SYSCFG clock */
	myGPIOA_Init();		/* Initialize I/O port PA */
	myGPIOB_Init();		/* Initialize I/O port PB */
	myTIM2_Init();		/* Initialize timer TIM2 */
	myEXTI_Init();		/* Initialize EXTI */
	while (1)
	{
		// Nothing is going on here...
	}
	return 0;
}

void myGPIOA_Init()
{
	/* Enable clock for GPIOA peripheral */
	RCC->AHBENR |= RCC_AHBENR_GPIOAEN;
	/* Configure PA0 as input */
	GPIOA->MODER &= ~(GPIO_MODER_MODER0);
	/* Ensure no pull-up/pull-down for PA0 */
	GPIOA->PUPDR &= ~(GPIO_PUPDR_PUPDR0);
}


void myGPIOB_Init()
{
	/* Enable clock for GPIOB peripheral */
	RCC->AHBENR |= RCC_AHBENR_GPIOBEN;
	/* Configure PB2 and PB3 as input */
	GPIOB->MODER &= ~(GPIO_MODER_MODER2 | GPIO_MODER_MODER3);
	/* Ensure no pull-up/pull-down for PB2 and PB3 */
	GPIOB->PUPDR &= ~(GPIO_PUPDR_PUPDR2 | GPIO_PUPDR_PUPDR3);
}


void myTIM2_Init()
{
	/* Enable clock for TIM2 peripheral */
	RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;
	/* Configure TIM2: buffer auto-reload, count up, stop on overflow,
	 * enable update events, interrupt on overflow only */
	TIM2->CR1 = ((uint16_t)0x008C);
	/* TRY TIM2->CR1 y */
	/* Set clock prescaler value */
	TIM2->PSC = myTIM2_PRESCALER;
	/* Set auto-reloaded delay */
	TIM2->ARR = myTIM2_PERIOD;
	/* Update timer registers */
	TIM2->EGR = ((uint16_t)0x0001);
	/* Assign TIM2 interrupt priority = 0 in NVIC */
	NVIC_SetPriority(TIM2_IRQn, 0);
	/* Enable TIM2 interrupts in NVIC */
	NVIC_EnableIRQ(TIM2_IRQn);
	/* Enable update interrupt generation */
	TIM2->DIER |= TIM_DIER_UIE;
}

void myEXTI_Init()
{
	/* Map EXTI2 line to PB2 */
	/* Note we changed this to 1 from 0 - also changed again for portability with push button*/
	SYSCFG->EXTICR[0] &= ~SYSCFG_EXTICR1_EXTI2_Msk;
	SYSCFG->EXTICR[0] |= SYSCFG_EXTICR1_EXTI2_PB;
	/* EXTI2 line interrupts: set rising-edge trigger */
	EXTI->RTSR |= EXTI_RTSR_TR2;
	/* Unmask interrupts from EXTI2 line */
	EXTI->IMR |= EXTI_IMR_MR2;
	/* Assign EXTI2 interrupt priority = 0 in NVIC */
	NVIC_SetPriority(EXTI2_3_IRQn, 0);
	/* Enable EXTI2 interrupts in NVIC */
	NVIC_EnableIRQ(EXTI2_3_IRQn);


	/* For push button and 555 timer mapping the EXTI lines (0 and 3)*/
	SYSCFG->EXTICR[0] &= ~(SYSCFG_EXTICR1_EXTI0_Msk | SYSCFG_EXTICR1_EXTI3_Msk);
	SYSCFG->EXTICR[0] |= (SYSCFG_EXTICR1_EXTI0_PA | SYSCFG_EXTICR1_EXTI3_PB);


	/* EXTI0 and EXTI3 line interrupts: set rising-edge trigger */
	EXTI->RTSR |= (EXTI_RTSR_TR0 | EXTI_RTSR_TR3);
	/* Unmask interrupts from EXTI0 and EXTI3 line */
	EXTI->IMR |= (EXTI_IMR_MR0 | EXTI_IMR_MR3);
	/* Assign EXTI0 interrupt priority = 1 in NVIC (note 0 and 1 are grouped, 2 and 3 are grouped, etc.) */
	NVIC_SetPriority(EXTI0_1_IRQn, 1);
	/* Enable EXTI2 interrupts in NVIC */
	NVIC_EnableIRQ(EXTI0_1_IRQn);
}

/* This handler is declared in system/src/cmsis/vectors_stm32f051x8.c */
void TIM2_IRQHandler()
{
	/* Check if update interrupt flag is indeed set */
	if ((TIM2->SR & TIM_SR_UIF) != 0)
	{
		trace_printf("\n*** Overflow! ***\n");
		/* Clear update interrupt flag */
		TIM2->SR &= ~TIM_SR_UIF;
		/* Restart stopped timer */
		TIM2->CR1 |= TIM_CR1_CEN;
	}
}


void EXTI0_1_IRQHandler()
{
	if ((EXTI->PR & EXTI_PR_PR0) != 0)
	{
		if (sourceFreq == 0)
		{
			sourceFreq = 1;
		}
		else
		{
			sourceFreq = 0;
		}

		/* Reset active timer/edge capture state on source switch */
		TIM2->CR1 &= ~(TIM_CR1_CEN);
		TIM2->CNT &= ~TIM_CNT_CNT;
		edgeCount = 0;

		/* Clear EXTI0 pending flag by writing 1 */
		EXTI->PR |= EXTI_PR_PR0;
	}
}

/* This handler is declared in system/src/cmsis/vectors_stm32f051x8.c */
void EXTI2_3_IRQHandler()
{
	// Declare/initialize your local variables here...
	//uint16_t edgeTime = 0;
	//uint16_t edgeFreq = 0;
	float edgeClock = 0;
	float edgeTime = 0;
	float edgeFreq = 0;
	uint8_t validEdge = 0;


	/* Check if EXTI2 interrupt pending flag is indeed set */
	if (sourceFreq == 0)
	{
		if ((EXTI->PR & EXTI_PR_PR2) != 0)
		{
			validEdge = 1;
		}
	}
	/* Check if EXTI2 interrupt pending flag is indeed set */
	else
	{
		if ((EXTI->PR & EXTI_PR_PR3) != 0)
		{
			validEdge = 1;
		}
	}

	if (validEdge != 0)
	{
		//
		// 1. If this is the first edge:
		if (edgeCount == 0) {
		//	- Clear count register (TIM2->CNT).
			TIM2->CNT &= ~TIM_CNT_CNT;
		//	- Start timer (TIM2->CR1).
			TIM2->CR1 |= TIM_CR1_CEN;
			edgeCount++;
		}
		//    Else (this is the second edge):
		else {
			//	- Stop timer (TIM2->CR1).
			TIM2->CR1 &= ~(TIM_CR1_CEN);
			//	- Read out count register (TIM2->CNT).
			edgeClock = TIM2->CNT;
			edgeFreq = SystemCoreClock / edgeClock;
			edgeTime = edgeClock / SystemCoreClock;
			trace_printf("Edge Frequency: %f \n", edgeFreq);
			trace_printf("Edge Time: %f \n", edgeTime);
			edgeCount = 0;
		}



		//	- Calculate signal period and frequency.
		//	- Print calculated values to the console.
		//	  NOTE: Function trace_printf does not work
		//	  with floating-point numbers: you must use
		//	  "unsigned int" type to print your signal
		//	  period and frequency.
		//
		//
	}
	// 2. Clear EXTI2 interrupt pending flag (EXTI->PR).
	// NOTE: A pending register (PR) bit is cleared
	// by writing 1 to it.
	EXTI->PR |= (EXTI_PR_PR2 | EXTI_PR_PR3);
}
#pragma GCC diagnostic pop
// ----------------------------------------------------------------------------



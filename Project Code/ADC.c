//

// This file is part of the GNU ARM Eclipse distribution.

// Copyright (c) 2014 Liviu Ionescu.

//


// ----------------------------------------------------------------------------


#include <stdio.h>

#include "diag/Trace.h"

#include <string.h>

#include "cmsis/cmsis_device.h"



// ----- main() ---------------------------------------------------------------


// Sample pragmas to cope with warnings. Please note the related line at

// the end of this function, used to pop the compiler diagnostics status.

#pragma GCC diagnostic push

#pragma GCC diagnostic ignored "-Wunused-parameter"

#pragma GCC diagnostic ignored "-Wmissing-declarations"

#pragma GCC diagnostic ignored "-Wreturn-type"



void myGPIOA_Init( void );
void myADC_Init( void );
void myADC_Disable( void );
void myADC_Enable( void );
void myADC_Calibrate( void );
uint16_t myADC_Read(void);


volatile uint8_t CalibrationFactor;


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
// Configure the PLL for a 48MHz system clock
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




int main(int argc, char* argv[])

{
	SystemClock48MHz(); /* Speed up System Clock to 48Mhz */
	myGPIOA_Init();
    myADC_Init();

	while (1)
	{
        trace_printf("Potentiometer: %u \n", myADC_Read());
	}
}


void myGPIOA_Init( void )
{
	/* Enable clock for GPIOA peripheral registers*/
	RCC->AHBENR |= RCC_AHBENR_GPIOAEN;

	/* Clear the MODER register*/
	GPIOA->MODER &= ~(GPIO_MODER_MODER1);

	/* Configure PA1 as analog (moder=11)*/
	GPIOA->MODER |= (GPIO_MODER_MODER1);

	/* Ensure push-pull mode selected for PA1 */
	GPIOA->OTYPER &= ~(GPIO_OTYPER_OT_1);

	/* Ensure no pull-up/pull-down for PA1 */
	GPIOA->PUPDR &= ~(GPIO_PUPDR_PUPDR1);

}

void myADC_Init( void ){
    /* Enable clock for ADC registers*/
	RCC->APB2ENR |= RCC_APB2ENR_ADCEN;

    /* Enable asynchronous clock for ADC */
	ADC1->CFGR2 &= ~(ADC_CFGR2_CKMODE);			// make the ADC use the oscillator
	RCC->CR2 |= RCC_CR2_HSI14ON;                // Turn on HSI14 oscillator 
	while ((RCC->CR2 & RCC_CR2_HSI14RDY) == 0); // Wait until HSI14 is ready

    myADC_Disable();
    myADC_Calibrate();

    /* Configuration */
    ADC1->CFGR1 &= ~(ADC_CFGR1_RES);    //setting the data resolution of ADC to 12 bits (max) by setting it to 00
    ADC1->CFGR1 &= ~(ADC_CFGR1_ALIGN);  //Right alignment (DAC later on expects a right aligned value, so kept it consistent)
    ADC1->CFGR1 |= ADC_CFGR1_OVRMOD;    //Contents are overwritten when an overrun is detected. We want the newest value to be held
    ADC1->CFGR1 |= ADC_CFGR1_CONT;      //Continuous conversion mode. Potentiometer's value should continuously be converted
    ADC1->CHSELR = ADC_CHSELR_CHSEL1;   //Select channel 1, PA1 is connected to channel 1
    ADC1->SMPR |= ADC_SMPR_SMP;         //Sampling time selection set to 239.5 ADC clock cycles. Want the longer sample rate to get more accurate measurements

    myADC_Enable();
    ADC1->CR |= ADC_CR_ADSTART; //Starts the conversion

}


void myADC_Disable( void ){
	/* Check if the ADC is not already disabled */
    if((ADC1->CR & ADC_CR_ADEN)!= 0){

    	/* 1. Check that ADSTART=0 in the ADC_CR register to ensure that no conversion is ongoing */
		if ((ADC1->CR & ADC_CR_ADSTART) != 0){         //if ADstart is not 0
			ADC1->CR |= ADC_CR_ADSTP;                  //Request a stop
			while ((ADC1->CR & ADC_CR_ADSTP) !=0);     //wait until hardware resets ADSTP automatically
		}


		/* 2. Set ADDIS=1 in the ADC_CR register. */
		ADC1->CR |= ADC_CR_ADDIS;

		/* 3. If required by the application, wait until ADEN=0 in the ADC_CR register, indicating that
			the ADC is fully disabled (ADDIS is automatically reset once ADEN=0). */
		while((ADC1->CR & ADC_CR_ADEN) != 0);
    }
}

void myADC_Calibrate( void ){ //this should probably just return the value
    /* 1. Ensure that ADEN=0. */
    if ((ADC1->CR & ADC_CR_ADEN) != 0) {
        myADC_Disable();
    }

    /* 2. Set ADCAL=1 */
    ADC1->CR |= ADC_CR_ADCAL;

    /* 3. Wait until ADCAL=0 */
    while((ADC1->CR & ADC_CR_ADCAL) != 0);

    /* 4. The calibration factor can be read from bits 6:0 of ADC_DR */
    CalibrationFactor = (ADC1->DR & 0x7F); //Do we even need to read this?

}

void myADC_Enable( void ){
    /* 1. Set ADEN=1 in the ADC_CR register */
    ADC1->CR |= ADC_CR_ADEN;

    /* 2. Wait until ADRDY=1 in the ADC_ISR register (ADRDY is set after the ADC startup
    * time). */
    while((ADC1->ISR & ADC_ISR_ADRDY) == 0);
}

uint16_t myADC_Read(void){
    while((ADC1->ISR & ADC_ISR_EOC) == 0);  //waiting for end of conversion flag (EOC) to be 1. ie finished conversion
    return(uint16_t)(ADC1->DR & 0x0FFF);                 //read the value
}

#pragma GCC diagnostic pop

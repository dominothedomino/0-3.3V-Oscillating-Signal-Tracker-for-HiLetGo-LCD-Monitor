#include <stdio.h>
#include <stdint.h>
#include <ti/devices/msp/msp.h>
#include "../inc/ST7735.h"
#include "../inc/Clock.h"
#include "../inc/LaunchPad.h"
#include "../inc/TExaS.h"
#include "../inc/Timer.h"
#include "../inc/ADC1.h"
#include "../inc/DAC5.h"

//uses modified files from Dr. Valvano and Dr. Yerraballi
//code for sampling at a frequency of 20KHz so that a beat machine can be made

void PLL_Init(void){ // set phase lock loop (PLL)
  // Clock_Init40MHz(); // run this line for 40MHz
  Clock_Init80MHz(0);   // run this line for 80MHz
}

uint8_t TExaS_LaunchPadLogicPB27PB26(void){
  return (0x80|((GPIOB->DOUT31_0>>26)&0x03));
}

//global var
uint32_t Data;        // 12-bit ADC
uint32_t ADCFlag;     // define a semaphore
uint32_t Time;
void VCOADCinit(void);
uint32_t readADC(void);
void VCOvout(uint32_t);

//init ADC for the VCO for ADC1 channel 5, PB18
void VCOADCinit(void){
  ADC1->ULLMEM.GPRCM.RSTCTL =  0xB1000003;
  ADC1->ULLMEM.GPRCM.PWREN = 0x26000001;
  Clock_Delay(24);

// can change these next 3 lines for what we want
  ADC1->ULLMEM.GPRCM.CLKCFG = 0xA9000000; // 4) ULPCLK
  ADC1->ULLMEM.CLKFREQ = 7; // 5) 40-48 MHz
  ADC1->ULLMEM.CTL0 = 0x03010000; // 6) divide by 8


  ADC1->ULLMEM.CTL1 = 0x00000000;
  ADC1->ULLMEM.CTL2 = 0x00000000;

  ADC1->ULLMEM.MEMCTL[0] = 2;   //changes to channel 5 on ADC 1
  ADC1->ULLMEM.SCOMP0 = 0;
  ADC1->ULLMEM.CPU_INT.IMASK = 0;
}

uint32_t readADC(void){
  ADC1->ULLMEM.CTL0 |= 0x00000001;             // 1) enable conversions
  ADC1->ULLMEM.CTL1 |= 0x00000100;             // 2) start ADC
  uint32_t volatile delay=ADC1->ULLMEM.STATUS; // 3) time to let ADC start
  while((ADC1->ULLMEM.STATUS&0x01)==0x01){}    // 4) wait for completion
  return ADC1->ULLMEM.MEMRES[0];               // 5) 12-bit result    
}

void TIMG0_IRQHandler(void){
    if((TIMG0->CPU_INT.IIDX) == 1){
        Data = readADC();
        ADCFlag = 1;
        Time++;
    }
}

void VCOvout(uint32_t vcodata){
    uint32_t realData = (vcodata * 3300)/4095;
    uint32_t whole = realData/1000;
    uint32_t first = (realData%1000) / 100;
    uint32_t second = (realData%100) / 10;
    uint32_t third = (realData%10);
    ST7735_OutChar(whole + '0');
    ST7735_OutChar('.');
    ST7735_OutChar(first + '0');
    ST7735_OutChar(second + '0');
    ST7735_OutChar(third + '0');
}

int main(){
    __disable_irq();
    PLL_Init();
    LaunchPad_Init();
    ST7735_InitPrintf(INITR_BLACKTAB);
    ST7735_FillScreen(ST7735_BLACK);
    ST7735_SetRotation(1);
    VCOADCinit();   //set up adc
    TExaS_Init(0,0,&TExaS_LaunchPadLogicPB27PB26); // PB27 and PB26 initialization so that we can toggle lights to tell when int is happening
    ST7735_PlotClear(0, 4095);      //set up screen
    TimerG0_IntArm(50, 40, 0);      //set up tim g0
    ADCFlag = 0;
    Time = 0;
    __enable_irq();


    while(1){
        //wait for interrupt indefinitely
        if(ADCFlag){
            ADCFlag = 0;
            GPIOB->DOUTTGL31_0 = RED; //toggle for when interrupt happens
            ST7735_SetCursor(0, 0);
            VCOvout(Data);      //outputs actual voltage on top right
        }
        Time++;
        if((Time%15) == 0){
            ST7735_PlotPoint(Data);
            //might do next line instead
            //ST7735_PlotNext();
            ST7735_PlotNextErase();         //check if you can erase so that the plotting isn't 2 Hz
        }
    }
}
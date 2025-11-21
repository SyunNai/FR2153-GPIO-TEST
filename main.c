#include <msp430.h> 
#include <stdint.h>

void Software_Trim();

const uint8_t MCLK_FREQ_MHZ = 8;    //8MHz
 /**
 * main.c
 */
int main(void){

    volatile uint8_t ho;
    volatile uint16_t i=0;
    WDTCTL = WDTPW | WDTHOLD;                                                   //Stop watch-dog timer
    /********** clock setup **************************************************/
    __bis_SR_register(SCG0);                                                    //disable FLL
    CSCTL0 = 0;                                                                 //default
    CSCTL0_H = 0xA5;                                                            //unlock password for clock system
    CSCTL3 |= SELREF__REFOCLK;                                                  //FLL reference = REFOCLK
    CSCTL1 = DCOFTRIMEN_1 | DCOFTRIM0 | DCOFTRIM1 | DCORSEL_3;                  //enable frequency trim, DCOFTRIM=3, DCO Range = 8MHz
    CSCTL2 = FLLD_0 + 243;                                                      //DCODIV = 8MHz
    __delay_cycles(3);                                                          //wait 3clock
    __bic_SR_register(SCG0);                                                    //enable FLL
    Software_Trim();                                                            //Software Trim to get the best DCOFTRIM value
    CSCTL4 = SELMS__DCOCLKDIV | SELA__REFOCLK;                                  //set default REFO(~32768Hz) as ACLK source, ACLK = 32768Hz
    CSCTL0_H = 0;                                                               //lock password for clock system
    /********** unlock GPIO configure ****************************************/
    /* FRAMデバイスは、起動時GPIOが高インピーダンスモードになっている。これを無効にしないとGPIOが使えない。
     * これは、PM5CTL0 レジスタの LOCKLPM5 ビットをクリアすることで実行できる。
     * LOCKLPM5 ビットがクリアされていない場合、すべてのGPIOピンはデフォルトのハイインピーダンスモードのままとなる。 */
    PM5CTL0 &= ~LOCKLPM5;                                                       //unlocks GPIO high-impedance to be activate
    /********** configure GPIO ***********************************************/
    P6SEL0 = 0;                                                                 //P6 as GPIO
    P6SEL1 = 0;                                                                 //P6 as GPIO
    P6DIR = 0x3F;                                                               //P6.5～P6.0 as output
    P6OUT = 0;
    P3SEL0 = 0;                                                                 //P3 as GPIO
    P3SEL1 = 0;                                                                 //P3 as GPIO
    P3DIR |= BIT0 | BIT1;                                                       //P3.0 P3.1 as output
    P2SEL0 = 0;                                                                 //P2 as GPIO
    P2SEL1 = 0;                                                                 //P2 as GPIO
    P2DIR &= ~(BIT0 + BIT1 + BIT2);                                             //P2.0 P2.1 P2.2 as SW input
    P1DIR = BIT0 | BIT1 | BIT2;                                                 //as test terminal, other P1.x = input



    while(1){


        P1OUT ^= BIT2;          //test pin
        __delay_cycles(8000);   //delay 1mS


    }
}



/*****************************************************************************/
/********** clock setup trimming MCLK,SMCLK (TI sample code) *****************/
/*****************************************************************************/
void Software_Trim(){
    unsigned int oldDcoTap = 0xffff;
    unsigned int newDcoTap = 0xffff;
    unsigned int newDcoDelta = 0xffff;
    unsigned int bestDcoDelta = 0xffff;
    unsigned int csCtl0Copy = 0;
    unsigned int csCtl1Copy = 0;
    unsigned int csCtl0Read = 0;
    unsigned int csCtl1Read = 0;
    unsigned int dcoFreqTrim = 3;
    unsigned char endLoop = 0;

    do{
        CSCTL0 = 0x100;                         // DCO Tap = 256
        do{
            CSCTL7 &= ~DCOFFG;                  // Clear DCO fault flag
        }while (CSCTL7 & DCOFFG);               // Test DCO fault flag

        __delay_cycles((unsigned int)3000 * MCLK_FREQ_MHZ);// Wait FLL lock status (FLLUNLOCK) to be stable
                                                           // Suggest to wait 24 cycles of divided FLL reference clock
        while((CSCTL7 & (FLLUNLOCK0 | FLLUNLOCK1)) && ((CSCTL7 & DCOFFG) == 0));

        csCtl0Read = CSCTL0;                   // Read CSCTL0
        csCtl1Read = CSCTL1;                   // Read CSCTL1

        oldDcoTap = newDcoTap;                 // Record DCOTAP value of last time
        newDcoTap = csCtl0Read & 0x01ff;       // Get DCOTAP value of this time
        dcoFreqTrim = (csCtl1Read & 0x0070)>>4;// Get DCOFTRIM value

        if(newDcoTap < 256){                    // DCOTAP < 256
            newDcoDelta = 256 - newDcoTap;     // Delta value between DCPTAP and 256
            if((oldDcoTap != 0xffff) && (oldDcoTap >= 256)) // DCOTAP cross 256
                endLoop = 1;                   // Stop while loop
            else{
                dcoFreqTrim--;
                CSCTL1 = (csCtl1Read & (~DCOFTRIM)) | (dcoFreqTrim<<4);
            }
        }else{                                   // DCOTAP >= 256
            newDcoDelta = newDcoTap - 256;     // Delta value between DCPTAP and 256
            if(oldDcoTap < 256)                // DCOTAP cross 256
                endLoop = 1;                   // Stop while loop
            else{
                dcoFreqTrim++;
                CSCTL1 = (csCtl1Read & (~DCOFTRIM)) | (dcoFreqTrim<<4);
            }
        }
        if(newDcoDelta < bestDcoDelta){         // Record DCOTAP closest to 256
            csCtl0Copy = csCtl0Read;
            csCtl1Copy = csCtl1Read;
            bestDcoDelta = newDcoDelta;
        }
    }while(endLoop == 0);                      // Poll until endLoop == 1

    CSCTL0 = csCtl0Copy;                       // Reload locked DCOTAP
    CSCTL1 = csCtl1Copy;                       // Reload locked DCOFTRIM
    while(CSCTL7 & (FLLUNLOCK0 | FLLUNLOCK1)); // Poll until FLL is locked
}

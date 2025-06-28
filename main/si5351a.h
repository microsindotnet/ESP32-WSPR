#ifndef SI5351A_H
#define SI5351A_H

// Определения регистров:
#define SI_CLK0_CONTROL 16
#define SI_CLK1_CONTROL 17
#define SI_CLK2_CONTROL 18
#define SI_SYNTH_PLL_A  26
#define SI_SYNTH_PLL_B  34
#define SI_SYNTH_MS_0   42
#define SI_SYNTH_MS_1   50
#define SI_SYNTH_MS_2   58
#define SI_PLL_RESET    177

// Коэффициенты соотношения R-division:
#define SI_R_DIV_1      0x00     //0b00000000
#define SI_R_DIV_2      0x10     //0b00010000
#define SI_R_DIV_4      0x20     //0b00100000
#define SI_R_DIV_8      0x30     //0b00110000
#define SI_R_DIV_16     0x40     //0b01000000
#define SI_R_DIV_32     0x50     //0b01010000
#define SI_R_DIV_64     0x60     //0b01100000
#define SI_R_DIV_128    0x70     //0b01110000

#define SI_CLK_SRC_PLL_A   0x00  //0b00000000
#define SI_CLK_SRC_PLL_B   0x20  //0b00100000

#endif //SI5351A_H


/*

  ucg_dev_tft_128x160_st7789.c
  
  ST7789 with 4-Wire SPI (SCK, SDI, CS, D/C and optional reset)

  Universal uC Color Graphics Library
  
  Copyright (c) 2014, olikraus@gmail.com
  All rights reserved.

  Redistribution and use in source and binary forms, with or without modification, 
  are permitted provided that the following conditions are met:

  * Redistributions of source code must retain the above copyright notice, this list 
    of conditions and the following disclaimer.
    
  * Redistributions in binary form must reproduce the above copyright notice, this 
    list of conditions and the following disclaimer in the documentation and/or other 
    materials provided with the distribution.

  THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND 
  CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, 
  INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF 
  MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE 
  DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR 
  CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, 
  SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT 
  NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; 
  LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER 
  CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, 
  STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) 
  ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF 
  ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.  

*/

#include "ucg.h"

//static const uint8_t ucg_dev_ssd1351_128x128_init_seq[] PROGMEM = {
static const ucg_pgm_uint8_t ucg_tft_240x320_st7789_init_seq[] = {
  UCG_CFG_CD(0,1),				/* DC=0 for command mode, DC=1 for data and args */
  UCG_RST(1),					
  UCG_CS(1),					/* disable chip */
  UCG_DLY_MS(5),
  UCG_RST(0),					
  UCG_DLY_MS(5),
  UCG_RST(1),
  UCG_DLY_MS(50),
  UCG_CS(0),					/* enable chip */
  
  UCG_C10(0x011),				/* sleep out */
  UCG_DLY_MS(10),
  UCG_C10(0x013),				/* normal display on */

  //UCG_C10(0x20), 				/* not inverted */
  UCG_C10(0x21), 				/* inverted (normally black IPS panel) */

  UCG_C11(0x03a, 0x066), 		/* set pixel format to 18 bit */
  //UCG_C11(0x03a, 0x055), 		/* set pixel format to 16 bit */
  UCG_C12(0x0b0, 0x000, 0x0f0), 	/* RAMCTRL: proper 18-bit RGB bit mapping (EPF=3) */

  /* ST7789V power, VCOM and frame rate settings */
  UCG_C15(0x0b2, 0x00c, 0x00c, 0x000, 0x033, 0x033), 	/* porch control */
  UCG_C11(0x0b7, 0x035), 		/* gate control */
  UCG_C11(0x0bb, 0x01a), 		/* VCOMS setting */
  UCG_C11(0x0c0, 0x02c), 		/* LCM control */
  UCG_C11(0x0c2, 0x001), 		/* VDV and VRH command enable */
  UCG_C11(0x0c3, 0x00f), 		/* VRH set */
  UCG_C11(0x0c4, 0x020), 		/* VDV set */
  UCG_C11(0x0c6, 0x00f), 		/* frame rate control (60Hz) */
  UCG_C12(0x0d0, 0x0a4, 0x0a1), 	/* power control 1 */

  /* Gamma curve tuned for IPS INVON */
  0x1e, 0x0e0, 0x070, 0x004, 0x008, 0x009, 0x009, 0x005, 0x02a, 0x033, 0x041, 0x007, 0x013, 0x013, 0x029, 0x02f,
  0x1e, 0x0e1, 0x070, 0x003, 0x009, 0x00a, 0x009, 0x006, 0x02b, 0x034, 0x041, 0x007, 0x012, 0x014, 0x028, 0x02e,

  UCG_C10(0x029), 				/* display on */

  //UCG_C11(0x036, 0x008),		/* memory control (BGR) */
  UCG_C11(0x036, 0x000),		/* memory control (RGB) */
  
  UCG_C14(0x02a, 0x000, 0x000, 0x000, 0x0ef), 	/* Horizontal GRAM Address Set */
  UCG_C14(0x02b, 0x000, 0x000, 0x001, 0x03f), 	/* Vertical GRAM Address Set */
  UCG_C10(0x02c), 				/* Write Data to GRAM */

  UCG_CS(1),					/* disable chip */
  UCG_END(),					/* end of sequence */
};

ucg_int_t ucg_dev_st7789_18x240x320(ucg_t *ucg, ucg_int_t msg, void *data)
{
  switch(msg)
  {
    case UCG_MSG_DEV_POWER_UP:
      /* 1. Call to the controller procedures to setup the com interface */
      if ( ucg_dev_ic_st7789_18(ucg, msg, data) == 0 )
	return 0;

      /* 2. Send specific init sequence for this display module */
      ucg_com_SendCmdSeq(ucg, ucg_tft_240x320_st7789_init_seq);
      
      return 1;
      
    case UCG_MSG_DEV_POWER_DOWN:
      /* let do power down by the conroller procedures */
      return ucg_dev_ic_st7789_18(ucg, msg, data);  
    
    case UCG_MSG_GET_DIMENSION:
      ((ucg_wh_t *)data)->w = 240;
      ((ucg_wh_t *)data)->h = 320;
      return 1;
  }
  
  /* all other messages are handled by the controller procedures */
  return ucg_dev_ic_st7789_18(ucg, msg, data);  
}

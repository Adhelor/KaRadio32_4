/*

  ucg_dev_tft_240x320_ili9341.c
  
  ILI9341 with 4-Wire SPI (SCK, SDI, CS, D/C and optional reset)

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

static const ucg_pgm_uint8_t ucg_tft_240x320_ili9341_init_seq[] = {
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

  UCG_C10(0x20), 				/* not inverted */
  //UCG_C10(0x21), 				/* inverted */

  UCG_C11(0x03a, 0x066), 		/* set pixel format to 18 bit */
  //UCG_C11(0x03a, 0x055), 		/* set pixel format to 16 bit */

  UCG_C14(0x0b6, 0x00a, 0x082 | (1<<5), 0x027, 0x000), 	/* display function control */
  
  /* Power & VCOM tuning (deeper blacks on TN panels) */
  UCG_C11(0x0c0, 0x023), 		/* power control 1: VRH (try 0x20..0x26) */
  UCG_C11(0x0c1, 0x010), 		/* power control 2: SAP/BT */
  UCG_C12(0x0c5, 0x02d, 0x034), 	/* VCOM control 1: lower 1st byte (0x28..0x36) = darker blacks */
  UCG_C11(0x0c7, 0x082), 		/* VCOM control 2: VMF offset (0x80..0x86, avoid large negative values) */

  UCG_C15(0x0cb, 0x039, 0x02c, 0x000, 0x034, 0x002), 	/* power control A */
  UCG_C13(0x0cf, 0x000, 0x0c1, 0x030), 	/* power control B */
  UCG_C13(0x0e8, 0x085, 0x000, 0x078), 	/* driver timing control A */
  UCG_C12(0x0ea, 0x000, 0x000), 	/* driver timing control B */
  UCG_C14(0x0ed, 0x064, 0x003, 0x012, 0x081), 	/* power on sequence control */
  UCG_C11(0x0f7, 0x020), 		/* pump ratio control */

  /* Gamma correction */
  UCG_C11(0x0f2, 0x000), 		/* 3Gamma disable */
  UCG_C11(0x026, 0x001), 		/* gamma curve selected */
  0x1f, 0x0e0, 0x00f, 0x02a, 0x028, 0x008, 0x00e, 0x008, 0x054, 0x0a9, 0x043, 0x00a, 0x00f, 0x000, 0x000, 0x000, 0x000,
  0x1f, 0x0e1, 0x000, 0x015, 0x017, 0x007, 0x011, 0x006, 0x02b, 0x056, 0x03c, 0x005, 0x010, 0x00f, 0x03f, 0x03f, 0x00f,

  UCG_C10(0x029), 				/* display on */
  UCG_C11(0x036, 0x008), 		/* memory control (BGR) */
  UCG_C14(0x02a, 0x000, 0x000, 0x000, 0x0ef), 	/* Horizontal GRAM Address Set */
  UCG_C14(0x02b, 0x000, 0x000, 0x001, 0x03f), 	/* Vertical GRAM Address Set */
  UCG_C10(0x02c), 				/* Write Data to GRAM */

  UCG_CS(1),					/* disable chip */
  UCG_END(),					/* end of sequence */
};


ucg_int_t ucg_dev_ili9341_18x240x320(ucg_t *ucg, ucg_int_t msg, void *data)
{
  switch(msg)
  {
    case UCG_MSG_DEV_POWER_UP:
      /* 1. Call to the controller procedures to setup the com interface */
      if ( ucg_dev_ic_ili9341_18(ucg, msg, data) == 0 )
	return 0;

      /* 2. Send specific init sequence for this display module */
      ucg_com_SendCmdSeq(ucg, ucg_tft_240x320_ili9341_init_seq);
      
      return 1;
      
    case UCG_MSG_DEV_POWER_DOWN:
      /* let do power down by the conroller procedures */
      return ucg_dev_ic_ili9341_18(ucg, msg, data);  
    
    case UCG_MSG_GET_DIMENSION:
      ((ucg_wh_t *)data)->w = 240;
      ((ucg_wh_t *)data)->h = 320;
      return 1;
  }
  
  /* all other messages are handled by the controller procedures */
  return ucg_dev_ic_ili9341_18(ucg, msg, data);  
}

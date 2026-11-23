/*

  ucg_dev_ic_st7789.c

  Specific code for the st7789 controller (TFT displays)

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
static int LastDir = -1;
static int16_t LastX = -1;
static int16_t LastY = -1;


const ucg_pgm_uint8_t ucg_st7789_set_pos_dir0_seq[] =
    {
        /* 0x000 horizontal increment (dir = 0) */
        /* 0x000 vertical increment (dir = 1) */
        /* 0x040 horizontal deccrement (dir = 2) */
        /* 0x080 vertical deccrement (dir = 3) */
        UCG_C11(0x036, 0x000),
        UCG_C10(0x02a), UCG_VARX(0, 0x00, 0), UCG_VARX(0, 0x0ff, 0), UCG_A2(0x000, 0x0ef), /* set x position */
        UCG_C10(0x02b), UCG_VARY(8, 0x01, 0), UCG_VARY(0, 0x0ff, 0), UCG_A2(0x001, 0x03f), /* set y position */
        UCG_C10(0x02c), /* write to RAM */
        UCG_DATA(),     /* change to data mode */
        UCG_END()};

const ucg_pgm_uint8_t ucg_st7789_set_pos_dir0_sy_seq[] =
    {
        UCG_C10(0x02a), UCG_VARX(0, 0x00, 0), UCG_VARX(0, 0x0ff, 0), UCG_A2(0x000, 0x0ef), /* set x position */
        UCG_C10(0x02c),                                                                    /* write to RAM */
        UCG_DATA(),                                                                        /* change to data mode */
        UCG_END()};
const ucg_pgm_uint8_t ucg_st7789_set_pos_chg_dir0_sy_seq[] =
    {
        UCG_C11(0x036, 0x000),
        UCG_C10(0x02a), UCG_VARX(0, 0x00, 0), UCG_VARX(0, 0x0ff, 0), UCG_A2(0x000, 0x0ef), /* set x position */
        UCG_C10(0x02c),                                                                    /* write to RAM */
        UCG_DATA(),                                                                        /* change to data mode */
        UCG_END()};

const ucg_pgm_uint8_t ucg_st7789_set_pos_dir1_seq[] =
    {
        UCG_C11(0x036, 0x000),
        UCG_C10(0x02a), UCG_VARX(0, 0x00, 0), UCG_VARX(0, 0x0ff, 0), UCG_VARX(0, 0x00, 0), UCG_VARX(0, 0x0ff, 0), /* set x position */
        UCG_C10(0x02b), UCG_VARY(8, 0x01, 0), UCG_VARY(0, 0x0ff, 0), UCG_A2(0x001, 0x03f),                        /* set y position */
        UCG_C10(0x02c), /* write to RAM */
        UCG_DATA(),     /* change to data mode */
        UCG_END()};
const ucg_pgm_uint8_t ucg_st7789_set_pos_dir1_sx_seq[] =
    {
        // UCG_CS(0),					/* enable chip */
        UCG_C10(0x02b), UCG_VARY(8, 0x01, 0), UCG_VARY(0, 0x0ff, 0), UCG_A2(0x001, 0x03f), /* set y position */
        UCG_C10(0x02c), /* write to RAM */
        UCG_DATA(),     /* change to data mode */
        UCG_END()};
const ucg_pgm_uint8_t ucg_st7789_set_pos_dir2_seq[] =
    {
        UCG_C11(0x036, 0x040),
        UCG_C10(0x02a), UCG_VARX(0, 0x00, 0), UCG_VARX(0, 0x0ff, 0), UCG_A2(0x000, 0x0ef), /* set x position */
        UCG_C10(0x02b), UCG_VARY(8, 0x01, 0), UCG_VARY(0, 0x0ff, 0), UCG_A2(0x001, 0x03f), /* set y position */

        UCG_C10(0x02c), /* write to RAM */
        UCG_DATA(),     /* change to data mode */
        UCG_END()};
const ucg_pgm_uint8_t ucg_st7789_set_pos_chg_dir2_sy_seq[] =
    {
        UCG_C11(0x036, 0x040),
        UCG_C10(0x02a), UCG_VARX(0, 0x00, 0), UCG_VARX(0, 0x0ff, 0), UCG_A2(0x000, 0x0ef), /* set x position */
        UCG_C10(0x02c),                                                                    /* write to RAM */
        UCG_DATA(),                                                                        /* change to data mode */
        UCG_END()};
const ucg_pgm_uint8_t ucg_st7789_set_pos_dir3_seq[] =
    {
        UCG_C11(0x036, 0x080),
        UCG_C10(0x02a), UCG_VARX(0, 0x00, 0), UCG_VARX(0, 0x0ff, 0), UCG_VARX(0, 0x00, 0), UCG_VARX(0, 0x0ff, 0), /* set x position */
        UCG_C10(0x02b), UCG_VARY(8, 0x01, 0), UCG_VARY(0, 0x0ff, 0), UCG_A2(0x001, 0x03f),                        /* set y position */

        UCG_C10(0x02c), /* write to RAM */
        UCG_DATA(),     /* change to data mode */
        UCG_END()};

static void ucg_st7789_send_pos(ucg_t *ucg, uint8_t dir)
{
  const ucg_pgm_uint8_t *seq;
  int16_t cur_x = ucg->arg.pixel.pos.x + ucg->display_offset.x;
  int16_t cur_y = ucg->arg.pixel.pos.y + ucg->display_offset.y;

  ucg_com_SetCSLineStatus(ucg, 0); /* enable chip */

  if ((dir & 1) == 0) /* dir 0 lub 2: staly wiersz Y */
  {
    const ucg_pgm_uint8_t *base = (dir == 0) ? ucg_st7789_set_pos_dir0_seq : ucg_st7789_set_pos_dir2_seq;
    if (LastDir == dir)
    {
      if (LastY == cur_y)
      {
        seq = ucg_st7789_set_pos_dir0_sy_seq;
      }
      else
      {
        seq = base + 3; /* skip the first 3 bytes (command and address) */
        LastY = cur_y;
      }
    }
    else
    {
      if (LastY == cur_y)
      {
        seq = (dir == 0) ? ucg_st7789_set_pos_chg_dir0_sy_seq : ucg_st7789_set_pos_chg_dir2_sy_seq;
      }
      else
      {
        seq = base;
        LastY = cur_y;
      }
      LastDir = dir;
      LastX = -1;
    }
  }
  else /* dir 1 lub 3: stala kolumna X */
  {
    const ucg_pgm_uint8_t *base = (dir == 1) ? ucg_st7789_set_pos_dir1_seq : ucg_st7789_set_pos_dir3_seq;
    if (LastDir == dir)
    {
      if (LastX == cur_x)
      {
        seq = ucg_st7789_set_pos_dir1_sx_seq;
      }
      else
      {
        seq = base + 3;
        LastX = cur_x;
      }
    }
    else
    {
      seq = base;
      LastDir = dir;
      LastX = cur_x;
    }
    LastY = cur_y; /* dir1/3 zawsze ustawiaja 0x2B, wiec LastY pozostaje aktualne */
  }

  ucg_com_SendCmdSeq(ucg, seq);
}

ucg_int_t ucg_handle_st7789_l90bf(ucg_t *ucg)
{
  if (ucg_clip_l90tc(ucg) != 0)
  {
    ucg_int_t tmp;
    ucg_int_t rem = ucg->arg.len;
    unsigned char pixmap = ucg_pgm_read(ucg->arg.bitmap);
    uint8_t bitcnt = ucg->arg.pixel_skip;
    uint8_t buf[BF_BATCH_PX * 3];

    pixmap <<= bitcnt;

    switch (ucg->arg.dir)
    {
    case 0:
      ucg_st7789_send_pos(ucg, 0);
      break;
    case 1:
      ucg_st7789_send_pos(ucg, 1);
      break;
    case 2:
      tmp = ucg->arg.pixel.pos.x;
      ucg->arg.pixel.pos.x = 239 - tmp;
      ucg_st7789_send_pos(ucg, 2);
      ucg->arg.pixel.pos.x = tmp;
      break;
    case 3:
    default:
      tmp = ucg->arg.pixel.pos.y;
      ucg->arg.pixel.pos.y = 319 - tmp;
      ucg_st7789_send_pos(ucg, 3);
      ucg->arg.pixel.pos.y = tmp;
      break;
    }

    while (rem > 0)
    {
      uint16_t batch = (rem > BF_BATCH_PX) ? BF_BATCH_PX : (uint16_t)rem;
      uint8_t *dst = buf;

      for (uint16_t j = 0; j < batch; j++)
      {
        uint8_t color_idx = ((pixmap & 128) != 0) ? 0 : 1;
        const uint8_t *col = ucg->arg.rgb[color_idx].color;
        *dst++ = *col++;
        *dst++ = *col++;
        *dst++ = *col;

        pixmap <<= 1;
        bitcnt++;
        if (bitcnt >= 8)
        {
          ucg->arg.bitmap++;
          pixmap = ucg_pgm_read(ucg->arg.bitmap);
          bitcnt = 0;
        }
      }

      ucg_com_SendString(ucg, batch * 3, buf);
      rem -= batch;
    }

    ucg_com_SetCSLineStatus(ucg, 1); /* disable chip */
    return 1;
  }
  return 0;
}
ucg_int_t ucg_handle_st7789_l90fx(ucg_t *ucg)
{
  uint8_t c[3];
  ucg_int_t tmp;
  if (ucg_clip_l90fx(ucg) != 0)
  {
    switch (ucg->arg.dir)
    {
    case 0:
      ucg_st7789_send_pos(ucg, 0);
      break;
    case 1:
      ucg_st7789_send_pos(ucg, 1);
      break;
    case 2:
      tmp = ucg->arg.pixel.pos.x;
      ucg->arg.pixel.pos.x = 239 - tmp;
      ucg_st7789_send_pos(ucg, 2);
      ucg->arg.pixel.pos.x = tmp;
      break;
    case 3:
    default:
      tmp = ucg->arg.pixel.pos.y;
      ucg->arg.pixel.pos.y = 319 - tmp;
      ucg_st7789_send_pos(ucg, 3);
      ucg->arg.pixel.pos.y = tmp;
      break;
    }
    c[0] = ucg->arg.pixel.rgb.color[0];
    c[1] = ucg->arg.pixel.rgb.color[1];
    c[2] = ucg->arg.pixel.rgb.color[2];
    ucg_com_SendRepeat3Bytes(ucg, ucg->arg.len, c);
    ucg_com_SetCSLineStatus(ucg, 1); /* disable chip */
    return 1;
  }
  return 0;
}

/*
  L2TC (Glyph Output)

*/

/* with CmdDataSequence */
ucg_int_t ucg_handle_st7789_l90tc(ucg_t *ucg)
{
  if (ucg_clip_l90tc(ucg) != 0)
  {
    uint8_t buf[10];
    uint8_t c[3];
    ucg_int_t dx, dy;
    ucg_int_t i = 0;
    unsigned char pixmap;
    uint8_t bitcnt;
    ucg_st7789_send_pos(ucg, 0);

    buf[0] = 0x001;  // change to 0 (cmd mode)
    buf[1] = 0x02a;  // set x
    buf[2] = 0x002;  // change to 1 (arg mode)
    buf[3] = 0x000;  // upper part x
    buf[4] = 0x000;  // no change
    buf[5] = 0x000;  // will be overwritten by x value
    buf[6] = 0x001;  // change to 0 (cmd mode)
    buf[7] = 0x02c;  // write data

    switch (ucg->arg.dir)
    {
    case 0:
      dx = 1;
      dy = 0;
      buf[1] = 0x02a; // set x
      break;
    case 1:
      dx = 0;
      dy = 1;
      buf[1] = 0x02b; // set y
      break;
    case 2:
      dx = -1;
      dy = 0;
      buf[1] = 0x02a; // set x
      break;
    case 3:
    default:
      dx = 0;
      dy = -1;
      buf[1] = 0x02b; // set y
      break;
    }
    pixmap = ucg_pgm_read(ucg->arg.bitmap);
    bitcnt = ucg->arg.pixel_skip;
    pixmap <<= bitcnt;
    c[0] = ucg->arg.pixel.rgb.color[0];
    c[1] = ucg->arg.pixel.rgb.color[1];
    c[2] = ucg->arg.pixel.rgb.color[2];

    while (i < ucg->arg.len)
    {
      if ((pixmap & 128) != 0)
      {
        ucg_int_t start_x = ucg->arg.pixel.pos.x;
        ucg_int_t start_y = ucg->arg.pixel.pos.y;
        uint16_t run_len = 0;

        /* Zlicz kolejne zapalone piksele w ciagu */
        while (i < ucg->arg.len && (pixmap & 128) != 0)
        {
          run_len++;
          i++;
      pixmap <<= 1;
      ucg->arg.pixel.pos.x += dx;
      ucg->arg.pixel.pos.y += dy;
      bitcnt++;
      if (bitcnt >= 8)
      {
        ucg->arg.bitmap++;
        pixmap = ucg_pgm_read(ucg->arg.bitmap);
        bitcnt = 0;
      }
    }

        /* for reverse directions (2 and 3) shift start to the beginning of the run,
           because ILI9341 always writes memory in increasing order */
        if (ucg->arg.dir == 2)
        {
          start_x = ucg->arg.pixel.pos.x + 1;
        }
        else if (ucg->arg.dir == 3)
        {
          start_y = ucg->arg.pixel.pos.y + 1;
        }

        if ((ucg->arg.dir & 1) == 0)
        {
          buf[3] = start_x >> 8;
          buf[5] = start_x & 255;
        }
        else
        {
          buf[3] = start_y >> 8;
          buf[5] = start_y & 255;
        }

        /* Send only the position header + 0x2C (4 pairs) */
        ucg_com_SendCmdDataSequence(ucg, 4, buf, 0);
        /* Switch DC to data and push the entire pixel sequence at once */
        ucg_com_SetCDLineStatus(ucg, 1);
        ucg_com_SendRepeat3Bytes(ucg, run_len, c);
      }
      else
      {
        i++;
        pixmap <<= 1;
        ucg->arg.pixel.pos.x += dx;
        ucg->arg.pixel.pos.y += dy;
        bitcnt++;
        if (bitcnt >= 8)
        {
          ucg->arg.bitmap++;
          pixmap = ucg_pgm_read(ucg->arg.bitmap);
          bitcnt = 0;
        }
      }
    }

    ucg_com_SetCSLineStatus(ucg, 1); /* disable chip */
    return 1;
  }
  return 0;
}

ucg_int_t ucg_handle_st7789_l90se(ucg_t *ucg)
{
  uint8_t i;
  ucg_int_t tmp;

  /* Setup ccs for l90se. This will be updated by ucg_clip_l90se if required */

  for (i = 0; i < 3; i++)
  {
    ucg_ccs_init(ucg->arg.ccs_line + i, ucg->arg.rgb[0].color[i], ucg->arg.rgb[1].color[i], ucg->arg.len);
  }

  /* check if the line is visible */

  if (ucg_clip_l90se(ucg) != 0)
  {
    ucg_int_t rem = ucg->arg.len;
    uint8_t line_buf[96]; /* 32 pixels * 3 bytes on the stack (0 B heap) */
    switch (ucg->arg.dir)
    {
    case 0:
      ucg_st7789_send_pos(ucg, 0);
      break;
    case 1:
      ucg_st7789_send_pos(ucg, 1);
      break;
    case 2:
      tmp = ucg->arg.pixel.pos.x;
      ucg->arg.pixel.pos.x = 239 - tmp;
      ucg_st7789_send_pos(ucg, 2);
      ucg->arg.pixel.pos.x = tmp;
      break;
    case 3:
    default:
      tmp = ucg->arg.pixel.pos.y;
      ucg->arg.pixel.pos.y = 319 - tmp;
      ucg_st7789_send_pos(ucg, 3);
      ucg->arg.pixel.pos.y = tmp;
      break;
    }

    while (rem > 0)
    {
      uint16_t batch_px = (rem > 32) ? 32 : (uint16_t)rem;
      uint8_t *dst = line_buf;
      for (uint16_t j = 0; j < batch_px; j++)
    {
        *dst++ = ucg->arg.ccs_line[0].current;
        *dst++ = ucg->arg.ccs_line[1].current;
        *dst++ = ucg->arg.ccs_line[2].current;
      ucg_ccs_step(ucg->arg.ccs_line + 0);
      ucg_ccs_step(ucg->arg.ccs_line + 1);
      ucg_ccs_step(ucg->arg.ccs_line + 2);
      }
      ucg_com_SendString(ucg, batch_px * 3, line_buf);
      rem -= batch_px;
    }
    ucg_com_SetCSLineStatus(ucg, 1); /* disable chip */
    return 1;
  }
  return 0;
}

static const ucg_pgm_uint8_t ucg_st7789_power_down_seq[] = {
    UCG_CS(0),      /* enable chip */
    UCG_C10(0x010), /* sleep in */
    UCG_C10(0x28),  /* display off */
    UCG_CS(1),      /* disable chip */
    UCG_END(),      /* end of sequence */
};

ucg_int_t ucg_dev_ic_st7789_13(ucg_t *ucg, ucg_int_t msg, void *data)
{
  switch (msg)
  {
  case UCG_MSG_DEV_POWER_UP:
    /* setup com interface and provide information on the clock speed */
    /* of the serial and parallel interface. Values are nanoseconds. */
    LastDir = -1;
    LastX = -1;
    LastY = -1;
    ucg->display_offset.x = 53;
    ucg->display_offset.y = 40;
    return ucg_com_PowerUp(ucg, 100, 66);
  case UCG_MSG_DEV_POWER_DOWN:
    ucg_com_SendCmdSeq(ucg, ucg_st7789_power_down_seq);
    return 1;
  case UCG_MSG_GET_DIMENSION:
    ((ucg_wh_t *)data)->w = 135;
    ((ucg_wh_t *)data)->h = 240;
    return 1;
  case UCG_MSG_DRAW_PIXEL:
    if (ucg_clip_is_pixel_visible(ucg) != 0)
    {
      uint8_t c[3];
      ucg_st7789_send_pos(ucg, 0);
      c[0] = ucg->arg.pixel.rgb.color[0];
      c[1] = ucg->arg.pixel.rgb.color[1];
      c[2] = ucg->arg.pixel.rgb.color[2];
      ucg_com_SendRepeat3Bytes(ucg, 1, c);
      ucg_com_SetCSLineStatus(ucg, 1); /* disable chip */
    }
    return 1;
  case UCG_MSG_DRAW_L90FX:
    // ucg_handle_l90fx(ucg, ucg_dev_ic_st7789_18);
    ucg_handle_st7789_l90fx(ucg);
    return 1;
#ifdef UCG_MSG_DRAW_L90TC
  case UCG_MSG_DRAW_L90TC:
    // ucg_handle_l90tc(ucg, ucg_dev_ic_st7789_18);
    ucg_handle_st7789_l90tc(ucg);
    return 1;
#endif /* UCG_MSG_DRAW_L90TC */
#ifdef UCG_MSG_DRAW_L90BF
  case UCG_MSG_DRAW_L90BF:
    ucg_handle_l90bf(ucg, ucg_dev_ic_st7789_18);
    return 1;
#endif /* UCG_MSG_DRAW_L90BF */

    /* msg UCG_MSG_DRAW_L90SE is handled by ucg_dev_default_cb */
    /*
    case UCG_MSG_DRAW_L90SE:
      return ucg->ext_cb(ucg, msg, data);
    */
  }
  return ucg_dev_default_cb(ucg, msg, data);
}

ucg_int_t ucg_dev_ic_st7789_18(ucg_t *ucg, ucg_int_t msg, void *data)
{
  switch (msg)
  {
  case UCG_MSG_DEV_POWER_UP:
    /* setup com interface and provide information on the clock speed */
    /* of the serial and parallel interface. Values are nanoseconds. */
    LastDir = -1;
    LastX = -1;
    LastY = -1;
    return ucg_com_PowerUp(ucg, 100, 66);
  case UCG_MSG_DEV_POWER_DOWN:
    ucg_com_SendCmdSeq(ucg, ucg_st7789_power_down_seq);
    return 1;
  case UCG_MSG_GET_DIMENSION:
    ((ucg_wh_t *)data)->w = 240;
    ((ucg_wh_t *)data)->h = 320;
    return 1;
  case UCG_MSG_DRAW_PIXEL:
    if (ucg_clip_is_pixel_visible(ucg) != 0)
    {
      uint8_t c[3];
      ucg_st7789_send_pos(ucg, 0);
      c[0] = ucg->arg.pixel.rgb.color[0];
      c[1] = ucg->arg.pixel.rgb.color[1];
      c[2] = ucg->arg.pixel.rgb.color[2];
      ucg_com_SendRepeat3Bytes(ucg, 1, c);
      ucg_com_SetCSLineStatus(ucg, 1); /* disable chip */
    }
    return 1;
  case UCG_MSG_DRAW_L90FX:
    // ucg_handle_l90fx(ucg, ucg_dev_ic_st7789_18);
    ucg_handle_st7789_l90fx(ucg);
    return 1;
#ifdef UCG_MSG_DRAW_L90TC
  case UCG_MSG_DRAW_L90TC:
    // ucg_handle_l90tc(ucg, ucg_dev_ic_st7789_18);
    ucg_handle_st7789_l90tc(ucg);
    return 1;
#endif /* UCG_MSG_DRAW_L90TC */
#ifdef UCG_MSG_DRAW_L90BF
  case UCG_MSG_DRAW_L90BF:
    ucg_handle_l90bf(ucg, ucg_dev_ic_st7789_18);
    return 1;
#endif /* UCG_MSG_DRAW_L90BF */

    /* msg UCG_MSG_DRAW_L90SE is handled by ucg_dev_default_cb */
    /*
    case UCG_MSG_DRAW_L90SE:
      return ucg->ext_cb(ucg, msg, data);
    */
  }
  return ucg_dev_default_cb(ucg, msg, data);
}

ucg_int_t ucg_ext_st7789_18(ucg_t *ucg, ucg_int_t msg, void *data)
{
  switch (msg)
  {
  case UCG_MSG_DRAW_L90SE:
    // ucg_handle_l90se(ucg, ucg_dev_ic_st7789_18);
    ucg_handle_st7789_l90se(ucg);
    break;
  }
  return 1;
}

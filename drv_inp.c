/*
 * Input driver for Atomiks
 * Copyright (C) Mateusz Viste 2014, 2015
 *
 * Modified in 2026 for the SF3500: this device has no keyboard and SDL sees no
 * joystick events on it, so the buttons are polled from the /tmp/joy_key shared
 * memory (hw/joykey.c) instead of SDL key events.
 */

#include <time.h>
#include <stdlib.h>  /* exit() */

#include "drv_tim.h"
#include "drv_inp.h"  /* include self for control */
#include "hw/joykey.h"
#include "drv_snd.h"  /* snd_close() */
#include "drv_gra.h"  /* gra_close() */

static unsigned int prevstate = 0;

/* SELECT+START together leaves at once, from any screen. Progress is saved as
 * each level is completed, so nothing is lost. */
static void checkquitcombo(unsigned int state) {
  if ((state & (1u << JK_SELECT)) && (state & (1u << JK_START))) {
    snd_close();
    gra_close();
    exit(0);
  }
}

/* maps a just-pressed joykey bit to an atomiks key. returns atomiks_none if
 * nothing new is pressed. */
static enum atomiks_keys joykeyedge2atomiks(unsigned int prev, unsigned int cur) {
  unsigned int pressed = cur & ~prev;
  if (pressed & (1u << JK_LEFT)) return(atomiks_left);
  if (pressed & (1u << JK_RIGHT)) return(atomiks_right);
  if (pressed & (1u << JK_UP)) return(atomiks_up);
  if (pressed & (1u << JK_DOWN)) return(atomiks_down);
  if (pressed & (1u << JK_A)) return(atomiks_enter);
  if (pressed & (1u << JK_B)) return(atomiks_esc);
  if (pressed & (1u << JK_L1)) return(atomiks_home);
  if (pressed & (1u << JK_R1)) return(atomiks_end);
  return(atomiks_none);
}


void inp_flush_events(void) {
  prevstate = joykey_read();
}


/* Waits for a key up to timeout miliseconds, and returns the pressed key.
 * If timeout is negative, then only polling is performed.
 * Returns atomix_none if no key pressed. */
enum atomiks_keys inp_waitkey(int timeout) {
  unsigned int curstate;
  enum atomiks_keys res;
  long timeouttime;
  timeouttime = tim_getticks() + timeout;
  for (;;) {
    curstate = joykey_read();
    checkquitcombo(curstate);
    res = joykeyedge2atomiks(prevstate, curstate);
    prevstate = curstate;
    if (res != atomiks_none) return(res);
    if (timeout < 0) return(atomiks_none);
    if (tim_getticks() >= timeouttime) return(atomiks_none);
    tim_delay(10);
  }
}

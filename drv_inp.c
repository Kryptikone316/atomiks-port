/*
 * Input driver for Atomiks
 * Copyright (C) Mateusz Viste 2014, 2015
 *
 * Modified in 2026 for the SF3500: this device has no keyboard and SDL sees no
 * joystick events on it, so the buttons are polled from the /tmp/joy_key shared
 * memory (hw/joykey.c) instead of SDL key events. As with those events, a
 * button pressed while the game is busy is kept and handed out afterwards, and
 * a direction held down repeats.
 */

#include <time.h>
#include <stdlib.h>  /* exit() */

#include "drv_tim.h"
#include "drv_inp.h"  /* include self for control */
#include "hw/joykey.h"
#include "drv_snd.h"  /* snd_close() */
#include "drv_gra.h"  /* gra_close() */

#define QUEUE_LEN    16
#define REPEAT_DELAY 500   /* ms a direction is held before it repeats */
#define REPEAT_EVERY 100   /* ms between repeats */

static unsigned int prevstate = 0;

static enum atomiks_keys queue[QUEUE_LEN];
static int queuehead = 0, queuelen = 0;

static unsigned int heldbit = 0;          /* the direction that repeats, or 0 */
static enum atomiks_keys heldkey;
static long repeattime;
static int repeaton = 1;

static const struct {
  int button;
  enum atomiks_keys key;
} keymap[] = {
  {JK_LEFT, atomiks_left}, {JK_RIGHT, atomiks_right},
  {JK_UP, atomiks_up}, {JK_DOWN, atomiks_down},
  {JK_A, atomiks_enter}, {JK_B, atomiks_esc},
  {JK_L1, atomiks_home}, {JK_R1, atomiks_end},
  {JK_START, atomiks_pause}
};

/* SELECT+START together leaves at once, from any screen. Progress is saved as
 * each level is completed, so nothing is lost. */
static void checkquitcombo(unsigned int state) {
  if ((state & (1u << JK_SELECT)) && (state & (1u << JK_START))) {
    snd_close();
    gra_close();
    exit(0);
  }
}


/* queues the buttons pressed since the last look. Called from every wait, so
 * presses made during an animation are not lost. */
void inp_sample(void) {
  unsigned int curstate, pressed;
  int i;

  curstate = joykey_read();
  pressed = curstate & ~prevstate;
  prevstate = curstate;
  if ((curstate & heldbit) == 0) heldbit = 0;
  if (pressed == 0) return;

  for (i = 0; i < (int)(sizeof(keymap) / sizeof(keymap[0])); i++) {
    const unsigned int bit = 1u << keymap[i].button;
    if ((pressed & bit) == 0) continue;
    if (keymap[i].key >= atomiks_left && keymap[i].key <= atomiks_down) {
      heldbit = bit;
      heldkey = keymap[i].key;
      repeattime = tim_getticks() + REPEAT_DELAY;
    }
    if (queuelen < QUEUE_LEN) {
      queue[(queuehead + queuelen) % QUEUE_LEN] = keymap[i].key;
      queuelen++;
    }
  }
}


void inp_setrepeat(int on) {
  repeaton = on;
}


void inp_flush_events(void) {
  prevstate = joykey_read();
  queuelen = 0;
  heldbit = 0;
}


/* Waits for a key up to timeout miliseconds, and returns the pressed key.
 * If timeout is negative, then only polling is performed.
 * Returns atomix_none if no key pressed. */
enum atomiks_keys inp_waitkey(int timeout) {
  enum atomiks_keys res;
  long timeouttime;
  timeouttime = tim_getticks() + timeout;
  for (;;) {
    inp_sample();
    checkquitcombo(prevstate);
    if (queuelen > 0) {
      res = queue[queuehead];
      queuehead = (queuehead + 1) % QUEUE_LEN;
      queuelen--;
      return(res);
    }
    /* repeats are made only when asked for, so they never pile up */
    if (repeaton && heldbit != 0 && tim_getticks() >= repeattime) {
      repeattime = tim_getticks() + REPEAT_EVERY;
      return(heldkey);
    }
    if (timeout < 0) return(atomiks_none);
    if (tim_getticks() >= timeouttime) return(atomiks_none);
    tim_delay(10);
  }
}

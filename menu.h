/*
 * The port's own menus: the launcher shown before the game, and the pause menu.
 *
 * Copyright (C) 2026 the Atomiks SF3500 port authors. GPL version 3 or later.
 */

#ifndef menu_h_sentinel
#define menu_h_sentinel

#include "drv_gra.h"
#include "drv_snd.h"

enum menu_result {
  MENU_PLAY,
  MENU_QUIT,
  MENU_RESET,     /* the player asked to lock the levels again */
  MENU_RESUME,
  MENU_RESTART,
  MENU_LEVELS     /* back to level select */
};

/* what the menus are drawn and heard with; all of it comes from the game */
struct menuart {
  struct gra_sprite *frame;
  struct gra_sprite **digits;    /* 0..9 */
  struct gra_sprite **letters;   /* A..Z */
  struct snd_wav *click;
  struct snd_mod *tune;
};

/* reads the saved settings and applies them */
void menu_init(const struct menuart *art, int soundflag);

/* returns MENU_PLAY, MENU_RESET or MENU_QUIT. 'solved' is the highest level
 * solved, 0 for none. */
enum menu_result menu_launcher(int solved);

/* returns MENU_RESUME, MENU_RESTART or MENU_LEVELS */
enum menu_result menu_pause(int level);

#endif

/*
 * The port's own menus: the launcher shown before the game, and the pause menu.
 * Drawn with the game's frame and lettering. The settings are kept in
 * settings.cfg, next to the program; progress stays where the game puts it.
 *
 * Copyright (C) 2026 the Atomiks SF3500 port authors. GPL version 3 or later.
 */

#include <stdio.h>
#include <string.h>

#include "drv_inp.h"
#include "menu.h"

#define SETTINGS_FILE "settings.cfg"
#define VOLUME_MAX    10

#define LETTER_W  7
#define DIGIT_W   14
#define ROW_H     18

static struct {
  int sound, soundvol;
  int music, musicvol;
  int norepeat;          /* 0: held directions repeat, as in the original */
} cfg = {1, VOLUME_MAX, 1, VOLUME_MAX, 0};

static struct menuart art;
static int audible = 1;  /* 0 when started with --nosound */


static void apply(void) {
  snd_setvolume(cfg.sound ? cfg.soundvol : 0, cfg.music ? cfg.musicvol : 0);
  inp_setrepeat(!cfg.norepeat);
}


static int clamp(int v, int lo, int hi) {
  if (v < lo) return(lo);
  if (v > hi) return(hi);
  return(v);
}


static void loadsettings(void) {
  char line[64], name[32];
  int value;
  FILE *f = fopen(SETTINGS_FILE, "r");
  if (f == NULL) return;
  while (fgets(line, sizeof(line), f) != NULL) {
    if (sscanf(line, "%31[a-z]=%d", name, &value) != 2) continue;
    if (strcmp(name, "sound") == 0) cfg.sound = (value != 0);
    else if (strcmp(name, "soundvol") == 0) cfg.soundvol = clamp(value, 1, VOLUME_MAX);
    else if (strcmp(name, "music") == 0) cfg.music = (value != 0);
    else if (strcmp(name, "musicvol") == 0) cfg.musicvol = clamp(value, 1, VOLUME_MAX);
    else if (strcmp(name, "norepeat") == 0) cfg.norepeat = (value != 0);
  }
  fclose(f);
}


static void savesettings(void) {
  FILE *f = fopen(SETTINGS_FILE, "w");
  if (f == NULL) return;
  fprintf(f, "sound=%d\nsoundvol=%d\nmusic=%d\nmusicvol=%d\nnorepeat=%d\n",
          cfg.sound, cfg.soundvol, cfg.music, cfg.musicvol, cfg.norepeat);
  fclose(f);
}


void menu_init(const struct menuart *a, int soundflag) {
  art = *a;
  audible = soundflag;
  loadsettings();
  apply();
}


/* ---- drawing, in the art's 320x240 pixels ---- */

static void box(int x, int y, int w, int h, int r, int g, int b) {
  /* gra_drawrect() counts in screen pixels */
  gra_drawrect(x * 2, y * 2, w * 2, h * 2, r, g, b, 255, 1);
}


/* letters and spaces only: that is all the game's alphabet holds. Its K looks
 * like an H, so the menus avoid words with a K. */
static void text(const char *s, int x, int y) {
  for (; *s != 0; s++, x += LETTER_W) {
    if (*s >= 'A' && *s <= 'Z') gra_drawsprite(art.letters[*s - 'A'], x, y);
  }
}


static void centred(const char *s, int y) {
  text(s, 160 - (int)strlen(s) * LETTER_W / 2, y);
}


static void number(int n, int y) {
  gra_drawsprite(art.digits[(n / 10) % 10], 160 - DIGIT_W, y);
  gra_drawsprite(art.digits[n % 10], 160, y);
}


static void background(void) {
  gra_clear();
  gra_drawsprite(art.frame, 0, 0);
  box(23, 39, 274, 176, 200, 160, 80);
  box(24, 40, 272, 174, 16, 16, 48);
}


static void highlight(int y) {
  box(34, y - 4, 252, 15, 80, 64, 152);
}


/* a label, ON or OFF, and the volume as ten blocks */
static void volumerow(const char *label, int on, int volume, int y) {
  int i;
  text(label, 44, y);
  text(on ? "ON" : "OFF", 122, y);
  for (i = 0; i < VOLUME_MAX; i++) {
    const int x = 166 + i * 11;
    if (i >= volume) box(x, y + 3, 8, 2, 120, 120, 150);
    else if (on) box(x, y - 1, 8, 10, 240, 200, 64);
    else box(x, y - 1, 8, 10, 96, 96, 120);
  }
}


/* ---- the sound rows, shared by both menus ---- */

/* A turns it on or off, left and right set the volume (and turn it on).
 * Returns non-zero when something changed. */
static int volumekey(enum atomiks_keys key, int *on, int *volume) {
  if (key == atomiks_enter) {
    *on = !*on;
    return(1);
  }
  if (key == atomiks_left || key == atomiks_right) {
    const int v = clamp(*volume + ((key == atomiks_right) ? 1 : -1), 1, VOLUME_MAX);
    if (v == *volume && *on) return(0);
    *volume = v;
    *on = 1;
    return(1);
  }
  return(0);
}


static void soundkey(enum atomiks_keys key) {
  if (!volumekey(key, &cfg.sound, &cfg.soundvol)) return;
  apply();
  savesettings();
  if (audible && cfg.sound) snd_playwav(art.click, 0);  /* to hear the level */
}


static void musickey(enum atomiks_keys key) {
  if (!volumekey(key, &cfg.music, &cfg.musicvol)) return;
  apply();
  savesettings();
}


static void moverow(enum atomiks_keys key, int *row, int rows) {
  if (key == atomiks_up) *row = (*row + rows - 1) % rows;
  if (key == atomiks_down) *row = (*row + 1) % rows;
}


/* ---- the launcher ---- */

/* returns non-zero if the player confirms */
static int confirmreset(void) {
  int yes = 0;
  inp_flush_events();
  for (;;) {
    enum atomiks_keys key;
    background();
    centred("RESET PROGRESS", 56);
    centred("ONLY LEVEL ONE WILL BE OPEN", 80);
    centred("HIGH SCORES ARE SAVED", 94);
    highlight(yes ? 148 : 128);
    centred("NO", 128);
    centred("YES", 148);
    centred("A CHOOSE     B CANCEL", 196);
    gra_refresh();
    key = inp_waitkey(500);
    if (key == atomiks_up || key == atomiks_down) yes = !yes;
    if (key == atomiks_esc) return(0);
    if (key == atomiks_enter) return(yes);
    if (key == atomiks_quit) return(0);
  }
}


enum menu_result menu_launcher(int solved) {
  enum { PLAY, SOUND, MUSIC, BUTTONS, RESET, QUIT, ROWS };
  static int row = PLAY;
  const int top = 90;

  inp_flush_events();
  for (;;) {
    enum atomiks_keys key;
    const char *hint = "A CHOOSE";

    background();
    centred("HIGHEST LEVEL SOLVED", 46);
    number(solved, 58);
    highlight(top + row * ROW_H);
    centred("PLAY", top + PLAY * ROW_H);
    volumerow("SOUND", cfg.sound, cfg.soundvol, top + SOUND * ROW_H);
    volumerow("MUSIC", cfg.music, cfg.musicvol, top + MUSIC * ROW_H);
    text("BUTTONS", 44, top + BUTTONS * ROW_H);
    text(cfg.norepeat ? "NO REPEAT" : "ORIGINAL", 122, top + BUTTONS * ROW_H);
    centred("RESET PROGRESS", top + RESET * ROW_H);
    centred("QUIT", top + QUIT * ROW_H);
    if (row == SOUND || row == MUSIC) hint = "A ON OFF   LEFT RIGHT VOLUME";
    if (row == BUTTONS) hint = cfg.norepeat ? "TAPS ARE SAVED  NO REPEAT" : "TAPS ARE SAVED  HOLD REPEATS";
    centred(hint, 201);
    gra_refresh();

    key = inp_waitkey(500);
    moverow(key, &row, ROWS);
    if (key == atomiks_quit) return(MENU_QUIT);
    if (key == atomiks_esc) return(MENU_QUIT);
    if (row == SOUND) soundkey(key);
    if (row == MUSIC) musickey(key);
    if (row == BUTTONS && (key == atomiks_enter || key == atomiks_left || key == atomiks_right)) {
      cfg.norepeat = !cfg.norepeat;
      apply();
      savesettings();
    }
    if (key == atomiks_enter) {
      if (row == PLAY) return(MENU_PLAY);
      if (row == QUIT) return(MENU_QUIT);
      if (row == RESET) {
        if (confirmreset()) return(MENU_RESET);
        inp_flush_events();
      }
    }
  }
}


/* ---- the pause menu ---- */

enum menu_result menu_pause(int level) {
  enum { RESUME, SOUND, MUSIC, RESTART, LEVELS, ROWS };
  int row = RESUME;
  int playing = 0;  /* the tune, so the music volume can be heard */
  enum menu_result res = MENU_RESUME;
  const int top = 94;

  inp_flush_events();
  for (;;) {
    enum atomiks_keys key;

    /* the board is covered: no planning moves while the clock stands still */
    background();
    centred("PAUSE", 46);
    number(level, 60);
    highlight(top + row * ROW_H);
    centred("RESUME", top + RESUME * ROW_H);
    volumerow("SOUND", cfg.sound, cfg.soundvol, top + SOUND * ROW_H);
    volumerow("MUSIC", cfg.music, cfg.musicvol, top + MUSIC * ROW_H);
    centred("RESTART LEVEL", top + RESTART * ROW_H);
    centred("MAIN MENU", top + LEVELS * ROW_H);
    centred((row == SOUND || row == MUSIC) ? "A ON OFF   LEFT RIGHT VOLUME" : "A CHOOSE     B RESUME", 201);
    gra_refresh();

    key = inp_waitkey(500);
    moverow(key, &row, ROWS);
    if (key == atomiks_esc || key == atomiks_pause || key == atomiks_quit) break;
    if (audible && (row == MUSIC) != playing) {
      playing = (row == MUSIC);
      if (playing) snd_playmod(art.tune, -1, 0); else snd_modstop(0);
    }
    if (row == SOUND) soundkey(key);
    if (row == MUSIC) musickey(key);
    if (key == atomiks_enter) {
      if (row == RESUME) break;
      if (row == RESTART) { res = MENU_RESTART; break; }
      if (row == LEVELS) { res = MENU_LEVELS; break; }
    }
  }
  if (playing) snd_modstop(0);
  inp_flush_events();
  return(res);
}

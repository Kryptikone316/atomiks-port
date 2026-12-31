/*
 * Game data for the Atomiks port: nothing from the game is compiled in. The
 * graphics, levels, sounds and music are read at start-up from the player's own
 * copy of the Atomiks source release (see gamedata.c).
 *
 * The title picture is not loaded: the port has its own (art_data.h).
 *
 * The names below are those of the arrays in the release's data.h and levels.h,
 * so the game code uses them as it did when they were compiled in.
 *
 * Copyright (C) 2026 the Atomiks SF3500 port authors. GPL version 3 or later.
 */

#ifndef gamedata_h_sentinel
#define gamedata_h_sentinel

/* arrays found in data.h */
#define GAMEDATA_GFX_SND(X) \
  X(img_atoms_bmp_gz) X(img_bg_bmp_gz) X(img_black_bmp_gz) \
  X(img_completed_bmp_gz) X(img_credits_bmp_gz) X(img_cursors_bmp_gz) \
  X(img_empty_bmp_gz) X(img_explosion_bmp_gz) X(img_font1_bmp_gz) \
  X(img_font2_bmp_gz) X(img_font3_bmp_gz) X(img_infoscreen_bmp_gz) \
  X(img_instructs_bmp_gz) X(img_intro1_bmp_gz) X(img_intro2_bmp_gz) \
  X(img_intro3_bmp_gz) X(img_levsel2_bmp_gz) X(img_levsel_bmp_gz) \
  X(img_pausedscreen_bmp_gz) X(img_preview2_bmp_gz) X(img_preview_bmp_gz) \
  X(img_satoms_bmp_gz) X(img_timeout_bmp_gz) X(img_tinyicon_bmp_gz) \
  X(img_walls_bmp_gz) \
  X(snd_end_mod) X(snd_title_mod) \
  X(snd_bzzz_wav) X(snd_explode_wav) X(snd_selected_wav)

/* arrays found in levels.h */
#define GAMEDATA_LEVELS(X) \
  X(lev_lev0001_dat) X(lev_lev0002_dat) X(lev_lev0003_dat) X(lev_lev0004_dat) \
  X(lev_lev0005_dat) X(lev_lev0006_dat) X(lev_lev0007_dat) X(lev_lev0008_dat) \
  X(lev_lev0009_dat) X(lev_lev0010_dat) X(lev_lev0011_dat) X(lev_lev0012_dat) \
  X(lev_lev0013_dat) X(lev_lev0014_dat) X(lev_lev0015_dat) X(lev_lev0016_dat) \
  X(lev_lev0017_dat) X(lev_lev0018_dat) X(lev_lev0019_dat) X(lev_lev0020_dat) \
  X(lev_lev0021_dat) X(lev_lev0022_dat) X(lev_lev0023_dat) X(lev_lev0024_dat) \
  X(lev_lev0025_dat) X(lev_lev0026_dat) X(lev_lev0027_dat) X(lev_lev0028_dat) \
  X(lev_lev0029_dat) X(lev_lev0030_dat)

#define GAMEDATA_DECLARE(name) extern unsigned char *name; extern long name##_len;
GAMEDATA_GFX_SND(GAMEDATA_DECLARE)
GAMEDATA_LEVELS(GAMEDATA_DECLARE)
#undef GAMEDATA_DECLARE

/* Finds the player's copy in folder 'dir' and loads every array above.
 * Returns 0 on success; otherwise says why on stderr and returns non-zero. */
int gamedata_load(const char *dir);

#endif

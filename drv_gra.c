/*
 * Graphic driver for Atomiks, using SDL as backend
 * Copyright (C) Mateusz Viste 2014, 2015
 *
 * Modified in 2026 for the SF3500: frames go to the SF3500 display driver; crash messages.
 * Everything is drawn once at the art's own 320x240, in the display's 16-bit
 * format, and the finished frame is doubled to 640x480. (Drawing at 640x480
 * through an SDL renderer was too slow here: a game frame is some 260 images.)
 */


#include <stdio.h>    /* puts(), printf() */
#include <stdlib.h>   /* malloc(), free() */
#include <string.h>   /* memset() */
#include <signal.h>
#include <unistd.h>
#include <ucontext.h>
#include <SDL2/SDL.h>

#include "drv_gra.h" /* include self for control */

#include "gz.h"
#include "hw/hwdisp.h"
#include "hw/joykey.h"

#define SCALE 2
#define CANVAS_W 320
#define CANVAS_H 240

/* A crash writes the fault address and program counter to log.txt, to be looked
 * up with addr2line in an unstripped build. */
static void crashhandler(int sig, siginfo_t *si, void *ucontext_v) {
  ucontext_t *uc = (ucontext_t *)ucontext_v;
  char msg[160];
  int n;
  n = snprintf(msg, sizeof(msg), "\n*** CRASH: signal %d, fault addr=%p, pc=0x%lx ***\n",
               sig, si->si_addr, (unsigned long)uc->uc_mcontext.pc);
  write(STDERR_FILENO, msg, n);
  _exit(1);
}

struct gra_sprite {
  SDL_Surface *img;
};

static SDL_Window *window = NULL;

/* the picture being drawn, RGB565 */
static SDL_Surface *canvas = NULL;
/* the same, doubled: what the display driver gets */
static unsigned short *presentbuf = NULL;


/* loads a gziped bmp image from memory into a SDL surface */
static SDL_Surface *loadgzbmp_surface(unsigned char *memgz, long memgzlen) {
  unsigned char *rawimage;
  long rawimagelen;
  SDL_Surface *res;
  SDL_RWops *rwop;
  if (isGz(memgz, memgzlen) == 0) return(NULL);
  rawimage = ungz(memgz, memgzlen, &rawimagelen);
  rwop = SDL_RWFromMem(rawimage, rawimagelen);
  res = SDL_LoadBMP_RW(rwop, 0);
  SDL_FreeRW(rwop);
  free(rawimage);
  return(res);
}


/* init the video subsystem */
int gra_init(int width, int height, int flags, char *windowtitle, unsigned char *titleicon, long titleicon_len) {
  int sdl_video_flags = SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE;
  SDL_Surface *titleiconsurface;

  {
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_sigaction = crashhandler;
    sa.sa_flags = SA_SIGINFO;
    sigaction(SIGSEGV, &sa, NULL);
    sigaction(SIGBUS, &sa, NULL);
    sigaction(SIGABRT, &sa, NULL);
  }

  if (flags & GRA_FULLSCREEN) sdl_video_flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
  SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO);

  /* must run right after SDL_Init(), before any window/renderer creation -
   * confirmed convention from every prior SDL2 port on this device (see
   * sf3500_bridge.c's own doc comment). Calling these after SDL has already
   * claimed display/window resources caused a silent hang on real hardware:
   * black screen, completely dead joykey input, no way out but a power
   * cycle - first real-hardware bug hit on this port. */
  hwdisp_init();
  hwdisp_set_target_aspect(4, 3);
  joykey_init();

  window = SDL_CreateWindow(windowtitle, SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, width, height, sdl_video_flags);
  canvas = SDL_CreateRGBSurfaceWithFormat(0, CANVAS_W, CANVAS_H, 16, SDL_PIXELFORMAT_RGB565);
  presentbuf = malloc(CANVAS_W * SCALE * CANVAS_H * SCALE * sizeof(unsigned short));
  if (canvas == NULL || presentbuf == NULL) {
    printf("Screen buffers could not be created! SDL_Error: %s\n", SDL_GetError());
    return(1);
  }

  /* set the window's titlebar icon */
  if ((titleicon != NULL) && (titleicon_len > 0)) {
    titleiconsurface = loadgzbmp_surface(titleicon, titleicon_len);
    if (titleicon != NULL) {
      SDL_SetWindowIcon(window, titleiconsurface);
      SDL_FreeSurface(titleiconsurface);
    }
  }

  SDL_ShowCursor(SDL_DISABLE);               /* Hide the mouse cursor */

  return(0);
}


/* close and clean up the graphic subsystem */
void gra_close(void) {
  hwdisp_deinit();
  free(presentbuf);
  presentbuf = NULL;
  SDL_FreeSurface(canvas);
  canvas = NULL;
  SDL_DestroyWindow(window);
  SDL_Quit();
}


void gra_clear(void) {
  SDL_FillRect(canvas, NULL, 0);
}


void gra_switchfullscreen(void) {
  static int fullscreenflag = 0;
  fullscreenflag ^= 1;
  if (fullscreenflag != 0) {
      SDL_SetWindowFullscreen(window, SDL_WINDOW_FULLSCREEN_DESKTOP);
    } else {
      SDL_SetWindowFullscreen(window, 0);
  }
  SDL_Delay(50); /* wait for 50ms - the video thread needs some time to set things up */
}


/* Turns a loaded image into the fastest form to draw: plain 16-bit when it is
 * opaque, 16-bit with a colour key when pixels are either there or not, and
 * 32-bit with blending only when it is see-through. Takes over 'src'. */
static struct gra_sprite *makesprite(SDL_Surface *src) {
  SDL_Surface *argb, *img;
  struct gra_sprite *res;
  int x, y, holes = 0, blend = 0;

  if (src == NULL) return(NULL);
  argb = SDL_ConvertSurfaceFormat(src, SDL_PIXELFORMAT_ARGB8888, 0);
  SDL_FreeSurface(src);
  if (argb == NULL) return(NULL);

  for (y = 0; y < argb->h; y++) {
    const Uint32 *row = (const Uint32 *)((const char *)argb->pixels + y * argb->pitch);
    for (x = 0; x < argb->w; x++) {
      const Uint32 a = row[x] >> 24;
      if (a == 0) holes = 1;
      else if (a != 255) blend = 1;
    }
  }

  if (blend) {
    img = argb;
    SDL_SetSurfaceBlendMode(img, SDL_BLENDMODE_BLEND);
  } else {
    img = SDL_ConvertSurfaceFormat(argb, SDL_PIXELFORMAT_RGB565, 0);
    if (img != NULL) SDL_SetSurfaceBlendMode(img, SDL_BLENDMODE_NONE);
    if (img != NULL && holes) {
      /* a colour that no solid pixel of this image uses marks the holes */
      static unsigned char used[65536 / 8];
      unsigned int key = 0xF81F;
      memset(used, 0, sizeof(used));
      for (y = 0; y < argb->h; y++) {
        const Uint32 *row = (const Uint32 *)((const char *)argb->pixels + y * argb->pitch);
        const Uint16 *out = (const Uint16 *)((const char *)img->pixels + y * img->pitch);
        for (x = 0; x < argb->w; x++) {
          if (row[x] >> 24) used[out[x] >> 3] |= 1 << (out[x] & 7);
        }
      }
      while (used[key >> 3] & (1 << (key & 7))) key = (key + 1) & 0xFFFF;
      for (y = 0; y < argb->h; y++) {
        const Uint32 *row = (const Uint32 *)((const char *)argb->pixels + y * argb->pitch);
        Uint16 *out = (Uint16 *)((char *)img->pixels + y * img->pitch);
        for (x = 0; x < argb->w; x++) {
          if ((row[x] >> 24) == 0) out[x] = (Uint16)key;
        }
      }
      SDL_SetColorKey(img, SDL_TRUE, key);
    }
    SDL_FreeSurface(argb);
  }
  if (img == NULL) return(NULL);

  res = malloc(sizeof(struct gra_sprite));
  res->img = img;
  return(res);
}


void gra_drawpartsprite(struct gra_sprite *sprite, int srcx, int srcy, int srcwidth, int srcheight, int dstx, int dsty) {
  SDL_Rect srcrect;
  SDL_Rect dstrect;
  dstrect.x = dstx;
  dstrect.y = dsty;
  srcrect.x = srcx;
  srcrect.y = srcy;
  srcrect.w = srcwidth;
  srcrect.h = srcheight;
  SDL_BlitSurface(sprite->img, &srcrect, canvas, &dstrect);
}


void gra_drawsprite_alpha(struct gra_sprite *sprite, int x, int y, int alpha) {
  SDL_Rect rect;
  rect.x = x;
  rect.y = y;
  alpha = alpha; /* TODO */
  SDL_BlitSurface(sprite->img, NULL, canvas, &rect);
}


void gra_drawsprite(struct gra_sprite *sprite, int x, int y) {
  gra_drawsprite_alpha(sprite, x, y, 255);
}


void gra_refresh(void) {
  int x, y;
  unsigned short *out = presentbuf;
  for (y = 0; y < CANVAS_H; y++) {
    const unsigned short *src = (const unsigned short *)((const char *)canvas->pixels + y * canvas->pitch);
    Uint32 *row = (Uint32 *)out;
    for (x = 0; x < CANVAS_W; x++) row[x] = src[x] * 0x10001u;  /* two pixels */
    memcpy(out + CANVAS_W * SCALE, out, CANVAS_W * SCALE * sizeof(unsigned short));
    out += CANVAS_W * SCALE * SCALE;
  }
  hwdisp_present(presentbuf, CANVAS_W * SCALE, CANVAS_H * SCALE, CANVAS_W * SCALE * (int)sizeof(unsigned short));
}


/* loads a gziped bmp image from memory and returns a gra_sprite */
struct gra_sprite *loadgzbmp(unsigned char *memgz, long memgzlen) {
  return(makesprite(loadgzbmp_surface(memgz, memgzlen)));
}


/* as loadgzbmp(), with a second image painted on top at (x,y) first. Pixels of
 * the second image that are pure magenta are left out. */
struct gra_sprite *loadgzbmp_patched(unsigned char *memgz, long memgzlen, unsigned char *patchgz, long patchgzlen, int x, int y) {
  SDL_Surface *base, *surface, *patch;
  SDL_Rect dst;
  base = loadgzbmp_surface(memgz, memgzlen);
  if (base == NULL) return(NULL);
  /* the game's images are paletted: convert, so the patch keeps its colours */
  surface = SDL_ConvertSurfaceFormat(base, SDL_PIXELFORMAT_ARGB8888, 0);
  SDL_FreeSurface(base);
  if (surface == NULL) return(NULL);
  patch = loadgzbmp_surface(patchgz, patchgzlen);
  if (patch != NULL) {
    SDL_SetColorKey(patch, SDL_TRUE, SDL_MapRGB(patch->format, 255, 0, 255));
    dst.x = x;
    dst.y = y;
    SDL_BlitSurface(patch, NULL, surface, &dst);
    SDL_FreeSurface(patch);
  }
  return(makesprite(surface));
}


void loadSpriteSheet(struct gra_sprite **sprites, int width, int height, int itemcount, void *memptr, int memlen) {
  SDL_Surface *spritesheet, *item;
  SDL_Rect rect;
  int i;
  spritesheet = loadgzbmp_surface(memptr, memlen);
  if (spritesheet == NULL) puts("bmp is NULL!!!");
  for (i = 0; i < itemcount; i++) {
    item = SDL_CreateRGBSurface(SDL_SWSURFACE, width, height, 32, 0xFF000000L, 0x00FF0000L, 0x0000FF00L, 0x000000FFL);
    if (item == NULL) puts("item is NULL!!!");
    rect.x = i * width;
    rect.y = 0;
    rect.w = width;
    rect.h = height;
    SDL_FillRect(item, NULL, 0);
    SDL_BlitSurface(spritesheet, &rect, item, NULL);
    sprites[i] = makesprite(item);
    if (sprites[i] == NULL) puts("sprites[i] is NULL!!!");
  }
  SDL_FreeSurface(spritesheet);
}


int gra_getspritewidth(struct gra_sprite *sprite) {
  return(sprite->img->w);
}


int gra_getspriteheight(struct gra_sprite *sprite) {
  return(sprite->img->h);
}


/* coordinates are in 640x480 screen pixels (only the level editor uses this) */
int gra_drawrect(int x, int y, int width, int height, int r, int g, int b, int a, int fillflag) {
  SDL_Rect rect, edge;
  Uint32 colour = SDL_MapRGBA(canvas->format, r, g, b, a);
  rect.x = x / SCALE;
  rect.y = y / SCALE;
  rect.w = width / SCALE;
  rect.h = height / SCALE;
  if (fillflag != 0) return(SDL_FillRect(canvas, &rect, colour) == 0 ? 0 : -2);
  edge = rect; edge.h = 1;
  if (SDL_FillRect(canvas, &edge, colour) != 0) return(-2);
  edge.y = rect.y + rect.h - 1; SDL_FillRect(canvas, &edge, colour);
  edge = rect; edge.w = 1; SDL_FillRect(canvas, &edge, colour);
  edge.x = rect.x + rect.w - 1; SDL_FillRect(canvas, &edge, colour);
  return(0);
}

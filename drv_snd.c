/*
 * Sound driver for Atomiks
 * Copyright (C) Mateusz Viste 2014, 2015
 * Rewritten for the SF3500 in 2026 by the port authors.
 *
 * The original plays through SDL_mixer. On this device SDL's audio output
 * drifts (its dummy driver sleeps a fixed time after each callback), so the
 * port mixes on its own thread and hands the result to the device driver
 * (hw/hwaudio.c). It keeps the original's behaviour: mono output, the two MOD
 * tunes played by a module player (libxmp-lite), 16 sound channels, fades.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <pthread.h>
#include <time.h>

#include <xmp.h>

#include "drv_snd.h"  /* include self for control */
#include "hw/hwaudio.h"

#define TICK     HWAUDIO_CHUNK   /* 10 ms of frames per mix step */
#define CHANNELS 16
#define UNITY    65536           /* gain 1.0 */
#define KNEE     27000

#ifndef MUSIC_VOLUME
#define MUSIC_VOLUME 100         /* libxmp's module volume, percent */
#endif

struct snd_wav {
  const unsigned char *pcm;      /* 16-bit little-endian */
  long frames;
  int channels;
  int rate;
};

struct snd_mod {
  xmp_context xmp;
};

/* a gain that moves in equal steps per output frame */
struct fade {
  long gain;
  long step;
};

struct voice {
  const struct snd_wav *wav;     /* NULL when the channel is free */
  uint64_t pos;                  /* source frame, 32.32 fixed point */
  int plays;                     /* plays left, -1 for ever */
  int id;
  struct fade fade;
};

static struct voice voices[CHANNELS];
static int next_id = 1;

static struct snd_mod *music = NULL;   /* the tune now playing */
static int music_loops = 0;
static struct fade music_fade;

static long sfxgain = UNITY;           /* the player's volume settings */
static long musicgain = UNITY;

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_t mixer_thread;
static volatile int running = 0;


static void fade_start(struct fade *f, int ms, int in) {
  long frames = (long)ms * (HWAUDIO_RATE / 1000);
  if (ms <= 0) {
    f->gain = UNITY;
    f->step = 0;
    return;
  }
  if (in) f->gain = 0;
  f->step = UNITY / frames;
  if (f->step == 0) f->step = 1;
  if (!in) f->step = -f->step;
}


/* returns the gain for the next frame, or -1 once a fade-out has ended */
static long fade_next(struct fade *f) {
  long g = f->gain;
  if (f->step != 0) {
    if (f->step < 0 && g <= 0) return -1;
    f->gain += f->step;
    if (f->gain >= UNITY) {
      f->gain = UNITY;
      f->step = 0;
    }
    if (f->gain < 0) f->gain = 0;
  }
  return g;
}


static int sample(const struct snd_wav *w, long frame) {
  const unsigned char *p = w->pcm + frame * w->channels * 2;
  int v = (int16_t)(p[0] | (p[1] << 8));
  if (w->channels == 2) v = (v + (int16_t)(p[2] | (p[3] << 8))) / 2;
  return v;
}


static void mix_voice(int *acc, struct voice *v) {
  const struct snd_wav *w = v->wav;
  uint64_t step = ((uint64_t)w->rate << 32) / HWAUDIO_RATE;
  int i;

  for (i = 0; i < TICK; i++) {
    long idx = (long)(v->pos >> 32);
    long gain;
    int a, b, frac;

    while (idx >= w->frames) {
      if (v->plays > 0) v->plays--;
      if (v->plays == 0) {
        v->wav = NULL;
        return;
      }
      v->pos -= (uint64_t)w->frames << 32;
      idx = (long)(v->pos >> 32);
    }
    gain = fade_next(&v->fade);
    if (gain < 0) {
      v->wav = NULL;
      return;
    }
    a = sample(w, idx);
    b = (idx + 1 < w->frames) ? sample(w, idx + 1) : a;
    frac = (int)((v->pos >> 17) & 0x7FFF);
    a += (int)(((int64_t)(b - a) * frac) >> 15);
    acc[i] += (int)(((int64_t)a * (((int64_t)gain * sfxgain) >> 16)) >> 16);
    v->pos += step;
  }
}


static void mix_music(int *acc) {
  short buf[TICK];
  int i;

  if (xmp_play_buffer(music->xmp, buf, sizeof(buf), music_loops) != 0) {
    music = NULL;                /* the last repeat has ended */
    return;
  }
  for (i = 0; i < TICK; i++) {
    long gain = fade_next(&music_fade);
    if (gain < 0) {
      music = NULL;
      return;
    }
    acc[i] += (int)(((int64_t)buf[i] * (((int64_t)gain * musicgain) >> 16)) >> 16);
  }
}


/* The original clips hard when music and effects add up to more than 16 bits
 * can hold. This leaves everything below KNEE alone and bends what is above it
 * towards full scale, starting at the same slope. */
static short softclip(int s) {
  int a = (s < 0) ? -s : s;
  if (a > KNEE) {
    const int room = 32767 - KNEE;
    a = KNEE + (int)((int64_t)(a - KNEE) * room / (a - KNEE + room));
    s = (s < 0) ? -a : a;
  }
  return (short)s;
}


static void mix_tick(short *out) {
  int acc[TICK];
  int i;

  memset(acc, 0, sizeof(acc));
  pthread_mutex_lock(&lock);
  if (music != NULL) mix_music(acc);
  for (i = 0; i < CHANNELS; i++) {
    if (voices[i].wav != NULL) mix_voice(acc, &voices[i]);
  }
  pthread_mutex_unlock(&lock);

  for (i = 0; i < TICK; i++) out[i * 2] = out[i * 2 + 1] = softclip(acc[i]);
}


static void *mixer_main(void *arg) {
  struct timespec next;
  const long period = (long)((long long)TICK * 1000000000LL / HWAUDIO_RATE);
  short out[TICK * 2];
  (void)arg;

  clock_gettime(CLOCK_MONOTONIC, &next);
  while (running) {
    next.tv_nsec += period;
    if (next.tv_nsec >= 1000000000L) {
      next.tv_nsec -= 1000000000L;
      next.tv_sec += 1;
    }
    clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next, NULL);
    mix_tick(out);
    hwaudio_write(out, TICK);
  }
  return NULL;
}


/* inits the sound system. returns 0 on success, non-zero otherwise. */
int snd_init(void) {
  if (hwaudio_init() != 0) {
    fprintf(stderr, "snd_init: hwaudio_init failed\n");
    return -1;
  }
  running = 1;
  if (pthread_create(&mixer_thread, NULL, mixer_main, NULL) != 0) {
    fprintf(stderr, "snd_init: pthread_create failed\n");
    running = 0;
    return -1;
  }
  return 0;
}


static unsigned long le32(const unsigned char *p) {
  return (unsigned long)p[0] | ((unsigned long)p[1] << 8) |
         ((unsigned long)p[2] << 16) | ((unsigned long)p[3] << 24);
}


/* loads a WAVE file (16-bit PCM) from memory, which must stay allocated */
struct snd_wav *snd_loadwav(unsigned char *memptr, long memlen) {
  struct snd_wav *res;
  const unsigned char *data = NULL;
  long pos = 12, datalen = 0;
  int channels = 0, rate = 0, bits = 0;

  while (pos + 8 <= memlen) {
    long size = (long)le32(memptr + pos + 4);
    if (size < 0 || size > memlen - pos - 8) break;
    if (memcmp(memptr + pos, "fmt ", 4) == 0 && size >= 16) {
      channels = memptr[pos + 10];
      rate = (int)le32(memptr + pos + 12);
      bits = memptr[pos + 22];
    } else if (memcmp(memptr + pos, "data", 4) == 0) {
      data = memptr + pos + 8;
      datalen = size;
    }
    pos += 8 + size + (size & 1);
  }
  if (data == NULL || bits != 16 || channels < 1 || channels > 2 || rate <= 0) {
    fprintf(stderr, "snd_loadwav: not a 16-bit WAVE file\n");
    return NULL;
  }
  res = malloc(sizeof(*res));
  if (res == NULL) return NULL;
  res->pcm = data;
  res->frames = datalen / (2 * channels);
  res->channels = channels;
  res->rate = rate;
  return res;
}


/* loads a MODule file from memory. returns a pointer to the allocated struct. */
struct snd_mod *snd_loadmod(unsigned char *memptr, long memlen) {
  struct snd_mod *res = malloc(sizeof(*res));
  if (res == NULL) return NULL;
  res->xmp = xmp_create_context();
  if (res->xmp == NULL || xmp_load_module_from_memory(res->xmp, memptr, memlen) != 0) {
    fprintf(stderr, "snd_loadmod: cannot load the module\n");
    if (res->xmp != NULL) xmp_free_context(res->xmp);
    free(res);
    return NULL;
  }
  return res;
}


/* plays a WAVE sample n+1 times (-1 for loop). returns a channel id, or -1 on error */
int snd_playwav(struct snd_wav *wav, int n) {
  int i, id = -1;
  if (wav == NULL || wav->frames == 0) return -1;
  pthread_mutex_lock(&lock);
  for (i = 0; i < CHANNELS; i++) {
    if (voices[i].wav == NULL) {
      voices[i].wav = wav;
      voices[i].pos = 0;
      voices[i].plays = (n < 0) ? -1 : n + 1;
      fade_start(&voices[i].fade, 0, 0);
      id = voices[i].id = next_id++;
      break;
    }
  }
  pthread_mutex_unlock(&lock);
  return id;
}


/* plays the mod module n+1 times (-1 for loop), with a 'fade' miliseconds
 * fade-in effect. returns 0 on success, non-zero otherwise. */
int snd_playmod(struct snd_mod *mod, int n, int fade) {
  int res = -1;
  if (mod == NULL) return -1;
  pthread_mutex_lock(&lock);
  music = NULL;
  xmp_end_player(mod->xmp);      /* harmless if it was not started */
  if (xmp_start_player(mod->xmp, HWAUDIO_RATE, XMP_FORMAT_MONO) == 0) {
    xmp_play_buffer(mod->xmp, NULL, 0, 0);   /* forget buffered sound */
    xmp_set_player(mod->xmp, XMP_PLAYER_VOLUME, MUSIC_VOLUME);
    music_loops = (n < 0) ? 0 : n + 1;       /* 0 is "for ever" to libxmp */
    fade_start(&music_fade, fade, 1);
    music = mod;
    res = 0;
  }
  pthread_mutex_unlock(&lock);
  return res;
}


/* stops playing music, applying a n-miliseconds fadeout (0 for none) */
void snd_modstop(int n) {
  pthread_mutex_lock(&lock);
  if (n <= 0) {
    music = NULL;
  } else if (music != NULL) {
    fade_start(&music_fade, n, 0);
  }
  pthread_mutex_unlock(&lock);
}


/* stops playing a WAVE on channel sndchannel, with fade out of n miliseconds */
void snd_wavstop(int sndchannel, int n) {
  int i;
  pthread_mutex_lock(&lock);
  for (i = 0; i < CHANNELS; i++) {
    if (voices[i].wav != NULL && voices[i].id == sndchannel) {
      if (n <= 0) {
        voices[i].wav = NULL;
      } else {
        fade_start(&voices[i].fade, n, 0);
      }
      break;
    }
  }
  pthread_mutex_unlock(&lock);
}


/* volume of the effects and of the music, 0 (silent) to 10 (full). The steps
 * are squared, which the ear hears as more even. */
void snd_setvolume(int effects, int tune) {
  pthread_mutex_lock(&lock);
  sfxgain = (long)effects * effects * UNITY / 100;
  musicgain = (long)tune * tune * UNITY / 100;
  pthread_mutex_unlock(&lock);
}


/* this should be called from time to time, to let the library do its work */
void snd_update(void) {
}


/* free the memory used by a WAVE sample */
void snd_wavfree(struct snd_wav *wav) {
  int i;
  pthread_mutex_lock(&lock);
  for (i = 0; i < CHANNELS; i++) {
    if (voices[i].wav == wav) voices[i].wav = NULL;
  }
  pthread_mutex_unlock(&lock);
  free(wav);
}


/* free the memory used by a MODule */
void snd_modfree(struct snd_mod *mod) {
  if (mod == NULL) return;
  pthread_mutex_lock(&lock);
  if (music == mod) music = NULL;
  pthread_mutex_unlock(&lock);
  xmp_release_module(mod->xmp);
  xmp_free_context(mod->xmp);
  free(mod);
}


/* closes the sound system */
void snd_close(void) {
  if (running) {
    running = 0;
    pthread_join(mixer_thread, NULL);
  }
  hwaudio_deinit();
}

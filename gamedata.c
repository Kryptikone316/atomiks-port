/*
 * Loads the game data from the player's own copy of the Atomiks 1.0.4.1 source
 * release. Accepted, in the gamedata folder:
 *   - the download as it is (atomiks-1.0.4.1.tar.gz, under any name),
 *   - the same, already gunzipped by a browser (.tar),
 *   - the unpacked folder, or just its data.h and levels.h.
 * The port only reads these files.
 *
 * Copyright (C) 2026 the Atomiks SF3500 port authors. GPL version 3 or later.
 */

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gamedata.h"

/* from tinfl.c, which gz.c compiles in */
extern size_t tinfl_decompress_mem_to_mem(void *out, size_t outlen, const void *in, size_t inlen, int flags);

#define MAX_FILE   (64L * 1024 * 1024)
#define LEVEL_SIZE 546

#define GAMEDATA_DEFINE(name) unsigned char *name; long name##_len;
GAMEDATA_GFX_SND(GAMEDATA_DEFINE)
GAMEDATA_LEVELS(GAMEDATA_DEFINE)

struct wanted {
  const char *name;
  unsigned char **data;
  long *len;
};

#define GAMEDATA_ENTRY(name) { #name, &name, &name##_len },
static const struct wanted gfxsnd[] = { GAMEDATA_GFX_SND(GAMEDATA_ENTRY) };
static const struct wanted levels[] = { GAMEDATA_LEVELS(GAMEDATA_ENTRY) };

#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))


/* reads a whole file and adds a terminating zero */
static unsigned char *readfile(const char *path, long *len) {
  FILE *f = fopen(path, "rb");
  unsigned char *buf = NULL;
  long size;
  if (f == NULL) return NULL;
  if (fseek(f, 0, SEEK_END) == 0 && (size = ftell(f)) > 0 && size <= MAX_FILE) {
    rewind(f);
    buf = malloc((size_t)size + 1);
    if (buf != NULL && fread(buf, 1, (size_t)size, f) != (size_t)size) {
      free(buf);
      buf = NULL;
    }
    if (buf != NULL) {
      buf[size] = 0;
      *len = size;
    }
  }
  fclose(f);
  return buf;
}


/* unpacks a gzip file held in memory, never writing past the size it states */
static unsigned char *gunzip(const unsigned char *in, long inlen, long *outlen) {
  long pos = 10, size;
  unsigned char *out;
  int flags;
  if (inlen < 18 || in[0] != 0x1F || in[1] != 0x8B || in[2] != 8) return NULL;
  flags = in[3];
  if (flags & 4) pos += 2 + in[pos] + ((long)in[pos + 1] << 8);
  if (flags & 8) while (pos < inlen && in[pos++] != 0) {}
  if (flags & 16) while (pos < inlen && in[pos++] != 0) {}
  if (flags & 2) pos += 2;
  if (pos >= inlen - 8) return NULL;
  size = (long)((unsigned long)in[inlen - 4] | ((unsigned long)in[inlen - 3] << 8) |
                ((unsigned long)in[inlen - 2] << 16) | ((unsigned long)in[inlen - 1] << 24));
  if (size <= 0 || size > MAX_FILE) return NULL;
  out = malloc((size_t)size);
  if (out == NULL) return NULL;
  if (tinfl_decompress_mem_to_mem(out, (size_t)size, in + pos, (size_t)(inlen - 8 - pos), 0) != (size_t)size) {
    free(out);
    return NULL;
  }
  *outlen = size;
  return out;
}


/* finds file 'name', in any folder of a tar archive, and returns a
 * zero-terminated copy of it */
static char *tarfile(const unsigned char *tar, long tarlen, const char *name) {
  long pos = 0;
  while (pos + 512 <= tarlen && tar[pos] != 0) {
    char entry[101], sizefield[13];
    const char *base;
    long size;
    memcpy(entry, tar + pos, 100);
    entry[100] = 0;
    memcpy(sizefield, tar + pos + 124, 12);
    sizefield[12] = 0;
    size = strtol(sizefield, NULL, 8);
    pos += 512;
    if (size < 0 || size > tarlen - pos) return NULL;
    base = strrchr(entry, '/');
    base = (base == NULL) ? entry : base + 1;
    if ((tar[pos - 512 + 156] == '0' || tar[pos - 512 + 156] == 0) && strcmp(base, name) == 0) {
      char *copy = malloc((size_t)size + 1);
      if (copy == NULL) return NULL;
      memcpy(copy, tar + pos, (size_t)size);
      copy[size] = 0;
      return copy;
    }
    pos += (size + 511) / 512 * 512;
  }
  return NULL;
}


/* reads one "unsigned char name[] = {0x..,...};  long name_len = Nl;" pair */
static int parsearray(const char *text, const struct wanted *w) {
  char pattern[64];
  const char *p;
  char *end;
  unsigned char *buf, *grown;
  long len = 0, cap = 4096, stated;

  snprintf(pattern, sizeof(pattern), "unsigned char %s[] = {", w->name);
  p = strstr(text, pattern);
  if (p == NULL) return 0;
  p += strlen(pattern);

  buf = malloc((size_t)cap);
  if (buf == NULL) return 0;
  for (;;) {
    unsigned long v;
    while (isspace((unsigned char)*p) || *p == ',') p++;
    if (*p == '}') break;
    v = strtoul(p, &end, 16);
    if (end == p || v > 255) goto fail;
    p = end;
    if (len == cap) {
      cap *= 2;
      grown = realloc(buf, (size_t)cap);
      if (grown == NULL) goto fail;
      buf = grown;
    }
    buf[len++] = (unsigned char)v;
  }

  snprintf(pattern, sizeof(pattern), "long %s_len = ", w->name);
  p = strstr(p, pattern);
  if (p == NULL) goto fail;
  stated = strtol(p + strlen(pattern), NULL, 10);
  /* the release's file2c tool adds one zero byte that the length leaves out */
  if (stated <= 0 || (len != stated && len != stated + 1)) goto fail;

  *w->data = buf;
  *w->len = stated;
  return 1;
fail:
  free(buf);
  return 0;
}


/* parses the two headers; 'from' is only used in messages */
static int parseall(const char *datah, const char *levelsh, const char *from) {
  int i;
  for (i = 0; i < COUNT(gfxsnd); i++) {
    if (!parsearray(datah, &gfxsnd[i])) {
      fprintf(stderr, "gamedata: %s: %s is missing or damaged in data.h\n", from, gfxsnd[i].name);
      return -1;
    }
  }
  for (i = 0; i < COUNT(levels); i++) {
    if (!parsearray(levelsh, &levels[i]) || *levels[i].len < LEVEL_SIZE) {
      fprintf(stderr, "gamedata: %s: %s is missing or damaged in levels.h\n", from, levels[i].name);
      return -1;
    }
  }
  fprintf(stderr, "gamedata: loaded from %s\n", from);
  return 0;
}


static int endswith(const char *s, const char *suffix) {
  size_t n = strlen(s), m = strlen(suffix), i;
  if (n < m) return 0;
  for (i = 0; i < m; i++) {
    if (tolower((unsigned char)s[n - m + i]) != suffix[i]) return 0;
  }
  return 1;
}


static int try_archive(const char *path) {
  unsigned char *file, *tar;
  char *datah, *levelsh;
  long filelen, tarlen;
  int res = -1;

  file = readfile(path, &filelen);
  if (file == NULL) return -1;
  if (filelen > 2 && file[0] == 0x1F && file[1] == 0x8B) {
    tar = gunzip(file, filelen, &tarlen);
    free(file);
    if (tar == NULL) {
      fprintf(stderr, "gamedata: %s does not unpack, is the download complete?\n", path);
      return -1;
    }
  } else {
    tar = file;
    tarlen = filelen;
  }
  datah = tarfile(tar, tarlen, "data.h");
  levelsh = tarfile(tar, tarlen, "levels.h");
  free(tar);
  if (datah != NULL && levelsh != NULL) {
    res = parseall(datah, levelsh, path);
  } else {
    fprintf(stderr, "gamedata: %s has no data.h and levels.h, it must be the Atomiks source download\n", path);
  }
  free(datah);
  free(levelsh);
  return res;
}


static int try_folder(const char *path) {
  char name[1024];
  char *datah, *levelsh;
  long n;
  int res = -1;

  snprintf(name, sizeof(name), "%s/data.h", path);
  datah = (char *)readfile(name, &n);
  snprintf(name, sizeof(name), "%s/levels.h", path);
  levelsh = (char *)readfile(name, &n);
  if (datah != NULL && levelsh != NULL) res = parseall(datah, levelsh, path);
  free(datah);
  free(levelsh);
  return res;
}


int gamedata_load(const char *dir) {
  char path[1024];
  struct dirent *e;
  DIR *d;
  int res;

  snprintf(path, sizeof(path), "%s/atomiks-1.0.4.1.tar.gz", dir);
  if (try_archive(path) == 0) return 0;
  if (try_folder(dir) == 0) return 0;

  d = opendir(dir);
  if (d != NULL) {
    while ((e = readdir(d)) != NULL) {
      /* hidden files, and the name already tried above */
      if (e->d_name[0] == '.' || strcmp(e->d_name, "atomiks-1.0.4.1.tar.gz") == 0) continue;
      snprintf(path, sizeof(path), "%s/%s", dir, e->d_name);
      if (endswith(e->d_name, ".tar.gz") || endswith(e->d_name, ".tgz") || endswith(e->d_name, ".tar")) {
        res = try_archive(path);
      } else {
        res = try_folder(path);
      }
      if (res == 0) {
        closedir(d);
        return 0;
      }
    }
    closedir(d);
  }
  fprintf(stderr, "gamedata: no usable game data in %s/\n", dir);
  return -1;
}

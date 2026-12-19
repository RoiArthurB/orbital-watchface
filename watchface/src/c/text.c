#include "orbital.h"

#define ELLIPSIS 0x2026

void font_load(Font *f, uint32_t id) {
  ResHandle h = resource_get_handle(id);
  size_t n = resource_size(h);
  uint8_t *d = malloc(n);
  if (d && resource_load(h, d, n) != n) {
    free(d);
    d = NULL;
  }
  f->d = d;
  f->h = d ? d[0] : 0;
  f->n = d ? d[2] | d[3] << 8 : 0;
}

void font_unload(Font *f) {
  free((void *)f->d);
  f->d = NULL;
  f->n = 0;
}

static uint16_t next_cp(const char **s) {
  const uint8_t *p = (const uint8_t *)*s;
  uint16_t c = *p++;
  if (c >= 0xE0 && (p[0] & 0xC0) == 0x80 && (p[1] & 0xC0) == 0x80) {
    c = (c & 0x0F) << 12 | (p[0] & 0x3F) << 6 | (p[1] & 0x3F);
    p += 2;
  } else if (c >= 0xC0 && (p[0] & 0xC0) == 0x80) {
    c = (c & 0x1F) << 6 | (p[0] & 0x3F);
    p++;
  } else if (c >= 0x80) {
    c = '?';
  }
  *s = (const char *)p;
  return c;
}

static const uint8_t *glyph(const Font *f, uint16_t c) {
  int lo = 0, hi = f->n - 1;
  while (lo <= hi) {
    int mid = (lo + hi) >> 1;
    const uint8_t *e = f->d + 4 + mid * 4;
    uint16_t k = e[0] | e[1] << 8;
    if (k == c) return f->d + 4 + f->n * 4 + (e[2] | e[3] << 8);
    if (k < c) lo = mid + 1;
    else hi = mid - 1;
  }
  return c == '?' ? NULL : glyph(f, '?');
}

static int adv(const Font *f, uint16_t c) {
  const uint8_t *g = glyph(f, c);
  return g ? g[4] : 0;
}

int text_width(const Font *f, const char *s) {
  int w = 0;
  if (!f->d) return 0;
  while (*s) w += adv(f, next_cp(&s));
  return w;
}

static const char *fit(const Font *f, const char *s, int w, const char **next) {
  const char *brk = NULL, *after = NULL, *p = s;
  int x = 0;
  while (*p) {
    const char *q = p;
    uint16_t c = next_cp(&q);
    if (c == ' ') {
      brk = p;
      after = q;
    }
    x += adv(f, c);
    if (x > w && c != ' ') {
      if (brk) {
        *next = after;
        return brk;
      }
      *next = p == s ? q : p;
      return *next;
    }
    p = q;
  }
  *next = p;
  return p;
}

static void blit(GBitmap *fb, const uint8_t *g, int x, int y, uint8_t col) {
  int w = g[0], h = g[1];
  x += (int8_t)g[2];
  y += (int8_t)g[3];
  const uint8_t *bits = g + 5;
  for (int r = 0; r < h; r++) {
    int yy = y + r;
    if (yy < 0 || yy >= 168) continue;
    GBitmapDataRowInfo ri = gbitmap_get_data_row_info(fb, yy);
    for (int c = 0; c < w; c++) {
      int i = r * w + c, xx = x + c;
      if ((bits[i >> 3] >> (i & 7) & 1) && xx >= ri.min_x && xx <= ri.max_x) ri.data[xx] = col;
    }
  }
}

static void run(GBitmap *fb, const Font *f, const char *s, const char *end, int x, int y, uint8_t col) {
  while (s < end && *s) {
    const uint8_t *g = glyph(f, next_cp(&s));
    if (!g) continue;
    blit(fb, g, x, y, col);
    x += g[4];
  }
}

static const char *trim(const Font *f, const char *s, const char *end, int w) {
  const char *p = s, *best = s;
  int x = 0;
  while (p < end) {
    const char *q = p;
    x += adv(f, next_cp(&q));
    if (x > w) break;
    if (*p != ' ') best = q;
    p = q;
  }
  return best;
}

void text_draw(GContext *ctx, const Font *f, const char *s, GColor col, GRect box, GTextAlignment al, int lines,
               int pitch) {
  if (!f->d) return;
  GBitmap *fb = graphics_capture_frame_buffer(ctx);
  if (!fb) return;
  int y = box.origin.y;
  for (int l = 0; l < lines && *s; l++, y += pitch) {
    const char *next, *end = fit(f, s, box.size.w, &next);
    bool cut = l == lines - 1 && *next;
    if (cut) end = trim(f, s, s + strlen(s), box.size.w - adv(f, ELLIPSIS));
    int x = box.origin.x;
    if (al == GTextAlignmentRight) {
      int w = cut ? adv(f, ELLIPSIS) : 0;
      for (const char *p = s; p < end;) w += adv(f, next_cp(&p));
      x += box.size.w - w;
    }
    run(fb, f, s, end, x, y, col.argb);
    if (cut) {
      for (const char *p = s; p < end;) x += adv(f, next_cp(&p));
      const uint8_t *g = glyph(f, ELLIPSIS);
      if (g) blit(fb, g, x, y, col.argb);
    }
    s = next;
  }
  graphics_release_frame_buffer(ctx, fb);
}

int text_lines(const Font *f, const char *s, int w, int max) {
  int n = 0;
  if (!f->d) return 1;
  while (*s && n < max) {
    const char *next;
    fit(f, s, w, &next);
    s = next;
    n++;
  }
  return n ? n : 1;
}

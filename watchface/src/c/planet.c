#include "orbital.h"

#define Q 1024
#define MAX_PTS 176
#define MAX_SEGS 160
#define N_LIGHTS 16
#define TILT DEG_TO_TRIGANGLE(-20)

enum { R_F, R_D, R_B };
enum { BK_HIDE, BK_SEE, BK_BEHIND };
#define ATTR(role, back) ((role) | ((back) << 2))
#define A_ROLE(a) ((a) & 3)
#define A_BACK(a) (((a) >> 2) & 3)
#define A_FADE 0x10

static int16_t s_pts[MAX_PTS][3];
static uint8_t s_segs[MAX_SEGS][3];
static int16_t s_sx[MAX_PTS], s_sy[MAX_PTS], s_sz[MAX_PTS];
static uint8_t s_npts, s_nsegs, s_dot0, s_ndots, s_light0, s_fix0, s_fix1;
static bool s_outline, s_has_behind, s_has_see;

static inline int32_t qsin(int32_t a) { return sin_lookup(a) * Q / TRIG_MAX_RATIO; }
static inline int32_t qcos(int32_t a) { return cos_lookup(a) * Q / TRIG_MAX_RATIO; }

static int32_t isqrt(int32_t v) {
  if (v <= 0) return 0;
  int32_t r = v, x = (v + 1) / 2;
  while (x < r) {
    r = x;
    x = (x + v / x) / 2;
  }
  return r;
}

static uint8_t add_pt(int32_t x, int32_t y, int32_t z) {
  if (s_npts >= MAX_PTS) return s_npts - 1;
  s_pts[s_npts][0] = x;
  s_pts[s_npts][1] = y;
  s_pts[s_npts][2] = z;
  return s_npts++;
}

static void add_seg(uint8_t a, uint8_t b, uint8_t attr) {
  if (s_nsegs >= MAX_SEGS) return;
  if (A_BACK(attr) == BK_BEHIND) s_has_behind = true;
  if (A_BACK(attr) == BK_SEE) s_has_see = true;
  s_segs[s_nsegs][0] = a;
  s_segs[s_nsegs][1] = b;
  s_segs[s_nsegs][2] = attr;
  s_nsegs++;
}

static void add_ring(const int32_t c[3], const int32_t u[3], const int32_t v[3], int32_t cr, int32_t sr,
                     uint8_t n, uint8_t attr) {
  uint8_t first = s_npts;
  for (uint8_t i = 0; i < n; i++) {
    int32_t a = TRIG_MAX_ANGLE * i / n;
    int32_t ca = qcos(a), sa = qsin(a);
    int32_t p[3];
    for (int k = 0; k < 3; k++) p[k] = (c[k] * cr + (u[k] * ca + v[k] * sa) / Q * sr) / Q;
    add_pt(p[0], p[1], p[2]);
  }
  for (uint8_t i = 0; i < n; i++) add_seg(first + i, first + (i + 1) % n, attr);
}

static const int32_t AX_N[3] = {0, -Q, 0}, AX_X[3] = {Q, 0, 0}, AX_Z[3] = {0, 0, Q}, AX_Y[3] = {0, Q, 0};

static void add_lat(int32_t lat, uint8_t n, uint8_t attr) {
  add_ring(AX_N, AX_X, AX_Z, qsin(lat), qcos(lat), n, attr);
}

static void add_band(int32_t y, uint8_t n, uint8_t attr) {
  add_ring(AX_N, AX_X, AX_Z, -y, isqrt(Q * Q - y * y), n, attr);
}

static void add_meridian(int32_t lon, uint8_t n, uint8_t attr) {
  int32_t c[3] = {qcos(lon), 0, -qsin(lon)};
  int32_t v[3] = {qsin(lon), 0, qcos(lon)};
  add_ring(c, AX_Y, v, 0, Q, n, attr);
}

static void surface(int32_t lon, int32_t lat, int32_t out[3]) {
  int32_t cl = qcos(lat);
  out[0] = cl * qsin(lon) / Q;
  out[1] = -qsin(lat);
  out[2] = cl * qcos(lon) / Q;
}

static void add_crater(int32_t lon, int32_t lat, int32_t size, uint8_t n, uint8_t attr) {
  int32_t c[3], u[3], v[3];
  surface(lon, lat, c);
  int32_t len = isqrt(c[2] * c[2] + c[0] * c[0]);
  if (len == 0) len = 1;
  u[0] = c[2] * Q / len;
  u[1] = 0;
  u[2] = -c[0] * Q / len;
  v[0] = c[1] * u[2] / Q;
  v[1] = (c[2] * u[0] - c[0] * u[2]) / Q;
  v[2] = -c[1] * u[0] / Q;
  add_ring(c, u, v, qcos(size), qsin(size), n, attr);
}

static void build_globe(void) {
  add_lat(DEG_TO_TRIGANGLE(35), 20, ATTR(R_D, BK_HIDE));
  add_lat(0, 20, ATTR(R_D, BK_HIDE));
  add_lat(DEG_TO_TRIGANGLE(-35), 20, ATTR(R_D, BK_HIDE));
  for (int i = 0; i < 3; i++) add_meridian(DEG_TO_TRIGANGLE(60 * i), 20, ATTR(R_F, BK_HIDE));
}

static void build_ringed(void) {
  add_lat(DEG_TO_TRIGANGLE(30), 20, ATTR(R_D, BK_HIDE));
  add_lat(DEG_TO_TRIGANGLE(-30), 20, ATTR(R_D, BK_HIDE));
  add_meridian(0, 20, ATTR(R_F, BK_HIDE));
  add_meridian(DEG_TO_TRIGANGLE(90), 20, ATTR(R_F, BK_HIDE));
  s_fix0 = s_npts;
  add_ring(AX_N, AX_X, AX_Z, 0, Q * 19 / 10, 32, ATTR(R_F, BK_BEHIND));
  add_ring(AX_N, AX_X, AX_Z, 0, Q * 7 / 4, 32, ATTR(R_D, BK_BEHIND));
  s_fix1 = s_npts;
  int32_t sr = qsin(DEG_TO_TRIGANGLE(-17)), cr = qcos(DEG_TO_TRIGANGLE(-17));
  for (uint8_t i = s_fix0; i < s_fix1; i++) {
    int32_t x = s_pts[i][0], y = s_pts[i][1];
    s_pts[i][0] = (x * cr - y * sr) / Q;
    s_pts[i][1] = (x * sr + y * cr) / Q;
  }
}

static void build_geodesic(void) {
  static const int8_t sg[2] = {1, -1};
  const int32_t a = 538, b = 871;
  for (int i = 0; i < 2; i++) {
    for (int j = 0; j < 2; j++) {
      add_pt(0, sg[i] * a, sg[j] * b);
      add_pt(sg[i] * a, sg[j] * b, 0);
      add_pt(sg[j] * b, 0, sg[i] * a);
    }
  }
  for (uint8_t i = 0; i < 12; i++) {
    for (uint8_t j = i + 1; j < 12; j++) {
      int32_t d = 0;
      for (int k = 0; k < 3; k++) {
        int32_t e = s_pts[i][k] - s_pts[j][k];
        d += e * e;
      }
      if (d > 1000000 && d < 1300000) add_seg(i, j, ATTR(R_F, BK_SEE));
    }
  }
}

static void build_dots(void) {
  const uint8_t n = 110;
  s_dot0 = s_npts;
  for (uint8_t q = 0; q < n; q++) {
    int32_t y = Q - (2 * q + 1) * Q / n;
    int32_t rad = isqrt(Q * Q - y * y);
    int32_t th = (q * 25033) & 0xFFFF;
    add_pt(qcos(th) * rad / Q, y, qsin(th) * rad / Q);
  }
  s_ndots = n;
}

static void build_bands(void) {
  for (int q = -4; q <= 4; q++) add_band(q * Q / 5, 16, ATTR((q & 1) ? R_D : R_F, BK_SEE));
  add_crater(0, DEG_TO_TRIGANGLE(-22), DEG_TO_TRIGANGLE(12), 8, ATTR(R_F, BK_HIDE));
}

static void build_moon(void) {
  static const int16_t cr[6][3] = {{11, 29, 16}, {80, -17, 11}, {149, 11, 19},
                                   {212, -32, 9}, {264, 34, 13}, {309, -6, 10}};
  for (int i = 0; i < 6; i++) {
    add_crater(DEG_TO_TRIGANGLE(cr[i][0]), DEG_TO_TRIGANGLE(cr[i][1]), DEG_TO_TRIGANGLE(cr[i][2]), 10,
               ATTR(R_F, BK_HIDE) | A_FADE);
  }
}

static void build_lights(void) {
  uint32_t seed = 3;
  s_light0 = s_npts;
  for (int i = 0; i < N_LIGHTS; i++) {
    seed = seed * 1103515245u + 12345u;
    int32_t lon = (seed >> 8) & 0xFFFF;
    seed = seed * 1103515245u + 12345u;
    int32_t lat = (int32_t)((seed >> 8) % DEG_TO_TRIGANGLE(110)) - DEG_TO_TRIGANGLE(55);
    int32_t p[3];
    surface(lon, lat, p);
    add_pt(p[0], p[1], p[2]);
  }
}

void planet_build(uint8_t type) {
  s_npts = s_nsegs = s_ndots = s_dot0 = 0;
  s_fix0 = s_fix1 = 0;
  s_has_behind = s_has_see = false;
  s_outline = type != PLANET_GEODESIC && type != PLANET_DOTS;
  switch (type) {
    case PLANET_RINGED: build_ringed(); break;
    case PLANET_GEODESIC: build_geodesic(); break;
    case PLANET_DOTS: build_dots(); break;
    case PLANET_BANDS: build_bands(); break;
    case PLANET_MOON: build_moon(); break;
    default: build_globe(); break;
  }
  build_lights();
}

static void project(GPoint c, int r, int32_t spin) {
  int32_t sy = sin_lookup(spin), cy = cos_lookup(spin);
  int32_t sx = sin_lookup(TILT), cx = cos_lookup(TILT);
  for (uint8_t i = 0; i < s_npts; i++) {
    int32_t x = s_pts[i][0], y = s_pts[i][1], z = s_pts[i][2];
    if (i < s_fix0 || i >= s_fix1) {
      int32_t x1 = (x * cy + z * sy) / TRIG_MAX_RATIO;
      z = (z * cy - x * sy) / TRIG_MAX_RATIO;
      x = x1;
    }
    int32_t y2 = (y * cx - z * sx) / TRIG_MAX_RATIO;
    int32_t z2 = (y * sx + z * cx) / TRIG_MAX_RATIO;
    int32_t px = x * r, py = y2 * r;
    s_sx[i] = c.x + (px + (px >= 0 ? Q / 2 : -Q / 2)) / Q;
    s_sy[i] = c.y + (py + (py >= 0 ? Q / 2 : -Q / 2)) / Q;
    s_sz[i] = z2;
  }
}

static inline void seg_line(GContext *ctx, const uint8_t *sg) {
  graphics_draw_line(ctx, GPoint(s_sx[sg[0]], s_sy[sg[0]]), GPoint(s_sx[sg[1]], s_sy[sg[1]]));
}

static inline void dot(GContext *ctx, uint8_t i) { graphics_draw_pixel(ctx, GPoint(s_sx[i], s_sy[i])); }

void planet_draw(GContext *ctx, GPoint c, int r, int32_t spin, bool night) {
  const GColor pal[3] = {
    night ? GColorVeryLightBlue : GColorChromeYellow,
    night ? GColorDukeBlue : GColorWindsorTan,
    night ? GColorOxfordBlue : GColorBulgarianRose,
  };
  project(c, r, spin);

  if (night) {
    graphics_context_set_stroke_width(ctx, 2);
    graphics_context_set_stroke_color(ctx, GColorOxfordBlue);
    graphics_draw_circle(ctx, c, r + 2);
    graphics_context_set_stroke_width(ctx, 1);
  }

  for (uint8_t i = 0; s_has_behind && i < s_nsegs; i++) {
    const uint8_t *sg = s_segs[i];
    if (A_BACK(sg[2]) != BK_BEHIND || s_sz[sg[0]] + s_sz[sg[1]] >= 0) continue;
    uint8_t role = A_ROLE(sg[2]);
    graphics_context_set_stroke_color(ctx, pal[role < R_B ? role + 1 : R_B]);
    seg_line(ctx, sg);
  }

  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_circle(ctx, c, r);

  graphics_context_set_stroke_color(ctx, pal[R_B]);
  for (uint8_t i = 0; s_has_see && i < s_nsegs; i++) {
    const uint8_t *sg = s_segs[i];
    if (A_BACK(sg[2]) == BK_SEE && s_sz[sg[0]] + s_sz[sg[1]] < 0) seg_line(ctx, sg);
  }
  for (uint8_t i = s_dot0; i < s_dot0 + s_ndots; i++) {
    if (s_sz[i] <= 0) dot(ctx, i);
  }

  if (s_outline) {
    graphics_context_set_stroke_color(ctx, pal[R_F]);
    graphics_draw_circle(ctx, c, r);
  }

  uint8_t last = 0xFF;
  for (uint8_t i = 0; i < s_nsegs; i++) {
    const uint8_t *sg = s_segs[i];
    int32_t z = s_sz[sg[0]] + s_sz[sg[1]];
    if (z < 0) continue;
    uint8_t role = A_ROLE(sg[2]);
    if ((sg[2] & A_FADE) && z < 800 && role < R_B) role++;
    if (role != last) {
      graphics_context_set_stroke_color(ctx, pal[role]);
      last = role;
    }
    seg_line(ctx, sg);
  }

  for (uint8_t i = s_dot0; i < s_dot0 + s_ndots; i++) {
    if (s_sz[i] <= 0) continue;
    graphics_context_set_stroke_color(ctx, s_sz[i] > Q / 2 ? pal[R_F] : pal[R_D]);
    dot(ctx, i);
  }

  if (night) {
    graphics_context_set_stroke_color(ctx, GColorIcterine);
    for (uint8_t i = s_light0; i < s_npts; i++) {
      if (s_sz[i] > Q / 8) dot(ctx, i);
    }
  }
}

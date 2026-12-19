#include "orbital.h"

#define C_AMBER GColorChromeYellow
#define C_DIM GColorWindsorTan
#define C_DEEP GColorBulgarianRose
#define C_HOT GColorSunsetOrange
#define C_ALLDAY GColorPictonBlue
#define LINE_H 14
#define BOX_Y 42
#define QUARTER (TRIG_MAX_ANGLE / 4)
#define ORBIT_STEPS 48

typedef struct {
  int16_t cx, cy, rx, ry, pr, ring;
} Orbit;

typedef struct {
  int32_t now;
  int32_t local_sec;
  int8_t next;
  int8_t clash;
  uint8_t n_allday;
  int8_t allday[3];
  uint16_t visible;
  uint16_t front;
  GPoint wp[MAX_EVENTS];
} Frame;

static Font s_small, s_title, s_big;
static char s_buf[3 * TITLE_LEN];
static struct tm s_tm;
static GPoint s_quad_pts[4];
static GPath s_quad = {.num_points = 4, .points = s_quad_pts};
static GPoint s_ring[ORBIT_STEPS];
static int16_t s_ring_cy = -1, s_ring_ry = -1;

static const char *const DAYS[7] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
static const uint8_t DIGIT_SEGS[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
static const int8_t SEG_RECTS[7][4] = {
  {3, 0, 10, 3}, {13, 3, 3, 12}, {13, 15, 3, 12}, {3, 27, 10, 3}, {0, 15, 3, 12}, {0, 3, 3, 12}, {3, 13, 10, 3},
};

void face_init(void) {
  font_load(&s_small, RESOURCE_ID_FONT_S);
  font_load(&s_title, RESOURCE_ID_FONT_T);
  font_load(&s_big, RESOURCE_ID_FONT_B);
}

void face_deinit(void) {
  font_unload(&s_small);
  font_unload(&s_title);
  font_unload(&s_big);
}

static GColor dim(GColor c) {
  if (c.r) c.r--;
  if (c.g) c.g--;
  if (c.b) c.b--;
  return c;
}

static const Calendar *cal_of(const Event *e) {
  static const Calendar fallback = {.color = 0xF8, .shape = SHAPE_SQUARE, .name = ""};
  return e->cal < g_model.n_cals ? &g_model.cals[e->cal] : &fallback;
}

static GColor cal_color(const Calendar *c) { return (GColor){.argb = c->color | 0xC0}; }

static void text(GContext *ctx, const char *s, const Font *f, GColor col, int x, int y, int w, GTextAlignment al) {
  text_draw(ctx, f, s, col, GRect(x, y, w, f->h), al, 1, 0);
}

static void quad(GContext *ctx, int x0, int y0, int x1, int y1, int bottom) {
  s_quad_pts[0] = GPoint(x0 + (bottom - y0) / 10, y0);
  s_quad_pts[1] = GPoint(x1 + (bottom - y0) / 10, y0);
  s_quad_pts[2] = GPoint(x1 + (bottom - y1) / 10, y1);
  s_quad_pts[3] = GPoint(x0 + (bottom - y1) / 10, y1);
  gpath_draw_filled(ctx, &s_quad);
}

static int draw_digit(GContext *ctx, int x, int y, int d) {
  uint8_t m = DIGIT_SEGS[d];
  for (int k = 0; k < 7; k++) {
    if (!(m & (1 << k))) continue;
    const int8_t *r = SEG_RECTS[k];
    quad(ctx, x + r[0], y + r[1], x + r[0] + r[2] - 1, y + r[1] + r[3] - 1, y + 30);
  }
  return x + 20;
}

static void draw_time(GContext *ctx, const struct tm *t) {
  int h = t->tm_hour;
  if (!clock_is_24h_style()) h = h % 12 ? h % 12 : 12;
  graphics_context_set_fill_color(ctx, C_AMBER);
  int x = 6, y = 6;
  if (h >= 10 || clock_is_24h_style()) x = draw_digit(ctx, x, y, h / 10);
  else x += 20;
  x = draw_digit(ctx, x, y, h % 10);
  quad(ctx, x + 1, y + 9, x + 3, y + 11, y + 30);
  quad(ctx, x + 1, y + 19, x + 3, y + 21, y + 30);
  x += 9;
  x = draw_digit(ctx, x, y, t->tm_min / 10);
  draw_digit(ctx, x, y, t->tm_min % 10);
}

static int32_t sec_angle(int32_t ls) {
  ls %= 43200;
  if (ls < 0) ls += 43200;
  return ls * 4096 / 2700 - QUARTER;
}

static int32_t dial_angle(const Frame *f, int32_t t) { return sec_angle(f->local_sec + (t - f->now)); }

static int32_t clock_angle(int32_t t) {
  time_t tt = t;
  struct tm *lt = localtime(&tt);
  return sec_angle(lt->tm_hour * 3600 + lt->tm_min * 60 + lt->tm_sec);
}

static GPoint orbit_pt(const Orbit *o, int32_t a) {
  return GPoint(o->cx + cos_lookup(a) * o->rx / TRIG_MAX_RATIO, o->cy + sin_lookup(a) * o->ry / TRIG_MAX_RATIO);
}

static void cache_ring(const Orbit *o) {
  if (s_ring_cy == o->cy && s_ring_ry == o->ry) return;
  for (int i = 0; i < ORBIT_STEPS; i++) s_ring[i] = orbit_pt(o, i * (TRIG_MAX_ANGLE / ORBIT_STEPS) - QUARTER);
  s_ring_cy = o->cy;
  s_ring_ry = o->ry;
}

static void draw_orbit_half(GContext *ctx, bool front) {
  graphics_context_set_stroke_color(ctx, front ? C_DIM : C_DEEP);
  int first = front ? ORBIT_STEPS / 4 : 3 * ORBIT_STEPS / 4;
  for (int k = 0; k < ORBIT_STEPS / 2; k++) {
    int i = (first + k) % ORBIT_STEPS;
    graphics_draw_line(ctx, s_ring[i], s_ring[(i + 1) % ORBIT_STEPS]);
  }
}

static void draw_ticks(GContext *ctx) {
  for (int h = 0; h < 12; h++) {
    GPoint p = s_ring[h * (ORBIT_STEPS / 12)];
    graphics_context_set_fill_color(ctx, h % 3 ? C_DEEP : C_DIM);
    graphics_fill_rect(ctx, GRect(p.x - 1, p.y - 1, 2, 2), 0, GCornerNone);
  }
}

static void draw_shape(GContext *ctx, GPoint p, int r, uint8_t shape, GColor col, bool mark) {
  graphics_context_set_stroke_color(ctx, col);
  int x = p.x, y = p.y;
  switch (shape) {
    case SHAPE_CIRCLE: graphics_draw_circle(ctx, p, r); break;
    case SHAPE_DIAMOND:
      graphics_draw_line(ctx, GPoint(x, y - r - 1), GPoint(x + r + 1, y));
      graphics_draw_line(ctx, GPoint(x + r + 1, y), GPoint(x, y + r + 1));
      graphics_draw_line(ctx, GPoint(x, y + r + 1), GPoint(x - r - 1, y));
      graphics_draw_line(ctx, GPoint(x - r - 1, y), GPoint(x, y - r - 1));
      break;
    case SHAPE_TRIANGLE:
      graphics_draw_line(ctx, GPoint(x, y - r - 1), GPoint(x + r + 1, y + r));
      graphics_draw_line(ctx, GPoint(x + r + 1, y + r), GPoint(x - r - 1, y + r));
      graphics_draw_line(ctx, GPoint(x - r - 1, y + r), GPoint(x, y - r - 1));
      break;
    default: graphics_draw_rect(ctx, GRect(x - r, y - r, 2 * r + 1, 2 * r + 1)); break;
  }
  if (mark) {
    graphics_context_set_fill_color(ctx, col);
    graphics_fill_rect(ctx, GRect(x - 1, y - 1, 2, 2), 0, GCornerNone);
  }
}

static bool in_window(const Frame *f, const Event *e) {
  return !(e->flags & EVF_ALLDAY) && e->start > f->now && e->start - f->now <= WINDOW_SECS;
}

static void place_waypoints(Frame *f, const Orbit *o) {
  for (int i = 0; i < g_model.n_events; i++) {
    const Event *e = &g_model.events[i];
    if (!in_window(f, e)) continue;
    int dup = 0;
    for (int j = 0; j < i; j++) {
      if ((f->visible & (1 << j)) && g_model.events[j].start == e->start) dup++;
    }
    int32_t a = clock_angle(e->start);
    GPoint p = orbit_pt(o, a);
    f->wp[i] = GPoint(p.x + dup * 4, p.y - dup * 4);
    f->visible |= 1 << i;
    if (sin_lookup(a) > 0) f->front |= 1 << i;
  }
}

static void draw_waypoints(GContext *ctx, const Frame *f, bool front, GColor hot) {
  int32_t next_start = f->next >= 0 ? g_model.events[f->next].start : 0;
  for (int i = g_model.n_events - 1; i >= 0; i--) {
    if (!(f->visible & (1 << i)) || ((f->front >> i) & 1) != front) continue;
    const Event *e = &g_model.events[i];
    const Calendar *c = cal_of(e);
    GPoint p = f->wp[i];
    bool is_next = f->next >= 0 && e->start == next_start;
    graphics_context_set_fill_color(ctx, GColorBlack);
    graphics_fill_rect(ctx, GRect(p.x - 5, p.y - 5, 10, 10), 0, GCornerNone);
    GColor col = cal_color(c);
    draw_shape(ctx, p, 3, c->shape, i == f->next ? hot : is_next ? col : dim(col), is_next);
  }
}

static void draw_ship(GContext *ctx, const Frame *f, const Orbit *o) {
  graphics_context_set_stroke_color(ctx, C_AMBER);
  graphics_context_set_stroke_width(ctx, 2);
  GPoint p = orbit_pt(o, dial_angle(f, f->now - 5400));
  for (int i = 1; i <= 15; i++) {
    GPoint q = orbit_pt(o, dial_angle(f, f->now - 5400 + i * 360));
    graphics_draw_line(ctx, p, q);
    p = q;
  }
  graphics_context_set_stroke_width(ctx, 1);

  int32_t a = dial_angle(f, f->now);
  int32_t dx = -sin_lookup(a) * o->rx / 256, dy = cos_lookup(a) * o->ry / 256;
  int32_t h = atan2_lookup(dy, dx);
  int32_t s = sin_lookup(h), c = cos_lookup(h);
  static const int8_t ship[4][2] = {{5, 0}, {-4, -4}, {-2, 0}, {-4, 4}};
  for (int i = 0; i < 4; i++) {
    s_quad_pts[i] = GPoint(p.x + (ship[i][0] * c - ship[i][1] * s) / TRIG_MAX_RATIO,
                           p.y + (ship[i][0] * s + ship[i][1] * c) / TRIG_MAX_RATIO);
  }
  graphics_context_set_fill_color(ctx, GColorWhite);
  gpath_draw_filled(ctx, &s_quad);
}

static void draw_stars(GContext *ctx, bool night) {
  uint32_t seed = 9;
  graphics_context_set_stroke_color(ctx, night ? GColorLightGray : C_DEEP);
  int n = night ? 55 : 40;
  for (int i = 0; i < n; i++) {
    seed = seed * 1103515245u + 12345u;
    int x = (seed >> 16) % 144;
    seed = seed * 1103515245u + 12345u;
    int y = 44 + (seed >> 16) % 92;
    graphics_draw_pixel(ctx, GPoint(x, y));
  }
}

static void dotted_ring(GContext *ctx, GPoint c, int r) {
  graphics_context_set_stroke_color(ctx, C_ALLDAY);
  int n = r * 2;
  for (int i = 0; i < n; i++) {
    int32_t a = TRIG_MAX_ANGLE * i / n;
    graphics_draw_pixel(ctx, GPoint(c.x + cos_lookup(a) * r / TRIG_MAX_RATIO, c.y + sin_lookup(a) * r / TRIG_MAX_RATIO));
  }
}

static void dashed_rect(GContext *ctx, GRect r) {
  for (int x = r.origin.x; x < r.origin.x + r.size.w; x += 3) {
    graphics_draw_line(ctx, GPoint(x, r.origin.y), GPoint(x + 1, r.origin.y));
    graphics_draw_line(ctx, GPoint(x, r.origin.y + r.size.h - 1), GPoint(x + 1, r.origin.y + r.size.h - 1));
  }
  for (int y = r.origin.y; y < r.origin.y + r.size.h; y += 3) {
    graphics_draw_line(ctx, GPoint(r.origin.x, y), GPoint(r.origin.x, y + 1));
    graphics_draw_line(ctx, GPoint(r.origin.x + r.size.w - 1, y), GPoint(r.origin.x + r.size.w - 1, y + 1));
  }
}

static void tag(GContext *ctx, const char *s, GColor col, int right, int y) {
  int w = text_width(&s_small, s) + 6;
  graphics_context_set_stroke_color(ctx, col);
  dashed_rect(ctx, GRect(right - w, y, w, 11));
  text(ctx, s, &s_small, col, right - w + 3, y - 1, w, GTextAlignmentLeft);
}

static void brackets(GContext *ctx, GRect b, GColor col) {
  graphics_context_set_fill_color(ctx, col);
  int x0 = b.origin.x, y0 = b.origin.y, x1 = x0 + b.size.w - 1, y1 = y0 + b.size.h - 1;
  graphics_fill_rect(ctx, GRect(x0, y0, 5, 1), 0, GCornerNone);
  graphics_fill_rect(ctx, GRect(x0, y0, 1, 5), 0, GCornerNone);
  graphics_fill_rect(ctx, GRect(x1 - 4, y0, 5, 1), 0, GCornerNone);
  graphics_fill_rect(ctx, GRect(x1, y0, 1, 5), 0, GCornerNone);
  graphics_fill_rect(ctx, GRect(x0, y1, 5, 1), 0, GCornerNone);
  graphics_fill_rect(ctx, GRect(x0, y1 - 4, 1, 5), 0, GCornerNone);
  graphics_fill_rect(ctx, GRect(x1 - 4, y1, 5, 1), 0, GCornerNone);
  graphics_fill_rect(ctx, GRect(x1, y1 - 4, 1, 5), 0, GCornerNone);
}

static void draw_countdown(GContext *ctx, const Frame *f, GColor hot) {
  text(ctx, "NEXT IN", &s_small, C_DIM, 60, 3, 78, GTextAlignmentRight);
  char *buf = s_buf;
  if (f->next < 0) {
    text(ctx, "FREE", &s_big, GColorMayGreen, 60, 12, 79, GTextAlignmentRight);
    return;
  }
  int32_t mins = (g_model.events[f->next].start - f->now + 59) / 60;
  if (mins < 60) snprintf(buf, 16, "%dM", (int)mins);
  else snprintf(buf, 16, "%dH%02d", (int)(mins / 60), (int)(mins % 60));
  text(ctx, buf, &s_big, hot, 60, 12, 79, GTextAlignmentRight);
}

static void draw_callout(GContext *ctx, const Frame *f, GColor hot) {
  const Event *e = &g_model.events[f->next];
  const Calendar *c = cal_of(e);
  const Event *other = NULL;
  if (f->clash > 1) {
    for (int i = 0; i < g_model.n_events; i++) {
      if (i != f->next && (f->visible & (1 << i)) && g_model.events[i].start == e->start) {
        other = &g_model.events[i];
        break;
      }
    }
  }
  int lines = 1;
  if (!other) {
    lines = text_lines(&s_title, e->title, 128, 2);
  }
  int bh = 13 + lines * LINE_H + (other ? 12 : 0);
  GRect box = GRect(4, BOX_Y, 136, bh);

  GPoint wp = f->wp[f->next];
  if (wp.y - 5 > BOX_Y + bh) {
    graphics_context_set_stroke_color(ctx, hot);
    graphics_draw_line(ctx, GPoint(wp.x, BOX_Y + bh), GPoint(wp.x, wp.y - 5));
  }
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, box, 0, GCornerNone);
  brackets(ctx, box, hot);

  char *when = s_buf;
  time_t ts = f->now;
  int today = localtime(&ts)->tm_yday;
  ts = e->start;
  s_tm = *localtime(&ts);
  int n = 0;
  if (s_tm.tm_yday != today) n = snprintf(when, 5, "%s ", DAYS[s_tm.tm_wday]);
  strftime(when + n, 6, clock_is_24h_style() ? "%H:%M" : "%I:%M", &s_tm);
  int x = 9;
  text(ctx, when, &s_small, hot, x, BOX_Y + 1, 60, GTextAlignmentLeft);
  x += text_width(&s_small, when) + 5;
  GColor cc = cal_color(c);
  draw_shape(ctx, GPoint(x + 3, BOX_Y + 7), 2, c->shape, cc, true);
  if (c->name[0]) text(ctx, c->name, &s_small, cc, x + 9, BOX_Y + 1, 50, GTextAlignmentLeft);

  if (other) tag(ctx, "CLASH ×2", C_HOT, 137, BOX_Y + 2);
  else if (e->flags & EVF_TENTATIVE) tag(ctx, "TENTATIVE", hot, 137, BOX_Y + 2);

  text_draw(ctx, &s_title, e->title, GColorWhite, GRect(9, BOX_Y + 10, 128, 0), GTextAlignmentLeft, lines, LINE_H);
  if (other) {
    snprintf(s_buf, TITLE_LEN + 2, "+ %s", other->title);
    text(ctx, s_buf, &s_small, GColorLightGray, 9, BOX_Y + 10 + LINE_H, 128, GTextAlignmentLeft);
  }
}

static void draw_allday(GContext *ctx, const Frame *f) {
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, GRect(0, 128, 144, 11), 0, GCornerNone);
  text(ctx, "ALL DAY", &s_small, C_ALLDAY, 4, 127, 34, GTextAlignmentLeft);
  s_buf[0] = 0;
  for (int i = 0; i < f->n_allday; i++) {
    if (i) strncat(s_buf, " · ", sizeof(s_buf) - strlen(s_buf) - 1);
    strncat(s_buf, g_model.events[f->allday[i]].title, sizeof(s_buf) - strlen(s_buf) - 1);
  }
  text(ctx, s_buf, &s_small, GColorWhite, 38, 127, 102, GTextAlignmentLeft);
}

static void gauge(GContext *ctx, int x, const char *label, int32_t num, int32_t den, GColor fill) {
  text(ctx, label, &s_small, C_DIM, x, 141, 64, GTextAlignmentLeft);
  graphics_context_set_stroke_color(ctx, C_DIM);
  graphics_draw_rect(ctx, GRect(x, 153, 63, 8));
  if (num > den) num = den;
  if (num > 0 && den > 0) {
    graphics_context_set_fill_color(ctx, fill);
    graphics_fill_rect(ctx, GRect(x + 2, 155, 59 * num / den, 4), 0, GCornerNone);
  }
}

static void draw_gauges(GContext *ctx) {
  graphics_context_set_fill_color(ctx, C_DIM);
  graphics_fill_rect(ctx, GRect(0, 140, 144, 1), 0, GCornerNone);
  char *buf = s_buf;
  BatteryChargeState b = battery_state_service_peek();
  snprintf(buf, 24, "PWR %d%%", b.charge_percent);
  gauge(ctx, 4, buf, b.charge_percent, 100, b.charge_percent < 30 ? C_HOT : C_AMBER);

  const Settings *st = &g_model.settings;
  bool steps = st->unit == UNIT_STEPS;
  int32_t v = 0;
#if defined(PBL_HEALTH)
  HealthMetric m = steps ? HealthMetricStepCount : HealthMetricWalkedDistanceMeters;
  time_t start = time_start_of_today();
  if (health_service_metric_accessible(m, start, time(NULL)) & HealthServiceAccessibilityMaskAvailable) {
    v = health_service_sum_today(m);
  }
#endif
  int32_t goal = st->goal ? (int32_t)st->goal : (steps ? 10000 : 7000);
  if (steps) {
    if (v >= 1000) snprintf(buf, 24, "STEPS %d.%dK", (int)(v / 1000), (int)(v % 1000 / 100));
    else snprintf(buf, 24, "STEPS %d", (int)v);
  } else {
    snprintf(buf, 24, "DIST %d.%dKM", (int)(v / 1000), (int)(v % 1000 / 100));
  }
  gauge(ctx, 76, buf, v, goal, C_AMBER);
}

static void scan(Frame *f) {
  f->next = -1;
  f->clash = 0;
  f->n_allday = 0;
  for (int i = 0; i < g_model.n_events; i++) {
    const Event *e = &g_model.events[i];
    if (e->flags & EVF_ALLDAY) {
      if (e->start <= f->now && f->now < e->start + (int32_t)e->dur_min * 60 && f->n_allday < 3) {
        f->allday[f->n_allday++] = i;
      }
      continue;
    }
    if (!in_window(f, e)) continue;
    if (f->next < 0 || e->start < g_model.events[f->next].start) {
      f->next = i;
      f->clash = 1;
    } else if (e->start == g_model.events[f->next].start) {
      f->clash++;
    }
  }
}

void face_draw(GContext *ctx, GRect bounds, time_t now, int32_t spin) {
  graphics_context_set_antialiased(ctx, true);
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);

  static struct tm t;
  static Frame f;
  t = *localtime(&now);
  f = (Frame){.now = now, .local_sec = t.tm_hour * 3600 + t.tm_min * 60 + t.tm_sec};
  scan(&f);

  int mins = t.tm_hour * 60 + t.tm_min;
  bool night = mins < g_model.settings.rise || mins >= g_model.settings.set;

  Orbit o = f.next >= 0 ? (Orbit){72, 108, 62, 21, 14, 20} : (Orbit){72, f.n_allday ? 84 : 90, 62, 26, 18, 24};

  GColor hot = C_HOT;
  if (f.next >= 0) {
    int32_t left = g_model.events[f.next].start - f.now;
    hot = left <= 600 ? C_HOT : cal_color(cal_of(&g_model.events[f.next]));
  }

  cache_ring(&o);
  place_waypoints(&f, &o);

  draw_stars(ctx, night);
  draw_orbit_half(ctx, false);
  draw_ticks(ctx);
  draw_waypoints(ctx, &f, false, hot);
  if (f.n_allday) dotted_ring(ctx, GPoint(o.cx, o.cy), o.ring);
  planet_draw(ctx, GPoint(o.cx, o.cy), o.pr, (t.tm_min % 60) * (TRIG_MAX_ANGLE / 60) + spin, night);
  draw_orbit_half(ctx, true);
  draw_waypoints(ctx, &f, true, hot);
  draw_ship(ctx, &f, &o);

  draw_time(ctx, &t);
  draw_countdown(ctx, &f, hot);
  if (f.next >= 0) draw_callout(ctx, &f, hot);
  if (f.n_allday) draw_allday(ctx, &f);
  draw_gauges(ctx);
}

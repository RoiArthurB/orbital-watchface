#pragma once
#include <pebble.h>

#define MAX_EVENTS 12
#define MAX_CALS 8
#define TITLE_LEN 48
#define CAL_NAME_LEN 11
#define WINDOW_SECS (12 * 3600)

enum { EVF_TENTATIVE = 1, EVF_ALLDAY = 2 };
enum { SHAPE_SQUARE, SHAPE_CIRCLE, SHAPE_DIAMOND, SHAPE_TRIANGLE };
enum {
  PLANET_GLOBE,
  PLANET_RINGED,
  PLANET_GEODESIC,
  PLANET_DOTS,
  PLANET_BANDS,
  PLANET_MOON,
  PLANET_COUNT,
  PLANET_RANDOM = PLANET_COUNT
};
enum { UNIT_KM, UNIT_STEPS };

typedef struct {
  int32_t start;
  uint16_t dur_min;
  uint8_t cal;
  uint8_t flags;
  char title[TITLE_LEN];
} Event;

typedef struct {
  uint8_t color;
  uint8_t shape;
  char name[CAL_NAME_LEN];
} Calendar;

typedef struct {
  uint8_t planet;
  uint8_t spin;
  uint8_t unit;
  uint8_t pad;
  uint32_t goal;
  int16_t rise;
  int16_t set;
} Settings;

typedef struct {
  Event events[MAX_EVENTS];
  Calendar cals[MAX_CALS];
  Settings settings;
  uint8_t n_events;
  uint8_t n_cals;
} Model;

extern Model g_model;

typedef struct {
  const uint8_t *d;
  uint16_t n;
  uint8_t h;
} Font;

void font_load(Font *f, uint32_t id);
void font_unload(Font *f);
int text_width(const Font *f, const char *s);
int text_lines(const Font *f, const char *s, int w, int max);
void text_draw(GContext *ctx, const Font *f, const char *s, GColor col, GRect box, GTextAlignment al, int lines,
               int pitch);

void store_load(void);
void store_apply_message(DictionaryIterator *it);

void planet_build(uint8_t type);
void planet_draw(GContext *ctx, GPoint c, int r, int32_t spin, bool night);

void face_init(void);
void face_deinit(void);
void face_draw(GContext *ctx, GRect bounds, time_t now, int32_t spin);

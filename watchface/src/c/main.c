#include "orbital.h"

static Window *s_window;
static Layer *s_layer;
static AppTimer *s_spin_timer;
static int32_t s_spin;
static int s_spin_frames;
static uint8_t s_planet = 0xFF;
static int s_yday = -1;
static bool s_tap;

static void ensure_planet(const struct tm *t) {
  uint8_t p = g_model.settings.planet;
  if (p >= PLANET_COUNT) p = ((uint32_t)(t->tm_year * 366 + t->tm_yday) * 2654435761u >> 16) % PLANET_COUNT;
  if (p != s_planet) {
    s_planet = p;
    planet_build(p);
  }
}

static void spin_step(void *unused) {
  if (--s_spin_frames > 0) {
    s_spin += TRIG_MAX_ANGLE / 10;
    s_spin_timer = app_timer_register(100, spin_step, NULL);
  } else {
    s_spin = 0;
    s_spin_timer = NULL;
  }
  layer_mark_dirty(s_layer);
}

static void on_tap(AccelAxisType axis, int32_t direction) {
  if (s_spin_timer) return;
  s_spin_frames = 11;
  spin_step(NULL);
}

static void sync_tap(void) {
  bool want = g_model.settings.spin;
  if (want == s_tap) return;
  if (want) accel_tap_service_subscribe(on_tap);
  else accel_tap_service_unsubscribe();
  s_tap = want;
}

static void on_tick(struct tm *t, TimeUnits changed) {
  if (t->tm_yday != s_yday) {
    s_yday = t->tm_yday;
    ensure_planet(t);
  }
  layer_mark_dirty(s_layer);
}

static void on_inbox(DictionaryIterator *it, void *ctx) {
  store_apply_message(it);
  time_t now = time(NULL);
  ensure_planet(localtime(&now));
  sync_tap();
  layer_mark_dirty(s_layer);
}

static void update_proc(Layer *layer, GContext *ctx) {
  face_draw(ctx, layer_get_bounds(layer), time(NULL), s_spin);
}

static void window_load(Window *w) {
  Layer *root = window_get_root_layer(w);
  s_layer = layer_create(layer_get_bounds(root));
  layer_set_update_proc(s_layer, update_proc);
  layer_add_child(root, s_layer);
}

static void window_unload(Window *w) { layer_destroy(s_layer); }

static void init(void) {
  store_load();
  face_init();
  time_t now = time(NULL);
  struct tm *t = localtime(&now);
  s_yday = t->tm_yday;
  ensure_planet(t);

  s_window = window_create();
  window_set_background_color(s_window, GColorBlack);
  window_set_window_handlers(s_window, (WindowHandlers){.load = window_load, .unload = window_unload});
  window_stack_push(s_window, false);

  app_message_register_inbox_received(on_inbox);
  app_message_open(1024, 0);
  tick_timer_service_subscribe(MINUTE_UNIT, on_tick);
  sync_tap();
}

static void deinit(void) {
  if (s_spin_timer) app_timer_cancel(s_spin_timer);
  app_message_deregister_callbacks();
  tick_timer_service_unsubscribe();
  if (s_tap) accel_tap_service_unsubscribe();
  window_destroy(s_window);
  face_deinit();
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}

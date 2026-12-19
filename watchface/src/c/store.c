#include "orbital.h"

enum { P_SETTINGS = 1, P_NCALS = 2, P_CALS = 3, P_NEV = 4, P_EV0 = 16 };

Model g_model;

static int32_t tuple_int(const Tuple *t) {
  bool s = t->type == TUPLE_INT;
  switch (t->length) {
    case 1: return s ? t->value->int8 : t->value->uint8;
    case 2: return s ? t->value->int16 : t->value->uint16;
    default: return t->value->int32;
  }
}

static void defaults(void) {
  g_model.settings = (Settings){
    .planet = PLANET_GLOBE, .spin = 0, .unit = UNIT_KM, .goal = 0, .rise = 6 * 60, .set = 18 * 60,
  };
}

#ifdef DEMO
static void demo_event(int day, int h, int m, int dur, uint8_t cal, uint8_t flags, const char *title) {
  time_t now = time(NULL);
  struct tm t = *localtime(&now);
  t.tm_mday += day;
  t.tm_hour = h;
  t.tm_min = m;
  t.tm_sec = 0;
  Event *e = &g_model.events[g_model.n_events++];
  e->start = mktime(&t);
  e->dur_min = dur;
  e->cal = cal;
  e->flags = flags;
  strncpy(e->title, title, TITLE_LEN - 1);
}

static void demo_seed(void) {
  g_model.n_cals = 3;
  g_model.cals[0] = (Calendar){0xF8, SHAPE_SQUARE, "WORK"};
  g_model.cals[1] = (Calendar){0xDF, SHAPE_CIRCLE, "PERSO"};
  g_model.cals[2] = (Calendar){0xDD, SHAPE_DIAMOND, "FAMILY"};
  g_model.n_events = 0;
  demo_event(0, 0, 0, 1440, 2, EVF_ALLDAY, "Christmas market");
  demo_event(0, 9, 30, 60, 0, 0, "Planning session in the big room");
  demo_event(0, 14, 0, 60, 0, EVF_TENTATIVE, "Budget review - draft v3");
  demo_event(0, 14, 0, 30, 1, 0, "Pick up parcel");
  demo_event(0, 16, 0, 30, 1, 0, "Caf\xc3\xa9"" break");
  demo_event(0, 18, 0, 60, 2, 0, "Water the plants");
  demo_event(1, 9, 0, 60, 1, 0, "Dentist");
  g_model.settings.planet = DEMO_PLANET;
  g_model.settings.rise = 6 * 60 + 5;
  g_model.settings.set = 17 * 60 + 40;
}
#endif

void store_load(void) {
  defaults();
  if (persist_exists(P_SETTINGS)) {
    persist_read_data(P_SETTINGS, &g_model.settings, sizeof(Settings));
  }
  g_model.n_cals = persist_exists(P_NCALS) ? persist_read_int(P_NCALS) : 0;
  if (g_model.n_cals > MAX_CALS) g_model.n_cals = 0;
  if (g_model.n_cals) persist_read_data(P_CALS, g_model.cals, sizeof(Calendar) * g_model.n_cals);
  uint8_t n = persist_exists(P_NEV) ? persist_read_int(P_NEV) : 0;
  if (n > MAX_EVENTS) n = 0;
  for (uint8_t i = 0; i < n; i++) persist_read_data(P_EV0 + i, &g_model.events[i], sizeof(Event));
  g_model.n_events = n;
#ifdef DEMO
  demo_seed();
#endif
}

static void decode_events(const uint8_t *d, uint16_t len) {
  uint8_t n = 0;
  uint16_t i = 0;
  while (i + 9 <= len && n < MAX_EVENTS) {
    Event e;
    e.start = (int32_t)((uint32_t)d[i] | (uint32_t)d[i + 1] << 8 | (uint32_t)d[i + 2] << 16 |
                        (uint32_t)d[i + 3] << 24);
    e.dur_min = d[i + 4] | d[i + 5] << 8;
    e.cal = d[i + 6];
    e.flags = d[i + 7];
    uint8_t tl = d[i + 8];
    i += 9;
    if (i + tl > len) break;
    uint8_t c = tl < TITLE_LEN - 1 ? tl : TITLE_LEN - 1;
    memset(e.title, 0, TITLE_LEN);
    memcpy(e.title, d + i, c);
    i += tl;
    if (n >= g_model.n_events || memcmp(&e, &g_model.events[n], sizeof(Event)) != 0) {
      g_model.events[n] = e;
      persist_write_data(P_EV0 + n, &e, sizeof(Event));
    }
    n++;
  }
  for (uint8_t k = n; k < g_model.n_events; k++) persist_delete(P_EV0 + k);
  if (n != g_model.n_events) persist_write_int(P_NEV, n);
  g_model.n_events = n;
}

static void decode_cals(const uint8_t *d, uint16_t len) {
  uint8_t n = 0;
  uint16_t i = 0;
  memset(g_model.cals, 0, sizeof(g_model.cals));
  while (i + 3 <= len && n < MAX_CALS) {
    Calendar *c = &g_model.cals[n];
    c->color = d[i];
    c->shape = d[i + 1] & 3;
    uint8_t nl = d[i + 2];
    i += 3;
    if (i + nl > len) break;
    memcpy(c->name, d + i, nl < CAL_NAME_LEN - 1 ? nl : CAL_NAME_LEN - 1);
    i += nl;
    n++;
  }
  g_model.n_cals = n;
  persist_write_int(P_NCALS, n);
  if (n) persist_write_data(P_CALS, g_model.cals, sizeof(Calendar) * n);
}

void store_apply_message(DictionaryIterator *it) {
  Tuple *t;
  if ((t = dict_find(it, MESSAGE_KEY_Cals))) decode_cals(t->value->data, t->length);
  if ((t = dict_find(it, MESSAGE_KEY_Events))) decode_events(t->value->data, t->length);
  Settings old = g_model.settings;
  Settings *s = &g_model.settings;
  if ((t = dict_find(it, MESSAGE_KEY_Planet))) s->planet = tuple_int(t) % (PLANET_COUNT + 1);
  if ((t = dict_find(it, MESSAGE_KEY_Spin))) s->spin = tuple_int(t) ? 1 : 0;
  if ((t = dict_find(it, MESSAGE_KEY_Unit))) s->unit = tuple_int(t) ? UNIT_STEPS : UNIT_KM;
  if ((t = dict_find(it, MESSAGE_KEY_Goal))) s->goal = tuple_int(t);
  if ((t = dict_find(it, MESSAGE_KEY_SunRise))) s->rise = tuple_int(t);
  if ((t = dict_find(it, MESSAGE_KEY_SunSet))) s->set = tuple_int(t);
  if (memcmp(&old, s, sizeof(Settings)) != 0) persist_write_data(P_SETTINGS, s, sizeof(Settings));
}

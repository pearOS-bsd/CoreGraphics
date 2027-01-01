/* CGEvent and CGEventSource: the data model (create, copy, type, flags, location, timestamp, fields, unicode string).
 * Nothing here talks to a window server: posting, taps and the HID state queries are not implemented (the state queries
 * answer "nothing pressed").  PARTIAL: Apple fills many private fields of a fresh event (process, user, mouse location,
 * keyboard layout characters, ...) and ours does not; section "events" of the differential test shows each one.
 * BSD-2-Clause. */
#include "pcg_obj.h"

#define PCG_NFIELDS 256
struct pcg_event_source {
    PCG_OBJ_HEAD
    int state;                 /* -1 private, 0 combined session, 1 HID system */
    uint32_t kbtype;
    pcg_float pixels_per_line;
    int64_t userdata;
    double suppress_interval;
    uint32_t filter_mask[3];   /* per suppression state */
};
struct pcg_event {
    PCG_OBJ_HEAD
    uint32_t type;
    uint64_t flags, timestamp;
    pcg_point loc;
    int64_t i[PCG_NFIELDS];
    double d[PCG_NFIELDS];
    uint16_t ulen; uint16_t ustr[20];
    pcg_event_source_ref src;
    int src_state; uint32_t src_kbtype;
};

enum { F_BUTTON = 3, F_KEYCODE = 9, F_KBTYPE = 10, F_DELTA1 = 11, F_DELTA2 = 12, F_DELTA3 = 13, F_FIXED1 = 93, F_FIXED2 = 94, F_FIXED3 = 95,
       F_POINT1 = 96, F_POINT2 = 97, F_POINT3 = 98, F_CONTINUOUS = 88 };

static void src_fin(void *o) { (void)o; }
static void ev_fin(void *o) { struct pcg_event *e = o; pcg_obj_release(e->src); }
static void src_init(void) { pcg_obj_class(PCG_CLS_EVENTSOURCE, "CGEventSource", src_fin, NULL); }
static void ev_init(void) { pcg_obj_class(PCG_CLS_EVENT, "CGEvent", ev_fin, NULL); }

/* ---- CGEventSource ---- */
PCG_EXPORT unsigned long PCG(CGEventSourceGetTypeID)(void) { PCG_CALL(); src_init(); return pcg_obj_typeid(PCG_CLS_EVENTSOURCE); }
PCG_EXPORT pcg_event_source_ref PCG(CGEventSourceCreate)(int32_t state) {
    PCG_CALL();
    if (state < -1 || state > 1) return NULL;
    src_init();
    struct pcg_event_source *s = pcg_obj_new(PCG_CLS_EVENTSOURCE, sizeof *s);
    if (!s) return NULL;
    s->state = state; s->pixels_per_line = 10; s->suppress_interval = 0.25;
    /* a private source gets a state ID of its own */
    static int32_t private_ids = 2;
    if (state == -1) s->state = __atomic_add_fetch(&private_ids, 1, __ATOMIC_RELAXED);
    return s;
}
PCG_EXPORT int32_t PCG(CGEventSourceGetSourceStateID)(pcg_event_source_ref s) { PCG_CALL(); return s ? s->state : 0; }
PCG_EXPORT uint32_t PCG(CGEventSourceGetKeyboardType)(pcg_event_source_ref s) { PCG_CALL(); return s ? s->kbtype : 0; }
PCG_EXPORT void PCG(CGEventSourceSetKeyboardType)(pcg_event_source_ref s, uint32_t t) { PCG_CALL(); if (s) s->kbtype = t; }
PCG_EXPORT pcg_float PCG(CGEventSourceGetPixelsPerLine)(pcg_event_source_ref s) { PCG_CALL(); if (!s) return 10; return s ? s->pixels_per_line : 0; }
PCG_EXPORT void PCG(CGEventSourceSetPixelsPerLine)(pcg_event_source_ref s, pcg_float v) { PCG_CALL(); if (s) s->pixels_per_line = v; }
PCG_EXPORT int64_t PCG(CGEventSourceGetUserData)(pcg_event_source_ref s) { PCG_CALL(); return s ? s->userdata : 0; }
PCG_EXPORT void PCG(CGEventSourceSetUserData)(pcg_event_source_ref s, int64_t v) { PCG_CALL(); if (s) s->userdata = v; }
PCG_EXPORT double PCG(CGEventSourceGetLocalEventsSuppressionInterval)(pcg_event_source_ref s) { PCG_CALL(); if (!s) return 0.25; return s ? s->suppress_interval : 0; }
PCG_EXPORT void PCG(CGEventSourceSetLocalEventsSuppressionInterval)(pcg_event_source_ref s, double v) { PCG_CALL(); if (s) s->suppress_interval = v; }
PCG_EXPORT uint32_t PCG(CGEventSourceGetLocalEventsFilterDuringSuppressionState)(pcg_event_source_ref s, uint32_t state) { PCG_CALL(); return s && state < 3 ? s->filter_mask[state] : 0; }
PCG_EXPORT void PCG(CGEventSourceSetLocalEventsFilterDuringSuppressionState)(pcg_event_source_ref s, uint32_t filter, uint32_t state) { PCG_CALL(); if (s && state < 3) s->filter_mask[state] = filter; }
/* HID state: there is no HID device layer here; nothing is down, no event has happened */
PCG_EXPORT bool PCG(CGEventSourceButtonState)(int32_t state, uint32_t button) { PCG_CALL(); (void)state; (void)button; return false; }
PCG_EXPORT bool PCG(CGEventSourceKeyState)(int32_t state, uint16_t key) { PCG_CALL(); (void)state; (void)key; return false; }
PCG_EXPORT uint64_t PCG(CGEventSourceFlagsState)(int32_t state) { PCG_CALL(); (void)state; return 0; }
PCG_EXPORT double PCG(CGEventSourceSecondsSinceLastEventType)(int32_t state, uint32_t type) { PCG_CALL(); (void)state; (void)type; return 0; }
PCG_EXPORT uint32_t PCG(CGEventSourceCounterForEventType)(int32_t state, uint32_t type) { PCG_CALL(); (void)state; (void)type; return 0; }

/* ---- CGEvent ---- */
PCG_EXPORT unsigned long PCG(CGEventGetTypeID)(void) { PCG_CALL(); ev_init(); return pcg_obj_typeid(PCG_CLS_EVENT); }
static struct pcg_event *ev_new(pcg_event_source_ref src, uint32_t type) {
    ev_init();
    struct pcg_event *e = pcg_obj_new(PCG_CLS_EVENT, sizeof *e);
    if (!e) return NULL;
    e->type = type; /* Apple: a created event has timestamp 0, the window server sets it on posting */
    if (src) { e->src = pcg_obj_retain(src); e->i[F_KBTYPE] = src->kbtype; }
    return e;
}
static void setint(struct pcg_event *e, int f, int64_t v) { e->i[f] = v; e->d[f] = (double)v; }
PCG_EXPORT pcg_event_ref PCG(CGEventCreate)(pcg_event_source_ref src) { PCG_CALL(); return ev_new(src, 0); }
PCG_EXPORT pcg_event_ref PCG(CGEventCreateMouseEvent)(pcg_event_source_ref src, uint32_t type, pcg_point pos, uint32_t button) {
    PCG_CALL();
    bool ok = (type >= 1 && type <= 7) || (type >= 25 && type <= 27);
    if (!ok) return NULL;
    struct pcg_event *e = ev_new(src, type);
    if (!e) return NULL;
    e->loc = pos;
    setint(e, F_BUTTON, button);
    return e;
}
PCG_EXPORT pcg_event_ref PCG(CGEventCreateKeyboardEvent)(pcg_event_source_ref src, uint16_t key, bool down) {
    PCG_CALL();
    struct pcg_event *e = ev_new(src, down ? 10 : 11);
    if (!e) return NULL;
    setint(e, F_KEYCODE, key);
    return e;
}
/* units: 0 pixel, 1 line */
PCG_EXPORT pcg_event_ref PCG(CGEventCreateScrollWheelEvent2)(pcg_event_source_ref src, uint32_t units, uint32_t count, int32_t w1, int32_t w2, int32_t w3) {
    PCG_CALL();
    if (count < 1 || count > 3 || units > 1) return NULL;
    struct pcg_event *e = ev_new(src, 22);
    if (!e) return NULL;
    int32_t w[3] = {w1, w2, w3};
    pcg_float ppl = src ? src->pixels_per_line : 10;
    for (uint32_t k = 0; k < count; k++) {
        if (units == 1) { setint(e, F_DELTA1 + (int)k, w[k]); e->d[F_FIXED1 + k] = w[k]; setint(e, F_POINT1 + (int)k, (int64_t)(w[k] * ppl)); }
        else { setint(e, F_POINT1 + (int)k, w[k]); e->d[F_FIXED1 + k] = w[k] / ppl; setint(e, F_DELTA1 + (int)k, (int64_t)(w[k] / ppl)); }
    }
    if (units == 0) e->i[F_CONTINUOUS] = 1;
    return e;
}
PCG_EXPORT pcg_event_ref PCG(CGEventCreateCopy)(pcg_event_ref e) {
    PCG_CALL();
    if (!e) return NULL;
    struct pcg_event *c = ev_new(NULL, 0);
    if (!c) return NULL;
    uint8_t keep[sizeof(c->base)]; memcpy(keep, &c->base, sizeof keep);
    memcpy((char *)c + sizeof(c->base), (char *)e + sizeof(e->base), sizeof *e - sizeof(e->base));
    memcpy(&c->base, keep, sizeof keep);
    c->src = pcg_obj_retain(e->src);
    return c;
}
PCG_EXPORT pcg_event_source_ref PCG(CGEventCreateSourceFromEvent)(pcg_event_ref e) {
    PCG_CALL();
    if (!e) return NULL;
    pcg_event_source_ref s = PCG(CGEventSourceCreate)(e->src ? e->src->state : 0);
    if (s && e->src) { s->kbtype = e->src->kbtype; s->userdata = e->src->userdata; s->pixels_per_line = e->src->pixels_per_line; }
    return s;
}
PCG_EXPORT void PCG(CGEventSetSource)(pcg_event_ref e, pcg_event_source_ref s) {
    PCG_CALL();
    if (!e) return;
    pcg_obj_retain(s); pcg_obj_release(e->src); e->src = s;
}
PCG_EXPORT uint32_t PCG(CGEventGetType)(pcg_event_ref e) { PCG_CALL(); return e ? e->type : 0; }
PCG_EXPORT void PCG(CGEventSetType)(pcg_event_ref e, uint32_t t) { PCG_CALL(); if (e) e->type = t; }
PCG_EXPORT uint64_t PCG(CGEventGetTimestamp)(pcg_event_ref e) { PCG_CALL(); return e ? e->timestamp : 0; }
PCG_EXPORT void PCG(CGEventSetTimestamp)(pcg_event_ref e, uint64_t t) { PCG_CALL(); if (e) e->timestamp = t; }
PCG_EXPORT pcg_point PCG(CGEventGetLocation)(pcg_event_ref e) { PCG_CALL(); return e ? e->loc : (pcg_point){0, 0}; }
PCG_EXPORT void PCG(CGEventSetLocation)(pcg_event_ref e, pcg_point p) { PCG_CALL(); if (e) e->loc = p; }
PCG_EXPORT uint64_t PCG(CGEventGetFlags)(pcg_event_ref e) { PCG_CALL(); return e ? e->flags : 0; }
PCG_EXPORT void PCG(CGEventSetFlags)(pcg_event_ref e, uint64_t f) { PCG_CALL(); if (e) e->flags = f; }
PCG_EXPORT int64_t PCG(CGEventGetIntegerValueField)(pcg_event_ref e, uint32_t f) { PCG_CALL(); return e && f < PCG_NFIELDS ? e->i[f] : 0; }
PCG_EXPORT void PCG(CGEventSetIntegerValueField)(pcg_event_ref e, uint32_t f, int64_t v) { PCG_CALL(); if (e && f < PCG_NFIELDS) setint(e, (int)f, v); }
PCG_EXPORT double PCG(CGEventGetDoubleValueField)(pcg_event_ref e, uint32_t f) { PCG_CALL(); return e && f < PCG_NFIELDS ? e->d[f] : 0; }
PCG_EXPORT void PCG(CGEventSetDoubleValueField)(pcg_event_ref e, uint32_t f, double v) { PCG_CALL(); if (e && f < PCG_NFIELDS) { e->d[f] = v; e->i[f] = (int64_t)v; } }
PCG_EXPORT void PCG(CGEventKeyboardSetUnicodeString)(pcg_event_ref e, unsigned long n, const uint16_t *s) {
    PCG_CALL();
    if (!e) return;
    if (n > 20) n = 20;
    for (unsigned long k = 0; k < n; k++) e->ustr[k] = s ? s[k] : 0;
    e->ulen = (uint16_t)n;
}
PCG_EXPORT void PCG(CGEventKeyboardGetUnicodeString)(pcg_event_ref e, unsigned long max, unsigned long *actual, uint16_t *s) {
    PCG_CALL();
    unsigned long n = e ? e->ulen : 0;
    if (actual) *actual = n;
    if (!s || !e) return;
    for (unsigned long k = 0; k < n && k < max; k++) s[k] = e->ustr[k];
}

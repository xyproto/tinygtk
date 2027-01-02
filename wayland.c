#define _GNU_SOURCE
#include "cursor-shape-v1-protocol.h"
#include "internal.h"
#include "xdg-decoration-unstable-v1-protocol.h"
#include "xdg-shell-protocol.h"
#include <errno.h>
#include <fcntl.h>
#include <gio/gunixinputstream.h>
#include <glib-unix.h>
#include <linux/input-event-codes.h>
#include <sys/mman.h>
#include <unistd.h>
#include <wayland-client.h>
#include <xkbcommon/xkbcommon-compose.h>
#include <xkbcommon/xkbcommon.h>

typedef struct Output {
  struct wl_output *o;
  int scale, w, h;
  struct Output *next;
} Output;
typedef struct {
  struct wl_data_offer *o;
  gboolean uri, text;
  char *textmime;
} Offer;

static struct {
  struct wl_display *dpy;
  struct wl_compositor *comp;
  struct wl_shm *shm;
  struct wl_seat *seat;
  struct wl_keyboard *kbd;
  struct wl_pointer *ptr;
  struct wl_touch *touch;
  struct wl_data_device_manager *ddm;
  struct wl_data_device *dd;
  struct xdg_wm_base *wm;
  struct zxdg_decoration_manager_v1 *decos;
  struct wp_cursor_shape_manager_v1 *shapes;
  struct wp_cursor_shape_device_v1 *shape;
  Output *outs;
  struct xkb_context *xctx;
  struct xkb_keymap *map;
  struct xkb_state *st;
  struct xkb_compose_table *ct;
  struct xkb_compose_state *cs;
  Win *kwin, *pwin, *twin, *dwin;
  double px, py, ax, ay, tx, ty, dx, dy;
  gboolean disc;
  guint32 enter, serial;
  int rate, delay, touch_id;
  guint buttons;
  guint32 repkey;
  guint rep;
  const char *cursor;
  Offer *sel, *drag, *fresh;
  char *mytext;
  GSList *myfiles, *dragfiles;
  struct wl_data_source *src;
  gboolean tried, polling;
} W = {.rate = 25, .delay = 500, .touch_id = -1};

Win *tg_wins;

static Win *win_of(struct wl_surface *s) {
  Win *w = s ? wl_surface_get_user_data(s) : NULL;
  for (Win *i = tg_wins; i; i = i->next)
    if (i == w)
      return w;
  return NULL;
}

static void nop() {}

typedef struct {
  GSource base;
  gpointer tag;
  gboolean reading;
} Src;

static gboolean src_prepare(GSource *s, int *timeout) {
  *timeout = -1;
  Src *x = (Src *)s;
  if (x->reading)
    return FALSE;
  if (wl_display_prepare_read(W.dpy) != 0)
    return TRUE;
  x->reading = TRUE;
  wl_display_flush(W.dpy);
  return FALSE;
}

static gboolean src_check(GSource *s) {
  Src *x = (Src *)s;
  if (!x->reading)
    return TRUE;
  x->reading = FALSE;
  GIOCondition c = g_source_query_unix_fd(s, x->tag);
  if (c & G_IO_IN)
    wl_display_read_events(W.dpy);
  else
    wl_display_cancel_read(W.dpy);
  return c != 0;
}

static gboolean src_dispatch(GSource *s, GSourceFunc f, gpointer d) {
  (void)s, (void)f, (void)d;
  if (wl_display_dispatch_pending(W.dpy) < 0 || wl_display_get_error(W.dpy)) {
    g_printerr("The connection to the display was lost.\n");
    _exit(1);
  }
  return G_SOURCE_CONTINUE;
}

static void src_finalize(GSource *s) {
  if (((Src *)s)->reading)
    wl_display_cancel_read(W.dpy);
}

static GSourceFuncs src_funcs = {src_prepare,  src_check, src_dispatch,
                                 src_finalize, NULL,      NULL};

static void buf_free(Win *w) {
  for (int i = 0; i < 2; i++) {
    Buf *b = &w->bufs[i];
    g_clear_pointer(&b->cs, cairo_surface_destroy);
    g_clear_pointer(&b->buf, wl_buffer_destroy);
    g_clear_pointer(&b->miss, cairo_region_destroy);
    if (b->data)
      munmap(b->data, b->size);
    *b = (Buf){0};
  }
  w->bw = w->bh = 0;
}

static void render(Win *w);

static void buf_release(void *d, struct wl_buffer *b) {
  Win *w = d;
  for (int i = 0; i < 2; i++)
    if (w->bufs[i].buf == b)
      w->bufs[i].busy = FALSE;
  if (w->damage || w->need_layout)
    wl_queue(w);
}
static const struct wl_buffer_listener buf_l = {buf_release};

static gboolean buf_make(Win *w, Buf *b, int bw, int bh) {
  int stride = bw * 4, fd = memfd_create("tinygtk", MFD_CLOEXEC);
  b->size = (size_t)stride * (size_t)bh;
  if (fd < 0)
    return FALSE;
  if (ftruncate(fd, (off_t)b->size) < 0 ||
      (b->data = mmap(NULL, b->size, PROT_READ | PROT_WRITE, MAP_SHARED, fd,
                      0)) == MAP_FAILED) {
    b->data = NULL;
    close(fd);
    return FALSE;
  }
  struct wl_shm_pool *p = wl_shm_create_pool(W.shm, fd, (int32_t)b->size);
  b->buf =
      wl_shm_pool_create_buffer(p, 0, bw, bh, stride, WL_SHM_FORMAT_ARGB8888);
  wl_shm_pool_destroy(p);
  close(fd);
  wl_buffer_add_listener(b->buf, &buf_l, w);
  b->cs = cairo_image_surface_create_for_data(b->data, CAIRO_FORMAT_ARGB32, bw,
                                              bh, stride);
  return TRUE;
}

static void clip_region(cairo_t *cr, cairo_region_t *r) {
  for (int i = 0; i < cairo_region_num_rectangles(r); i++) {
    cairo_rectangle_int_t q;
    cairo_region_get_rectangle(r, i, &q);
    cairo_rectangle(cr, q.x, q.y, q.width, q.height);
  }
  cairo_clip(cr);
}

static Buf *buf_next(Win *w, int s) {
  Buf *b = &w->bufs[w->buf];
  if (!b->busy)
    return b;
  Buf *n = &w->bufs[!w->buf];
  if (n->busy)
    return NULL;
  if (!n->buf) {
    if (!buf_make(w, n, w->bw, w->bh))
      return NULL;
    n->miss = cairo_region_create_rectangle(
        &(cairo_rectangle_int_t){0, 0, w->ww, w->wh});
  }
  if (n->miss) {
    cairo_t *cr = cairo_create(n->cs);
    cairo_scale(cr, s, s);
    clip_region(cr, n->miss);
    cairo_identity_matrix(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE);
    cairo_set_source_surface(cr, b->cs, 0, 0);
    cairo_paint(cr);
    cairo_destroy(cr);
    g_clear_pointer(&n->miss, cairo_region_destroy);
  }
  w->buf = !w->buf;
  return n;
}

static void frame_done(void *d, struct wl_callback *cb, uint32_t t) {
  Win *w = d;
  (void)t;
  wl_callback_destroy(cb);
  w->frame = NULL;
  if (w->damage || w->need_layout)
    render(w);
}
static const struct wl_callback_listener frame_l = {frame_done};

static void render(Win *w) {
  if (!w->configured || w->frame || w->ww <= 0 || w->wh <= 0)
    return;
  if (w->need_layout)
    in_configure(w, w->ww, w->wh);
  int s = MAX(1, w->scale), bw = w->ww * s, bh = w->wh * s;
  if (w->bw != bw || w->bh != bh) {
    buf_free(w);
    w->buf = 0;
    if (!buf_make(w, &w->bufs[0], bw, bh))
      return;
    w->bw = bw;
    w->bh = bh;
    g_clear_pointer(&w->damage, cairo_region_destroy);
    w->damage = cairo_region_create_rectangle(
        &(cairo_rectangle_int_t){0, 0, w->ww, w->wh});
  }
  Buf *b = w->damage ? buf_next(w, s) : NULL;
  if (!b)
    return;
  cairo_region_t *dmg = w->damage;
  w->damage = NULL;
  cairo_region_intersect_rectangle(
      dmg, &(cairo_rectangle_int_t){0, 0, w->ww, w->wh});
  int n = cairo_region_num_rectangles(dmg);
  if (n > 0) {
    cairo_t *cr = cairo_create(b->cs);
    cairo_scale(cr, s, s);
    for (int i = 0; i < n; i++) {
      cairo_rectangle_int_t r;
      cairo_region_get_rectangle(dmg, i, &r);
      wl_surface_damage_buffer(w->surf, r.x * s, r.y * s, r.width * s,
                               r.height * s);
    }
    clip_region(cr, dmg);
    in_render(w, cr);
    cairo_destroy(cr);
    cairo_surface_flush(b->cs);
    wl_surface_set_buffer_scale(w->surf, s);
    wl_surface_attach(w->surf, b->buf, 0, 0);
    w->frame = wl_surface_frame(w->surf);
    wl_callback_add_listener(w->frame, &frame_l, w);
    b->busy = TRUE;
    Buf *o = &w->bufs[!w->buf];
    if (o->buf && o->miss)
      cairo_region_union(o->miss, dmg);
    else if (o->buf)
      o->miss = cairo_region_reference(dmg);
    wl_surface_commit(w->surf);
  }
  if (w->surface)
    g_signal_emit_by_name(w->surface, "after-paint");
  cairo_region_destroy(dmg);
}

static gboolean idle_render(gpointer d) {
  Win *w = d;
  w->idle = 0;
  render(w);
  return G_SOURCE_REMOVE;
}

void wl_queue(Win *w) {
  if (w->surf && w->configured && !w->idle && !w->frame)
    w->idle = g_idle_add_full(G_PRIORITY_HIGH_IDLE + 20, idle_render, w, NULL);
}

static void s_enter(void *d, struct wl_surface *s, struct wl_output *o) {
  Win *w = d;
  (void)s;
  for (Output *i = W.outs; i; i = i->next)
    if (i->o == o && i->scale != w->scale) {
      w->scale = i->scale;
      w->need_layout = TRUE;
      wl_queue(w);
      if (w->surface)
        g_object_notify(G_OBJECT(w->surface), "scale");
    }
}
static const struct wl_surface_listener s_l = {
    .enter = s_enter,
    .leave = (void *)nop,
    .preferred_buffer_scale = (void *)nop,
    .preferred_buffer_transform = (void *)nop};

static void xs_configure(void *d, struct xdg_surface *xs, uint32_t serial) {
  Win *w = d;
  xdg_surface_ack_configure(xs, serial);
  if (w->top) {
    int nw = w->cw, nh = w->ch;
    if (nw <= 0 || nh <= 0) {
      int a = 0, b = 0;
      if (w->configured)
        a = w->ww, b = w->wh;
      else
        in_natural(w, &a, &b);
      nw = nw > 0 ? nw : a;
      nh = nh > 0 ? nh : b;
    }
    if (nw != w->ww || nh != w->wh || !w->configured) {
      w->ww = nw;
      w->wh = nh;
      w->need_layout = TRUE;
    }
  }
  gboolean first = !w->configured;
  w->configured = TRUE;
  xdg_surface_set_window_geometry(xs, 0, 0, w->ww, w->wh);
  if (first || w->need_layout)
    render(w);
  else
    wl_surface_commit(w->surf);
}
static const struct xdg_surface_listener xs_l = {xs_configure};

static void top_configure(void *d, struct xdg_toplevel *t, int32_t cw,
                          int32_t ch, struct wl_array *states) {
  Win *w = d;
  (void)t;
  w->cw = cw;
  w->ch = ch;
  gboolean act = FALSE;
  w->maximized = FALSE;
  uint32_t *s;
  wl_array_for_each(s, states) {
    act |= *s == XDG_TOPLEVEL_STATE_ACTIVATED;
    w->maximized |= *s == XDG_TOPLEVEL_STATE_MAXIMIZED ||
                    *s == XDG_TOPLEVEL_STATE_FULLSCREEN;
  }
  if (act != w->active)
    in_active(w, act);
}

static void top_close(void *d, struct xdg_toplevel *t) {
  (void)t;
  in_close(d);
}
static const struct xdg_toplevel_listener top_l = {top_configure, top_close,
                                                   (void *)nop, (void *)nop};

static void pop_configure(void *d, struct xdg_popup *p, int32_t x, int32_t y,
                          int32_t w, int32_t h) {
  Win *win = d;
  (void)p, (void)x, (void)y;
  if (w > 0 && h > 0 && (win->ww != w || win->wh != h)) {
    win->ww = w;
    win->wh = h;
    win->need_layout = TRUE;
  }
}

static void pop_done(void *d, struct xdg_popup *p) {
  (void)p;
  in_close(d);
}
static const struct xdg_popup_listener pop_l = {pop_configure, pop_done,
                                                (void *)nop};

static void ping(void *d, struct xdg_wm_base *wm, uint32_t serial) {
  (void)d;
  xdg_wm_base_pong(wm, serial);
}
static const struct xdg_wm_base_listener wm_l = {ping};

static void set_cursor(void) {
  if (!W.shape || !W.ptr)
    return;
  const char *c = W.cursor ? W.cursor : "default";
  uint32_t s =
      !strcmp(c, "text")         ? WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_TEXT
      : !strcmp(c, "col-resize") ? WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_COL_RESIZE
      : !strcmp(c, "row-resize") ? WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_ROW_RESIZE
      : !strcmp(c, "pointer")    ? WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_POINTER
                                 : WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_DEFAULT;
  wp_cursor_shape_device_v1_set_shape(W.shape, W.enter, s);
}

void wl_cursor(const char *kind) {
  if (g_strcmp0(kind, W.cursor)) {
    W.cursor = kind;
    set_cursor();
  }
}

static const struct {
  const char *n;
  guint b;
} modnames[] = {{XKB_MOD_NAME_SHIFT, GDK_SHIFT_MASK},
                {XKB_MOD_NAME_CTRL, GDK_CONTROL_MASK},
                {XKB_MOD_NAME_ALT, GDK_ALT_MASK},
                {XKB_MOD_NAME_LOGO, GDK_SUPER_MASK}};

static guint mods(void) {
  guint m = 0;
  if (!W.st)
    return 0;
  for (size_t i = 0; i < G_N_ELEMENTS(modnames); i++)
    if (xkb_state_mod_name_is_active(W.st, modnames[i].n,
                                     XKB_STATE_MODS_EFFECTIVE) > 0)
      m |= modnames[i].b;
  return m;
}

static void event(int type, double x, double y) {
  tg_event = (GdkEvent){
      .type = type, .x = x, .y = y, .state = mods() | W.buttons << 8};
}

static void p_enter(void *d, struct wl_pointer *p, uint32_t serial,
                    struct wl_surface *s, wl_fixed_t x, wl_fixed_t y) {
  (void)d, (void)p;
  W.enter = serial;
  W.pwin = win_of(s);
  W.px = wl_fixed_to_double(x);
  W.py = wl_fixed_to_double(y);
  W.cursor = NULL;
  W.buttons = 0;
  set_cursor();
  event(GDK_MOTION_NOTIFY, W.px, W.py);
  if (W.pwin)
    in_enter(W.pwin, W.px, W.py);
}

static void p_leave(void *d, struct wl_pointer *p, uint32_t serial,
                    struct wl_surface *s) {
  (void)d, (void)p, (void)serial, (void)s;
  Win *w = W.pwin;
  W.pwin = NULL;
  if (w)
    in_leave(w);
}

static void p_motion(void *d, struct wl_pointer *p, uint32_t t, wl_fixed_t x,
                     wl_fixed_t y) {
  (void)d, (void)p, (void)t;
  W.px = wl_fixed_to_double(x);
  W.py = wl_fixed_to_double(y);
  event(GDK_MOTION_NOTIFY, W.px, W.py);
  if (W.pwin)
    in_motion(W.pwin, W.px, W.py);
}

static void p_button(void *d, struct wl_pointer *p, uint32_t serial, uint32_t t,
                     uint32_t b, uint32_t st) {
  (void)d, (void)p;
  W.serial = serial;
  int n = b == BTN_LEFT     ? 1
          : b == BTN_MIDDLE ? 2
          : b == BTN_RIGHT  ? 3
          : b == BTN_SIDE   ? 8
          : b == BTN_EXTRA  ? 9
                            : (int)(b - BTN_MOUSE) + 5;
  event(st ? GDK_BUTTON_PRESS : GDK_BUTTON_RELEASE, W.px, W.py);
  if (n <= 5)
    W.buttons = st ? W.buttons | 1u << (n - 1) : W.buttons & ~(1u << (n - 1));
  if (W.pwin)
    in_button(W.pwin, W.px, W.py, n, st, t, mods());
}

static void scroll(void) {
  event(GDK_SCROLL, W.px, W.py);
  tg_event.disc = W.disc;
  tg_event.dx = W.ax, tg_event.dy = W.ay;
  in_scroll(W.pwin, W.px, W.py, W.ax, W.ay);
}

static void p_axis(void *d, struct wl_pointer *p, uint32_t t, uint32_t axis,
                   wl_fixed_t v) {
  (void)d, (void)p, (void)t;
  double a = wl_fixed_to_double(v) * (W.disc ? 0 : 1);
  if (axis)
    W.ax += a;
  else
    W.ay += a;
  if (wl_pointer_get_version(p) < 5 && W.pwin) {
    scroll();
    W.ax = W.ay = 0;
  }
}

static void p_discrete(void *d, struct wl_pointer *p, uint32_t axis,
                       int32_t n) {
  (void)d, (void)p;
  W.disc = TRUE;
  if (axis)
    W.ax = n * 48;
  else
    W.ay = n * 48;
}

static void p_v120(void *d, struct wl_pointer *p, uint32_t axis, int32_t n) {
  (void)d, (void)p;
  W.disc = TRUE;
  if (axis)
    W.ax = n * 48 / 120.0;
  else
    W.ay = n * 48 / 120.0;
}

static void p_frame(void *d, struct wl_pointer *p) {
  (void)d, (void)p;
  if ((W.ax || W.ay) && W.pwin)
    scroll();
  W.ax = W.ay = 0;
  W.disc = FALSE;
}
static const struct wl_pointer_listener p_l = {.enter = p_enter,
                                               .leave = p_leave,
                                               .motion = p_motion,
                                               .button = p_button,
                                               .axis = p_axis,
                                               .frame = p_frame,
                                               .axis_source = (void *)nop,
                                               .axis_stop = (void *)nop,
                                               .axis_discrete = p_discrete,
                                               .axis_value120 = p_v120,
                                               .axis_relative_direction =
                                                   (void *)nop};

static void t_down(void *d, struct wl_touch *t, uint32_t serial, uint32_t time,
                   struct wl_surface *s, int32_t id, wl_fixed_t x,
                   wl_fixed_t y) {
  (void)d, (void)t;
  if (W.touch_id >= 0)
    return;
  W.touch_id = id;
  W.serial = serial;
  W.twin = win_of(s);
  W.tx = wl_fixed_to_double(x);
  W.ty = wl_fixed_to_double(y);
  event(GDK_MOTION_NOTIFY, W.tx, W.ty);
  if (W.twin) {
    in_motion(W.twin, W.tx, W.ty);
    tg_event.type = GDK_BUTTON_PRESS;
    in_button(W.twin, W.tx, W.ty, 1, TRUE, time, mods());
  }
}

static void t_up(void *d, struct wl_touch *t, uint32_t serial, uint32_t time,
                 int32_t id) {
  (void)d, (void)t, (void)serial;
  if (id != W.touch_id)
    return;
  W.touch_id = -1;
  Win *w = W.twin;
  event(GDK_BUTTON_RELEASE, W.tx, W.ty);
  tg_event.state |= GDK_BUTTON1_MASK;
  if (w)
    in_button(w, W.tx, W.ty, 1, FALSE, time, mods());
  if (W.twin)
    in_leave(W.twin);
  W.twin = NULL;
}

static void t_motion(void *d, struct wl_touch *t, uint32_t time, int32_t id,
                     wl_fixed_t x, wl_fixed_t y) {
  (void)d, (void)t, (void)time;
  if (id != W.touch_id || !W.twin)
    return;
  W.tx = wl_fixed_to_double(x);
  W.ty = wl_fixed_to_double(y);
  event(GDK_MOTION_NOTIFY, W.tx, W.ty);
  tg_event.state |= GDK_BUTTON1_MASK;
  in_motion(W.twin, W.tx, W.ty);
}

static void t_cancel(void *d, struct wl_touch *t) {
  (void)d, (void)t;
  W.touch_id = -1;
  if (W.twin)
    in_leave(W.twin);
  W.twin = NULL;
}
static const struct wl_touch_listener t_l = {
    t_down, t_up, t_motion, (void *)nop, t_cancel, (void *)nop, (void *)nop};

static void k_map(void *d, struct wl_keyboard *k, uint32_t f, int fd,
                  uint32_t size) {
  (void)d, (void)k, (void)f;
  char *m = mmap(NULL, size, PROT_READ, MAP_PRIVATE, fd, 0);
  close(fd);
  if (m == MAP_FAILED)
    return;
  struct xkb_keymap *map = xkb_keymap_new_from_buffer(
      W.xctx, m, strnlen(m, size), XKB_KEYMAP_FORMAT_TEXT_V1, 0);
  munmap(m, size);
  if (!map)
    return;
  xkb_state_unref(W.st);
  xkb_keymap_unref(W.map);
  W.map = map;
  W.st = xkb_state_new(map);
}

static void rep_stop(void) {
  g_clear_handle_id(&W.rep, g_source_remove);
  W.repkey = 0;
}

static void send_key(guint32 code, gboolean first) {
  xkb_keysym_t sym = xkb_state_key_get_one_sym(W.st, code);
  char buf[64] = "";
  if (first && W.cs &&
      xkb_compose_state_feed(W.cs, sym) == XKB_COMPOSE_FEED_ACCEPTED) {
    enum xkb_compose_status st = xkb_compose_state_get_status(W.cs);
    if (st == XKB_COMPOSE_COMPOSING)
      return;
    if (st == XKB_COMPOSE_CANCELLED) {
      xkb_compose_state_reset(W.cs);
      return;
    }
    if (st == XKB_COMPOSE_COMPOSED) {
      sym = xkb_compose_state_get_one_sym(W.cs);
      xkb_compose_state_get_utf8(W.cs, buf, sizeof buf);
      xkb_compose_state_reset(W.cs);
    }
  }
  if (!*buf)
    xkb_state_key_get_utf8(W.st, code, buf, sizeof buf);
  if ((guchar)buf[0] < 32 || buf[0] == 127)
    buf[0] = 0;
  event(GDK_KEY_PRESS, 0, 0);
  tg_event.key = sym;
  for (size_t i = 0; i < G_N_ELEMENTS(modnames); i++)
    if (xkb_state_mod_index_is_consumed(
            W.st, code, xkb_keymap_mod_get_index(W.map, modnames[i].n)) > 0)
      tg_event.consumed |= modnames[i].b;
  if (W.kwin)
    in_key(W.kwin, sym, mods(), buf);
}

static gboolean rep_tick(gpointer d) {
  gboolean first = GPOINTER_TO_INT(d);
  if (!W.repkey || !W.kwin) {
    W.rep = 0;
    return G_SOURCE_REMOVE;
  }
  if (first)
    W.rep = g_timeout_add((guint)MAX(1, 1000 / W.rate), rep_tick, NULL);
  send_key(W.repkey, FALSE);
  return first ? G_SOURCE_REMOVE : G_SOURCE_CONTINUE;
}

static void k_enter(void *d, struct wl_keyboard *k, uint32_t serial,
                    struct wl_surface *s, struct wl_array *keys) {
  (void)d, (void)k, (void)keys;
  W.serial = serial;
  W.kwin = win_of(s);
}

static void k_leave(void *d, struct wl_keyboard *k, uint32_t serial,
                    struct wl_surface *s) {
  (void)d, (void)k, (void)serial, (void)s;
  rep_stop();
  W.kwin = NULL;
}

static void k_key(void *d, struct wl_keyboard *k, uint32_t serial, uint32_t t,
                  uint32_t key, uint32_t st) {
  (void)d, (void)k, (void)t;
  W.serial = serial;
  guint32 code = key + 8;
  if (!W.st)
    return;
  if (!st) {
    if (code == W.repkey)
      rep_stop();
    return;
  }
  rep_stop();
  if (W.rate > 0 && xkb_keymap_key_repeats(W.map, code)) {
    W.repkey = code;
    W.rep = g_timeout_add((guint)W.delay, rep_tick, GINT_TO_POINTER(1));
  }
  send_key(code, TRUE);
}

static void k_mods(void *d, struct wl_keyboard *k, uint32_t serial,
                   uint32_t dep, uint32_t lat, uint32_t lock, uint32_t group) {
  (void)d, (void)k, (void)serial;
  if (W.st)
    xkb_state_update_mask(W.st, dep, lat, lock, 0, 0, group);
}

static void k_repeat(void *d, struct wl_keyboard *k, int32_t rate,
                     int32_t delay) {
  (void)d, (void)k;
  W.rate = rate;
  W.delay = delay;
}
static const struct wl_keyboard_listener k_l = {k_map, k_enter, k_leave,
                                                k_key, k_mods,  k_repeat};

static void offer_free(Offer *o) {
  if (!o)
    return;
  wl_data_offer_destroy(o->o);
  g_free(o->textmime);
  g_free(o);
}

static void o_offer(void *d, struct wl_data_offer *x, const char *mime) {
  Offer *o = d;
  (void)x;
  if (!strcmp(mime, "text/uri-list"))
    o->uri = TRUE;
  else if (!strcmp(mime, "text/plain;charset=utf-8") ||
           (!o->text &&
            (!strcmp(mime, "text/plain") || !strcmp(mime, "UTF8_STRING")))) {
    o->text = TRUE;
    g_free(o->textmime);
    o->textmime = g_strdup(mime);
  }
}
static const struct wl_data_offer_listener o_l = {o_offer, (void *)nop,
                                                  (void *)nop};

typedef struct {
  void (*cb)(char *, gpointer);
  gpointer d;
  GString *s;
  guint left;
} Recv;

static gboolean recv_ready(int fd, GIOCondition c, gpointer p) {
  Recv *r = p;
  (void)c;
  char b[4096];
  ssize_t n = read(fd, b, sizeof b);
  if (n > 0) {
    g_string_append_len(r->s, b, n);
    return G_SOURCE_CONTINUE;
  }
  if (n < 0 && (errno == EAGAIN || errno == EINTR))
    return G_SOURCE_CONTINUE;
  close(fd);
  r->cb(r->s->str, r->d);
  g_string_free(r->s, TRUE);
  g_free(r);
  return G_SOURCE_REMOVE;
}

static void receive(Offer *o, const char *mime, void (*cb)(char *, gpointer),
                    gpointer d) {
  int p[2];
  if (pipe2(p, O_CLOEXEC | O_NONBLOCK)) {
    cb(NULL, d);
    return;
  }
  wl_data_offer_receive(o->o, mime, p[1]);
  wl_display_flush(W.dpy);
  close(p[1]);
  Recv *r = g_new0(Recv, 1);
  *r = (Recv){cb, d, g_string_new(NULL), 0};
  g_unix_fd_add(p[0], G_IO_IN | G_IO_HUP | G_IO_ERR, recv_ready, r);
}

static GSList *parse_uris(const char *s) {
  GSList *l = NULL;
  char **v = g_uri_list_extract_uris(s ? s : "");
  for (char **i = v; *i; i++)
    l = g_slist_append(l, g_file_new_for_uri(*i));
  g_strfreev(v);
  return l;
}

static void dd_offer(void *d, struct wl_data_device *dd,
                     struct wl_data_offer *o) {
  (void)d, (void)dd;
  Offer *n = g_new0(Offer, 1);
  n->o = o;
  wl_data_offer_add_listener(o, &o_l, n);
  W.fresh = n;
}

static void dd_selection(void *d, struct wl_data_device *dd,
                         struct wl_data_offer *o) {
  (void)d, (void)dd;
  offer_free(W.sel);
  W.sel = o ? wl_data_offer_get_user_data(o) : NULL;
  if (W.fresh == W.sel)
    W.fresh = NULL;
}

static void dd_enter(void *d, struct wl_data_device *dd, uint32_t serial,
                     struct wl_surface *s, wl_fixed_t x, wl_fixed_t y,
                     struct wl_data_offer *o) {
  (void)d, (void)dd;
  W.dwin = win_of(s);
  W.drag = o ? wl_data_offer_get_user_data(o) : NULL;
  if (W.fresh == W.drag)
    W.fresh = NULL;
  W.dx = wl_fixed_to_double(x);
  W.dy = wl_fixed_to_double(y);
  if (W.drag) {
    wl_data_offer_accept(W.drag->o, serial,
                         W.drag->uri ? "text/uri-list" : NULL);
    if (wl_data_offer_get_version(W.drag->o) >= 3)
      wl_data_offer_set_actions(W.drag->o,
                                WL_DATA_DEVICE_MANAGER_DND_ACTION_COPY |
                                    WL_DATA_DEVICE_MANAGER_DND_ACTION_MOVE,
                                WL_DATA_DEVICE_MANAGER_DND_ACTION_COPY);
  }
}

static void dd_leave(void *d, struct wl_data_device *dd) {
  (void)d, (void)dd;
  offer_free(W.drag);
  W.drag = NULL;
  W.dwin = NULL;
}

static void dd_motion(void *d, struct wl_data_device *dd, uint32_t t,
                      wl_fixed_t x, wl_fixed_t y) {
  (void)d, (void)dd, (void)t;
  W.dx = wl_fixed_to_double(x);
  W.dy = wl_fixed_to_double(y);
}

typedef struct {
  Offer *o;
  GtkWidget *w;
  double x, y;
} Dropped;

static void dropped(char *data, gpointer d) {
  Dropped *x = d;
  GSList *l = parse_uris(data);
  Win *win = NULL;
  for (Win *i = tg_wins; i; i = i->next)
    if (i->w == x->w)
      win = i;
  if (l && win)
    in_drop(win, x->x, x->y, l);
  g_slist_free_full(l, g_object_unref);
  if (wl_data_offer_get_version(x->o->o) >= 3)
    wl_data_offer_finish(x->o->o);
  offer_free(x->o);
  g_free(x);
}

static void dd_drop(void *d, struct wl_data_device *dd) {
  (void)d, (void)dd;
  Offer *o = W.drag;
  W.drag = NULL;
  if (!o || !W.dwin || !o->uri) {
    offer_free(o);
    return;
  }
  Dropped *x = g_new(Dropped, 1);
  *x = (Dropped){o, W.dwin->w, W.dx, W.dy};
  receive(o, "text/uri-list", dropped, x);
}
static const struct wl_data_device_listener dd_l = {
    dd_offer, dd_enter, dd_leave, dd_motion, dd_drop, dd_selection};

typedef struct {
  char *text;
  gsize off, len;
} Send;

static gboolean send_ready(int fd, GIOCondition c, gpointer p) {
  Send *s = p;
  (void)c;
  ssize_t n = write(fd, s->text + s->off, s->len - s->off);
  if (n < 0 && (errno == EAGAIN || errno == EINTR))
    return G_SOURCE_CONTINUE;
  if (n > 0)
    s->off += (gsize)n;
  if (n > 0 && s->off < s->len)
    return G_SOURCE_CONTINUE;
  close(fd);
  g_free(s->text);
  g_free(s);
  return G_SOURCE_REMOVE;
}

static void ds_send(void *d, struct wl_data_source *s, const char *mime,
                    int fd) {
  (void)s;
  GSList *files = GPOINTER_TO_INT(d) ? W.dragfiles : W.myfiles;
  GString *o = g_string_new(NULL);
  if (!strcmp(mime, "text/uri-list") || (files && !W.mytext) ||
      GPOINTER_TO_INT(d)) {
    for (GSList *i = files; i; i = i->next) {
      char *u = !strcmp(mime, "text/uri-list") ? g_file_get_uri(i->data)
                                               : g_file_get_path(i->data);
      g_string_append_printf(o, "%s%s", u ? u : "",
                             !strcmp(mime, "text/uri-list") ? "\r\n"
                             : i->next                      ? "\n"
                                                            : "");
      g_free(u);
    }
  } else if (W.mytext)
    g_string_append(o, W.mytext);
  Send *x = g_new0(Send, 1);
  x->len = o->len;
  x->text = g_string_free(o, FALSE);
  g_unix_set_fd_nonblocking(fd, TRUE, NULL);
  g_unix_fd_add(fd, G_IO_OUT | G_IO_ERR | G_IO_HUP, send_ready, x);
}

static void ds_cancel(void *d, struct wl_data_source *s) {
  if (!GPOINTER_TO_INT(d) && s == W.src) {
    g_clear_pointer(&W.mytext, g_free);
    g_slist_free_full(g_steal_pointer(&W.myfiles), g_object_unref);
    W.src = NULL;
  }
  wl_data_source_destroy(s);
}

static void ds_done(void *d, struct wl_data_source *s) {
  (void)d;
  wl_data_source_destroy(s);
}
static const struct wl_data_source_listener ds_l = {
    (void *)nop, ds_send, ds_cancel, (void *)nop, ds_done, (void *)nop};

static struct wl_data_source *source(gboolean files, gboolean text,
                                     gboolean drag) {
  struct wl_data_source *s = wl_data_device_manager_create_data_source(W.ddm);
  wl_data_source_add_listener(s, &ds_l, GINT_TO_POINTER(drag));
  if (files)
    wl_data_source_offer(s, "text/uri-list");
  if (text || files) {
    wl_data_source_offer(s, "text/plain;charset=utf-8");
    wl_data_source_offer(s, "text/plain");
    wl_data_source_offer(s, "UTF8_STRING");
  }
  return s;
}

void wl_clip_set(char *text, GSList *files) {
  if (!W.ddm || !W.dd) {
    g_free(text);
    g_slist_free_full(files, g_object_unref);
    return;
  }
  struct wl_data_source *n = source(files != NULL, text != NULL, FALSE);
  g_free(W.mytext);
  g_slist_free_full(W.myfiles, g_object_unref);
  W.mytext = text;
  W.myfiles = files;
  W.src = NULL;
  wl_data_device_set_selection(W.dd, n, W.serial);
  W.src = n;
}

gboolean wl_clip_get(gboolean files, void (*cb)(char *, gpointer), gpointer d) {
  if (W.src && ((files && W.myfiles) || (!files && W.mytext))) {
    GString *s = g_string_new(files ? "" : W.mytext);
    for (GSList *i = files ? W.myfiles : NULL; i; i = i->next) {
      char *u = g_file_get_uri(i->data);
      g_string_append_printf(s, "%s\r\n", u);
      g_free(u);
    }
    cb(s->str, d);
    g_string_free(s, TRUE);
    return TRUE;
  }
  if (!W.sel || !(files ? W.sel->uri : W.sel->text))
    return FALSE;
  receive(W.sel, files ? "text/uri-list" : W.sel->textmime, cb, d);
  return TRUE;
}

void wl_drag(Win *w, GSList *files, int actions) {
  if (!W.ddm || !W.dd || !files)
    return;
  g_slist_free_full(W.dragfiles, g_object_unref);
  W.dragfiles = files;
  struct wl_data_source *s = source(TRUE, FALSE, TRUE);
  if (wl_data_source_get_version(s) >= 3)
    wl_data_source_set_actions(s,
                               (uint32_t)((actions & GDK_ACTION_COPY ? 1 : 0) |
                                          (actions & GDK_ACTION_MOVE ? 2 : 0)));
  wl_data_device_start_drag(W.dd, s, w->surf, NULL, W.serial);
}

static void seat_caps(void *d, struct wl_seat *s, uint32_t c) {
  (void)d;
  if ((c & WL_SEAT_CAPABILITY_POINTER) && !W.ptr) {
    W.ptr = wl_seat_get_pointer(s);
    wl_pointer_add_listener(W.ptr, &p_l, NULL);
    if (W.shapes)
      W.shape = wp_cursor_shape_manager_v1_get_pointer(W.shapes, W.ptr);
  } else if (!(c & WL_SEAT_CAPABILITY_POINTER) && W.ptr) {
    g_clear_pointer(&W.shape, wp_cursor_shape_device_v1_destroy);
    wl_pointer_destroy(W.ptr);
    W.ptr = NULL;
    W.pwin = NULL;
  }
  if ((c & WL_SEAT_CAPABILITY_KEYBOARD) && !W.kbd) {
    W.kbd = wl_seat_get_keyboard(s);
    wl_keyboard_add_listener(W.kbd, &k_l, NULL);
  } else if (!(c & WL_SEAT_CAPABILITY_KEYBOARD) && W.kbd) {
    rep_stop();
    wl_keyboard_destroy(W.kbd);
    W.kbd = NULL;
    W.kwin = NULL;
  }
  if ((c & WL_SEAT_CAPABILITY_TOUCH) && !W.touch) {
    W.touch = wl_seat_get_touch(s);
    wl_touch_add_listener(W.touch, &t_l, NULL);
  }
}
static const struct wl_seat_listener seat_l = {seat_caps, (void *)nop};

static void out_mode(void *d, struct wl_output *o, uint32_t f, int32_t w,
                     int32_t h, int32_t r) {
  (void)o, (void)r;
  if (f & WL_OUTPUT_MODE_CURRENT)
    ((Output *)d)->w = w, ((Output *)d)->h = h;
}

static void out_scale(void *d, struct wl_output *o, int32_t s) {
  (void)o;
  ((Output *)d)->scale = s;
}
static const struct wl_output_listener out_l = {.geometry = (void *)nop,
                                                .mode = out_mode,
                                                .done = (void *)nop,
                                                .scale = out_scale,
                                                .name = (void *)nop,
                                                .description = (void *)nop};

static void reg_global(void *d, struct wl_registry *r, uint32_t n,
                       const char *i, uint32_t v) {
  (void)d;
  if (!strcmp(i, "wl_compositor"))
    W.comp = wl_registry_bind(r, n, &wl_compositor_interface, MIN(v, 4));
  else if (!strcmp(i, "wl_shm"))
    W.shm = wl_registry_bind(r, n, &wl_shm_interface, 1);
  else if (!strcmp(i, "wl_seat") && !W.seat) {
    W.seat = wl_registry_bind(r, n, &wl_seat_interface, MIN(v, 8));
    wl_seat_add_listener(W.seat, &seat_l, NULL);
  } else if (!strcmp(i, "wl_data_device_manager"))
    W.ddm =
        wl_registry_bind(r, n, &wl_data_device_manager_interface, MIN(v, 3));
  else if (!strcmp(i, "xdg_wm_base")) {
    W.wm = wl_registry_bind(r, n, &xdg_wm_base_interface, MIN(v, 3));
    xdg_wm_base_add_listener(W.wm, &wm_l, NULL);
  } else if (!strcmp(i, "zxdg_decoration_manager_v1"))
    W.decos = wl_registry_bind(r, n, &zxdg_decoration_manager_v1_interface, 1);
  else if (!strcmp(i, "wp_cursor_shape_manager_v1"))
    W.shapes = wl_registry_bind(r, n, &wp_cursor_shape_manager_v1_interface, 1);
  else if (!strcmp(i, "wl_output")) {
    Output *o = g_new0(Output, 1);
    o->scale = 1;
    o->o = wl_registry_bind(r, n, &wl_output_interface, MIN(v, 2));
    o->next = W.outs;
    W.outs = o;
    wl_output_add_listener(o->o, &out_l, o);
  }
}
static const struct wl_registry_listener reg_l = {reg_global, (void *)nop};

gboolean wl_up(void) {
  if (W.tried)
    return W.dpy != NULL;
  W.tried = TRUE;
  W.dpy = wl_display_connect(NULL);
  if (!W.dpy)
    return FALSE;
  W.xctx = xkb_context_new(0);
  const char *loc = g_getenv("LC_ALL");
  loc = loc && *loc ? loc : g_getenv("LC_CTYPE");
  loc = loc && *loc ? loc : g_getenv("LANG");
  W.ct = xkb_compose_table_new_from_locale(W.xctx, loc && *loc ? loc : "C", 0);
  if (W.ct)
    W.cs = xkb_compose_state_new(W.ct, 0);
  struct wl_registry *r = wl_display_get_registry(W.dpy);
  wl_registry_add_listener(r, &reg_l, NULL);
  wl_display_roundtrip(W.dpy);
  wl_display_roundtrip(W.dpy);
  if (!W.comp || !W.shm || !W.wm) {
    wl_display_disconnect(W.dpy);
    W.dpy = NULL;
    return FALSE;
  }
  if (W.ptr && W.shapes && !W.shape)
    W.shape = wp_cursor_shape_manager_v1_get_pointer(W.shapes, W.ptr);
  if (W.ddm && W.seat) {
    W.dd = wl_data_device_manager_get_data_device(W.ddm, W.seat);
    wl_data_device_add_listener(W.dd, &dd_l, NULL);
  }
  GSource *s = g_source_new(&src_funcs, sizeof(Src));
  ((Src *)s)->tag = g_source_add_unix_fd(s, wl_display_get_fd(W.dpy),
                                         G_IO_IN | G_IO_ERR | G_IO_HUP);
  g_source_attach(s, NULL);
  return TRUE;
}

void wl_sync(void) {
  if (W.dpy)
    wl_display_flush(W.dpy);
}

int wl_area(int *w, int *h) {
  if (!wl_up() || !W.outs)
    return 0;
  *w = W.outs->w / MAX(1, W.outs->scale);
  *h = W.outs->h / MAX(1, W.outs->scale);
  return MAX(1, W.outs->scale);
}

void wl_title(Win *w) {
  if (w->top)
    xdg_toplevel_set_title(w->top, w->title ? w->title : "");
}

void wl_sizes(Win *w) {
  if (!w->top)
    return;
  int lim = w->resizable ? 0 : 1;
  xdg_toplevel_set_min_size(w->top, lim ? w->ww : 0, lim ? w->wh : 0);
  xdg_toplevel_set_max_size(w->top, lim ? w->ww : 0, lim ? w->wh : 0);
}

void wl_min(Win *w) {
  if (w->top)
    xdg_toplevel_set_minimized(w->top);
}

void wl_max(Win *w, int state) {
  if (!w->top)
    return;
  if (state < 0)
    xdg_toplevel_unset_fullscreen(w->top);
  else if (state == 2)
    xdg_toplevel_set_fullscreen(w->top, NULL);
  else if (state)
    xdg_toplevel_set_maximized(w->top);
  else
    xdg_toplevel_unset_maximized(w->top);
}

void wl_move(Win *w) {
  if (w->top && W.seat)
    xdg_toplevel_move(w->top, W.seat, W.serial);
}

static Win *parent_win(Win *w) {
  GtkWidget *p =
      w->popup || w->w->kind == K_POPOVER ? w->transient : w->transient;
  return p ? tg_win(p) : NULL;
}

void wl_show(Win *w) {
  if (w->surf || !wl_up())
    return;
  Win *par = parent_win(w);
  w->scale = par ? par->scale : W.outs ? W.outs->scale : 1;
  w->next = tg_wins;
  tg_wins = w;
  w->surf = wl_compositor_create_surface(W.comp);
  wl_surface_set_user_data(w->surf, w);
  wl_surface_add_listener(w->surf, &s_l, w);
  w->xs = xdg_wm_base_get_xdg_surface(W.wm, w->surf);
  xdg_surface_add_listener(w->xs, &xs_l, w);
  if (w->w->kind == K_POPOVER) {
    if (!par || !par->xs) {
      wl_hide(w);
      return;
    }
    in_natural(w, &w->ww, &w->wh);
    w->need_layout = TRUE;
    struct xdg_positioner *p = xdg_wm_base_create_positioner(W.wm);
    xdg_positioner_set_size(p, MAX(1, w->ww), MAX(1, w->wh));
    int x = CLAMP(w->px, 0, MAX(0, par->ww - 1)),
        y = CLAMP(w->py, 0, MAX(0, par->wh - 1));
    xdg_positioner_set_anchor_rect(p, x, y, MAX(1, MIN(w->pw, par->ww - x)),
                                   MAX(1, MIN(w->ph, par->wh - y)));
    gboolean mid = w->pw > w->ww;
    xdg_positioner_set_anchor(p, mid ? XDG_POSITIONER_ANCHOR_BOTTOM
                                     : XDG_POSITIONER_ANCHOR_BOTTOM_LEFT);
    xdg_positioner_set_gravity(p, mid ? XDG_POSITIONER_GRAVITY_BOTTOM
                                      : XDG_POSITIONER_GRAVITY_BOTTOM_RIGHT);
    xdg_positioner_set_constraint_adjustment(
        p, XDG_POSITIONER_CONSTRAINT_ADJUSTMENT_SLIDE_X |
               XDG_POSITIONER_CONSTRAINT_ADJUSTMENT_FLIP_Y |
               XDG_POSITIONER_CONSTRAINT_ADJUSTMENT_SLIDE_Y |
               XDG_POSITIONER_CONSTRAINT_ADJUSTMENT_RESIZE_Y);
    w->popup = xdg_surface_get_popup(w->xs, par->xs, p);
    xdg_positioner_destroy(p);
    xdg_popup_add_listener(w->popup, &pop_l, w);
    if (w->auto_hide && W.seat)
      xdg_popup_grab(w->popup, W.seat, W.serial);
  } else {
    w->top = xdg_surface_get_toplevel(w->xs);
    xdg_toplevel_add_listener(w->top, &top_l, w);
    wl_title(w);
    GApplication *a = g_application_get_default();
    const char *id = a ? g_application_get_application_id(a) : NULL;
    xdg_toplevel_set_app_id(w->top, id                ? id
                                    : g_get_prgname() ? g_get_prgname()
                                                      : "tinygtk");
    if (par && par->top)
      xdg_toplevel_set_parent(w->top, par->top);
    if (W.decos) {
      w->deco =
          zxdg_decoration_manager_v1_get_toplevel_decoration(W.decos, w->top);
      zxdg_toplevel_decoration_v1_set_mode(
          w->deco, w->titlebar ? ZXDG_TOPLEVEL_DECORATION_V1_MODE_CLIENT_SIDE
                               : ZXDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE);
    }
    if (!w->resizable) {
      in_natural(w, &w->ww, &w->wh);
      wl_sizes(w);
      w->ww = w->wh = 0;
    }
    if (w->maximized)
      wl_max(w, w->maximized);
  }
  wl_surface_commit(w->surf);
}

void wl_hide(Win *w) {
  if (!w->surf)
    return;
  for (Win *i = tg_wins; i; i = i->next)
    if (i != w && i->popup && i->transient && tg_win(i->transient) == w) {
      in_close(i);
      i = tg_wins;
      if (!i)
        break;
    }
  for (Win **p = &tg_wins; *p; p = &(*p)->next)
    if (*p == w) {
      *p = w->next;
      break;
    }
  if (W.kwin == w)
    W.kwin = NULL;
  if (W.pwin == w)
    W.pwin = NULL;
  if (W.twin == w)
    W.twin = NULL;
  if (W.dwin == w)
    W.dwin = NULL;
  g_clear_handle_id(&w->idle, g_source_remove);
  g_clear_pointer(&w->frame, wl_callback_destroy);
  g_clear_pointer(&w->deco, zxdg_toplevel_decoration_v1_destroy);
  g_clear_pointer(&w->popup, xdg_popup_destroy);
  g_clear_pointer(&w->top, xdg_toplevel_destroy);
  g_clear_pointer(&w->xs, xdg_surface_destroy);
  g_clear_pointer(&w->surf, wl_surface_destroy);
  buf_free(w);
  g_clear_pointer(&w->damage, cairo_region_destroy);
  w->configured = w->active = FALSE;
  w->ww = w->wh = w->cw = w->ch = 0;
}

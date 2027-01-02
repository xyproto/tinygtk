#pragma once
#define TINYGTK_INTERNAL
#include "gtk/gtk.h"
#include <stdint.h>
#include <string.h>

enum kind {
  K_WIDGET,
  K_WINDOW,
  K_BOX,
  K_GRID,
  K_LABEL,
  K_BUTTON,
  K_TOGGLE,
  K_CHECK,
  K_SWITCH,
  K_MENUBUTTON,
  K_SPINNER,
  K_IMAGE,
  K_ENTRY,
  K_TEXTVIEW,
  K_STACK,
  K_STACKPAGE,
  K_SWITCHER,
  K_SCROLLED,
  K_HEADERBAR,
  K_DRAWING,
  K_PROGRESS,
  K_SCALE,
  K_PANED,
  K_NOTEBOOK,
  K_POPOVER,
  K_DROPDOWN,
  K_LISTBOX,
  K_LISTROW,
  K_FLOWBOX,
  K_FLOWCHILD,
  K_OVERLAY,
  K_LISTVIEW,
  K_GRIDVIEW,
  K_COLUMNVIEW,
  K_ROW,
  K_CELL,
  K_LAST
};

enum {
  S_HOVER = 1,
  S_ACTIVE = 2,
  S_CHECKED = 4,
  S_SELECTED = 8,
  S_FOCUS = 16,
  S_DISABLED = 32,
  S_FIRST = 64,
  S_LAST = 128,
  S_BACKDROP = 256
};

typedef struct {
  GdkRGBA color, bg, border;
  double size, opacity;
  int weight, mono;
  int pad[4], radius, bw, minw, minh;
} Style;

typedef struct Win Win;

struct _GtkWidget {
  GInitiallyUnowned base;
  GtkWidget *parent, *first, *last, *prev, *next;
  void *p;
  Win *win;
  GPtrArray *classes;
  GSList *controllers;
  char *tooltip;
  Style *style;
  double opacity;
  int x, y, w, h;
  int mt, mb, ms, me, reqw, reqh;
  struct {
    int for_size, min, nat;
  } mc[2];
  unsigned mvalid;
  short kind, state;
  signed char hexpand, vexpand;
  unsigned char halign, valign;
  unsigned visible : 1, sensitive : 1, focusable : 1, destroyed : 1, shown : 1,
      cexph : 1, cexpv : 1, expvalid : 1, clip : 1, hastip : 1;
};
struct public_widget {
  GInitiallyUnowned base;
  GTK_WIDGET_ROOM;
};
static_assert(sizeof(GtkWidget) <= sizeof(struct public_widget));

struct _GdkSurface {
  GObject base;
  Win *win;
};
struct _GdkEvent {
  int type;
  double x, y, dx, dy;
  guint key, state, consumed;
  gboolean disc;
};
extern GdkEvent tg_event;
struct _GtkTooltip {
  GObject base;
  char *text;
  GtkWidget *child;
  GdkRectangle area;
  gboolean has;
};
GtkTooltip *tg_tooltip(void);

typedef struct {
  struct wl_buffer *buf;
  void *data;
  size_t size;
  cairo_surface_t *cs;
  gboolean busy;
  cairo_region_t *miss;
} Buf;

struct Win {
  GtkWidget *w, *child, *titlebar, *focus, *hover, *grab, *defw, *transient,
      *header;
  GtkApplication *app;
  GSimpleActionGroup *actions;
  GdkSurface *surface;
  char *title;
  struct wl_surface *surf;
  struct xdg_surface *xs;
  struct xdg_toplevel *top;
  struct xdg_popup *popup;
  struct zxdg_toplevel_decoration_v1 *deco;
  struct wl_callback *frame;
  Buf bufs[2];
  int buf;
  int bw, bh, scale;
  int ww, wh, dw, dh, cw, ch;
  int px, py, pw, ph;
  cairo_region_t *damage;
  guint idle;
  gboolean configured, need_layout, resizable, modal, active, focus_visible,
      closing, maximized, auto_hide, arrow, grabbed;
  Win *next;
};

struct _GtkApplication {
  GApplication base;
  GSList *accels, *windows;
};

struct _GtkEventController {
  GObject base;
  int type, phase;
  guint button, state, cur;
  gboolean claimed, inside;
  GType drop;
  GSList *shortcuts;
  GtkWidget *w;
  double x, y;
  int actions;
};
enum {
  C_KEY,
  C_FOCUS,
  C_MOTION,
  C_CLICK,
  C_SHORTCUT,
  C_DROP,
  C_DRAG,
  C_SCROLL,
  C_ZOOM,
  C_LAST
};

struct _GtkShortcutTrigger {
  int n;
  struct {
    guint key, mods;
  } alt[6];
};
struct _GtkShortcutAction {
  char *name;
};
struct _GtkShortcut {
  GtkShortcutTrigger *t;
  GtkShortcutAction *a;
};

struct _GtkAdjustment {
  GObject base;
  double value, lower, upper, page, step, pageinc;
  gboolean raw;
  GtkWidget *w;
};
struct _GdkTexture {
  GObject base;
  cairo_surface_t *cs;
  int w, h;
};
struct _GdkContentProvider {
  GObject base;
  GValue v;
};
struct _GdkFileList {
  GSList *l;
};

typedef struct {
  PangoLayout *layout;
  char *text;
  PangoAttrList *attrs;
  double xalign, yalign;
  int ellipsize, wrap, wrapmode, justify, lines, maxchars, chars, selectable,
      markup, lw, sel0, sel1;
  double lsize;
  int lweight, lmono;
  gunichar mnemonic;
  GtkWidget *mwidget;
} Label;

typedef struct {
  int horiz, spacing, homog;
} Box;
typedef struct {
  int cs, rs, homog;
} Grid;
typedef struct {
  int col, row, cw, rh;
} GridPos;
typedef struct {
  gboolean active, inconsistent;
  GSList *group;
  char *action;
  GVariant *target;
  GtkWidget *label, *image, *popover;
  gunichar mnemonic;
  gboolean radio, menuitem;
} Button;
typedef struct {
  char *icon;
  GdkTexture *tex;
  int px;
  guint tick;
  int phase;
  gboolean spin;
} Image;
typedef struct {
  GtkDrawingAreaDrawFunc f;
  gpointer data;
  GDestroyNotify d;
  int cw, ch;
} Drawing;
typedef struct {
  double v, min, max, step;
  double mark;
  gboolean hasmark, horiz;
} Range;
typedef struct {
  GtkWidget *cur;
  int hh, vh;
} Stack;
typedef struct {
  char *name, *title;
  GtkWidget *child, *stack, *tab;
  gboolean hidden;
} Page;
typedef struct {
  GtkAdjustment *h, *v;
  int hp, vp, minh, maxh;
  gboolean prop;
  int drag;
  double grab;
  int barh;
} Scrolled;
typedef struct {
  int horiz, pos;
  GtkWidget *a, *b;
  gboolean resize_a, drag;
} Paned;
typedef struct {
  GtkWidget *start, *end, *title, *buttons, *own;
} Header;
typedef struct {
  GMenuModel *m;
  int x, y, w, h;
  gboolean has;
} Pop;
gboolean tg_bar_hit(GtkWidget *w, double x, double y);
void tg_scroll_child(GtkWidget *w);
typedef struct {
  GListModel *m;
  guint sel;
  gboolean search;
  GtkWidget *label, *pop, *list, *entry;
} Drop;
typedef struct {
  int mode;
  GtkListBoxFilterFunc f;
  gpointer data;
  GtkWidget *sel, *cursor;
} ListB;
typedef struct {
  gboolean noactivate, noselect, filtered;
} RowP;
typedef struct {
  int mode, cs, rs, homog, max;
  gboolean single;
  GtkFlowBoxFilterFunc f;
  gpointer data;
  GtkWidget *sel;
  int cols;
} Flow;
typedef struct {
  GtkTextBuffer *buf;
  PangoLayout *layout;
  char *ph, *cache;
  int width, maxlen, purpose, scroll, lw;
  gboolean password, search, peek, multi, editable, cursor, mono, tabs, dirty;
  int wrap, ml, mr, mtop, mbot;
  GtkWidget *capture;
  guint timer;
  double lsize;
  GArray *rows;
  int cols, lineh, want, tw;
  double cell;
  gboolean stale;
} Edit;

struct _GtkTextBuffer {
  GObject base;
  GString *s;
  int cur, sel;
  GSList *views, *marks;
};
struct _GtkTextMark {
  GObject base;
  int pos;
  gboolean left;
  GtkTextBuffer *b;
};

extern GType tg_types[K_LAST];
extern PangoContext *tg_pango;
extern gboolean tg_small;
extern int tg_iconpx;
extern double tg_alpha;

GtkWidget *tg_new(int kind, const char *css);
void tg_attach(GtkWidget *parent, GtkWidget *c, GtkWidget *before);
void tg_detach(GtkWidget *c);
void tg_layout(GtkWidget *w);
void tg_draw(GtkWidget *w);
void tg_damage(GtkWidget *w, int x, int y, int width, int height);
void tg_measure(GtkWidget *w, int o, int f, int *min, int *nat);
void tg_allocate(GtkWidget *w, int x, int y, int width, int height);
void tg_paint(GtkWidget *w, cairo_t *cr);
void tg_state(GtkWidget *w, int bit, gboolean on);
gboolean tg_expand(GtkWidget *w, int o);
gboolean tg_mapped(GtkWidget *w);
gboolean tg_usable(GtkWidget *w);
void tg_abs(GtkWidget *w, int *x, int *y);
Win *tg_win(GtkWidget *w);
GtkWidget *tg_pick(GtkWidget *w, double x, double y);
void tg_activate(GtkWidget *w);
gboolean tg_action(GtkWidget *w, const char *name, GVariant *target);
gboolean tg_action_state(GtkWidget *w, const char *name, gboolean *enabled,
                         GVariant **state);
void tg_action_changed(void);
void tg_focus(Win *win, GtkWidget *w, gboolean visible);
gboolean tg_focus_move(Win *win, int dir);
void tg_show_popover(GtkWidget *p, GtkWidget *anchor, int x, int y, int w,
                     int h);
void tg_scroll_to(GtkWidget *w, int x, int y, int width, int height);
GtkWidget *tg_ancestor(GtkWidget *w, int kind);

Style *tg_style(GtkWidget *w);
Style tg_style_sub(GtkWidget *w, const char *name, int state);
void tg_restyle(GtkWidget *w);
void tg_box(cairo_t *cr, const Style *s, double x, double y, double w,
            double h);
void tg_round(cairo_t *cr, double x, double y, double w, double h, double r);
void tg_css_add(const char *css, gconstpointer owner);
void tg_css_drop(gconstpointer owner);
void tg_font(PangoLayout *l, const Style *s);
void tg_rgba(cairo_t *cr, const GdkRGBA *c, double mul);

cairo_surface_t *tg_icon(const char *name, int px);
gboolean tg_icon_exists(const char *name);
char *tg_gicon_name(GIcon *i);
void tg_paint_surface(cairo_t *cr, cairo_surface_t *s, double x, double y,
                      double w, double h);

void tg_measure_kind(GtkWidget *w, int o, int f, int *min, int *nat);
void tg_allocate_kind(GtkWidget *w, int width, int height);
void tg_paint_kind(GtkWidget *w, cairo_t *cr);
gboolean tg_press_kind(GtkWidget *w, double x, double y, int button, int n,
                       guint mods);
void tg_release_kind(GtkWidget *w, double x, double y, int button,
                     gboolean inside);
void tg_drag_kind(GtkWidget *w, double x, double y);
gboolean tg_scroll_kind(GtkWidget *w, double dx, double dy);
gboolean tg_key_kind(GtkWidget *w, guint key, guint mods, const char *utf8);
void tg_free_kind(GtkWidget *w);

void ed_measure(GtkWidget *w, int o, int f, int *min, int *nat);
void ed_paint(GtkWidget *w, cairo_t *cr);
gboolean ed_press(GtkWidget *w, double x, double y, int button, int n,
                  guint mods);
void ed_drag(GtkWidget *w, double x, double y);
gboolean ed_key(GtkWidget *w, guint key, guint mods, const char *utf8);
void ed_focus(GtkWidget *w, gboolean in);
void ed_free(GtkWidget *w);
void ed_allocate(GtkWidget *w, int width, int height);

void ls_measure(GtkWidget *w, int o, int f, int *min, int *nat);
void ls_allocate(GtkWidget *w, int width, int height);
void ls_paint(GtkWidget *w, cairo_t *cr);
gboolean ls_press(GtkWidget *w, double x, double y, int button, int n,
                  guint mods);
gboolean ls_key(GtkWidget *w, guint key, guint mods, const char *utf8);
void ls_free(GtkWidget *w);
void ls_focus(GtkWidget *w, gboolean in);

gboolean wl_up(void);
void wl_sync(void);
void wl_show(Win *w);
void wl_hide(Win *w);
void wl_title(Win *w);
void wl_sizes(Win *w);
void wl_queue(Win *w);
void wl_close_popups(Win *upto);
void wl_cursor(const char *kind);
void wl_max(Win *w, int state);
void wl_min(Win *w);
void wl_move(Win *w);
int wl_area(int *w, int *h);
void wl_clip_set(char *text, GSList *files);
gboolean wl_clip_get(gboolean files, void (*cb)(char *data, gpointer d),
                     gpointer d);
void wl_drag(Win *w, GSList *files, int actions);
extern Win *tg_wins;

void in_enter(Win *w, double x, double y);
void in_leave(Win *w);
void in_motion(Win *w, double x, double y);
void in_button(Win *w, double x, double y, int button, gboolean down,
               guint32 time, guint mods);
void in_scroll(Win *w, double x, double y, double dx, double dy);
void in_key(Win *w, guint key, guint mods, const char *utf8);
gboolean in_drop(Win *w, double x, double y, GSList *files);
void in_close(Win *w);
void in_active(Win *w, gboolean on);
void in_configure(Win *w, int width, int height);
void in_render(Win *w, cairo_t *cr);
void in_natural(Win *w, int *width, int *height);
void in_forget(GtkWidget *w);
void tg_adopt(GtkWidget *w, GtkWidget *anchor);
void tg_menu_fill(GtkWidget *pop, GMenuModel *m);
void tg_unlist(GtkWidget *w);
void tg_track(GtkWidget *w);
void tg_show_child(GtkWidget *w, gboolean on);
gboolean tg_bound(GtkWidget *w);
void tg_bar_buttons(GtkWidget *bar);
void tg_bar_only_close(GtkWidget *w);
void tg_row_index_changed(GtkWidget *w);
gboolean ls_scrolled(GtkWidget *w);
gboolean ls_header_hit(GtkWidget *w, double y);
struct _GtkStringObject {
  GObject base;
  char *s;
};
struct _GtkListItem {
  GObject base;
  GtkWidget *child;
  gpointer item;
  guint pos;
  gboolean bound, nosel;
};

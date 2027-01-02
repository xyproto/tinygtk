#include "internal.h"
#include <stdlib.h>
#include <xkbcommon/xkbcommon.h>

GType tg_types[K_LAST];
PangoContext *tg_pango;

static GType app_type, ctl_types[C_LAST];
static GObjectClass *obj_class;
static GSList *actioned;
static guint action_idle;

enum {
  P_0,
  P_VISIBLE,
  P_SENSITIVE,
  P_ACTIVE,
  P_SELECTED,
  P_CHILD_NAME,
  P_LABEL,
  P_HALIGN,
  P_VALIGN,
  P_SCALE,
  P_LAST
};
static GParamSpec *props[P_LAST];

static void set_prop(GObject *o, guint id, const GValue *v, GParamSpec *p) {
  GtkWidget *w = (GtkWidget *)o;
  (void)p;
  if (id == P_VISIBLE)
    gtk_widget_set_visible(w, g_value_get_boolean(v));
  else if (id == P_SENSITIVE)
    gtk_widget_set_sensitive(w, g_value_get_boolean(v));
  else if (id == P_ACTIVE)
    w->kind == K_SWITCH
        ? gtk_switch_set_active(w, g_value_get_boolean(v))
        : gtk_toggle_button_set_active(w, g_value_get_boolean(v));
  else if (id == P_SELECTED)
    gtk_drop_down_set_selected(w, g_value_get_uint(v));
  else if (id == P_CHILD_NAME)
    gtk_stack_set_visible_child_name(w, g_value_get_string(v));
  else if (id == P_LABEL)
    w->kind == K_LABEL ? gtk_label_set_text(w, g_value_get_string(v))
                       : gtk_button_set_label(w, g_value_get_string(v));
  else if (id == P_HALIGN)
    gtk_widget_set_halign(w, (GtkAlign)g_value_get_int(v));
  else if (id == P_VALIGN)
    gtk_widget_set_valign(w, (GtkAlign)g_value_get_int(v));
}

static void get_prop(GObject *o, guint id, GValue *v, GParamSpec *p) {
  GtkWidget *w = (GtkWidget *)o;
  (void)p;
  if (id == P_VISIBLE)
    g_value_set_boolean(v, w->visible);
  else if (id == P_SENSITIVE)
    g_value_set_boolean(v, w->sensitive);
  else if (id == P_ACTIVE)
    g_value_set_boolean(v, gtk_toggle_button_get_active(w));
  else if (id == P_SELECTED)
    g_value_set_uint(v, gtk_drop_down_get_selected(w));
  else if (id == P_CHILD_NAME)
    g_value_set_string(v, gtk_stack_get_visible_child_name(w));
  else if (id == P_LABEL)
    g_value_set_string(v, w->kind == K_LABEL ? gtk_label_get_text(w) : NULL);
  else if (id == P_HALIGN)
    g_value_set_int(v, w->halign);
  else if (id == P_VALIGN)
    g_value_set_int(v, w->valign);
  else if (id == P_SCALE)
    g_value_set_int(v, gtk_widget_get_scale_factor(w));
}

static void dispose(GObject *o) {
  GtkWidget *w = (GtkWidget *)o;
  if (!w->destroyed) {
    w->destroyed = 1;
    g_signal_emit_by_name(w, "destroy");
  }
  if (w->win && w->win->surf)
    wl_hide(w->win);
  tg_unlist(w);
  while (w->first)
    tg_detach(w->first);
  for (GSList *l = w->controllers; l; l = l->next)
    ((GtkEventController *)l->data)->w = NULL;
  g_slist_free_full(g_steal_pointer(&w->controllers), g_object_unref);
  obj_class->dispose(o);
}

static void finalize(GObject *o) {
  GtkWidget *w = (GtkWidget *)o;
  tg_free_kind(w);
  g_clear_pointer(&w->classes, g_ptr_array_unref);
  g_free(w->tooltip);
  g_free(w->style);
  if (w->win) {
    g_clear_object(&w->win->actions);
    if (w->win->surface)
      w->win->surface->win = NULL;
    g_clear_object(&w->win->surface);
    g_free(w->win->title);
    g_free(w->win);
  }
  obj_class->finalize(o);
}

static gboolean real_grab(GtkWidget *w);
static void widget_init(GTypeInstance *i, gpointer c) {
  GtkWidget *w = (GtkWidget *)i;
  (void)c;
  w->visible = w->sensitive = w->shown = 1;
  w->hexpand = w->vexpand = -1;
  w->reqw = w->reqh = -1;
  w->opacity = 1;
}
static void box_init(GTypeInstance *i, gpointer c) {
  GtkWidget *w = (GtkWidget *)i;
  (void)c;
  w->kind = K_BOX;
  ((Box *)(w->p = g_new0(Box, 1)))->horiz = 1;
}

static void class_init(gpointer c, gpointer d) {
  GObjectClass *k = c;
  GType t = G_TYPE_FROM_CLASS(c);
  (void)d;
  obj_class = g_type_class_peek_parent(c);
  k->set_property = set_prop;
  k->get_property = get_prop;
  k->dispose = dispose;
  k->finalize = finalize;
  GTK_WIDGET_CLASS(c)->grab_focus = real_grab;
  GParamFlags rw =
      G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY | G_PARAM_STATIC_STRINGS;
  props[P_VISIBLE] = g_param_spec_boolean("visible", NULL, NULL, TRUE, rw);
  props[P_SENSITIVE] = g_param_spec_boolean("sensitive", NULL, NULL, TRUE, rw);
  props[P_ACTIVE] = g_param_spec_boolean("active", NULL, NULL, FALSE, rw);
  props[P_SELECTED] =
      g_param_spec_uint("selected", NULL, NULL, 0, G_MAXUINT, 0, rw);
  props[P_CHILD_NAME] =
      g_param_spec_string("visible-child-name", NULL, NULL, NULL, rw);
  props[P_LABEL] = g_param_spec_string("label", NULL, NULL, NULL, rw);
  props[P_HALIGN] = g_param_spec_int("halign", NULL, NULL, 0, 4, 0, rw);
  props[P_VALIGN] = g_param_spec_int("valign", NULL, NULL, 0, 4, 0, rw);
  props[P_SCALE] = g_param_spec_int("scale-factor", NULL, NULL, 1, G_MAXINT, 1,
                                    G_PARAM_READABLE | G_PARAM_STATIC_STRINGS);
  g_object_class_install_properties(k, P_LAST, props);
  static const char *const plain[] = {
      "destroy",     "clicked",       "toggled", "changed", "search-changed",
      "stop-search", "value-changed", "closed",  "map",     "unmap",
      "hide",        "realize"};
  for (size_t i = 0; i < G_N_ELEMENTS(plain); i++)
    g_signal_new(plain[i], t, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
                 G_TYPE_NONE, 0);
  g_signal_new("row-activated", t, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
               G_TYPE_NONE, 1, G_TYPE_OBJECT);
  g_signal_new("row-selected", t, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
               G_TYPE_NONE, 1, G_TYPE_OBJECT);
  g_signal_new("child-activated", t, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
               G_TYPE_NONE, 1, G_TYPE_OBJECT);
  g_signal_new("state-set", t, G_SIGNAL_RUN_LAST, 0,
               g_signal_accumulator_true_handled, NULL, NULL, G_TYPE_BOOLEAN, 1,
               G_TYPE_BOOLEAN);
  g_signal_new("query-tooltip", t, G_SIGNAL_RUN_LAST, 0,
               g_signal_accumulator_true_handled, NULL, NULL, G_TYPE_BOOLEAN, 4,
               G_TYPE_INT, G_TYPE_INT, G_TYPE_BOOLEAN, G_TYPE_OBJECT);
  g_signal_new("close-request", t, G_SIGNAL_RUN_LAST, 0,
               g_signal_accumulator_true_handled, NULL, NULL, G_TYPE_BOOLEAN,
               0);
  g_signal_new("keynav-failed", t, G_SIGNAL_RUN_LAST, 0,
               g_signal_accumulator_true_handled, NULL, NULL, G_TYPE_BOOLEAN, 1,
               G_TYPE_INT);
}

static GSimpleActionGroup *acts(gpointer o) {
  Win *w = ((GtkWidget *)o)->win;
  if (!w->actions) {
    w->actions = g_simple_action_group_new();
    static const char *const sig[] = {"action-added", "action-removed",
                                      "action-enabled-changed",
                                      "action-state-changed"};
    for (int i = 0; i < 4; i++)
      g_signal_connect_swapped(w->actions, sig[i],
                               G_CALLBACK(tg_action_changed), NULL);
  }
  return w->actions;
}

static GAction *am_lookup(GActionMap *m, const char *n) {
  return g_action_map_lookup_action(G_ACTION_MAP(acts(m)), n);
}
static void am_add(GActionMap *m, GAction *a) {
  g_action_map_add_action(G_ACTION_MAP(acts(m)), a);
}
static void am_remove(GActionMap *m, const char *n) {
  g_action_map_remove_action(G_ACTION_MAP(acts(m)), n);
}
static void am_init(gpointer i, gpointer d) {
  GActionMapInterface *f = i;
  (void)d;
  f->lookup_action = am_lookup;
  f->add_action = am_add;
  f->remove_action = am_remove;
}
static char **ag_list(GActionGroup *g) {
  return g_action_group_list_actions(G_ACTION_GROUP(acts(g)));
}
static gboolean ag_query(GActionGroup *g, const char *n, gboolean *en,
                         const GVariantType **pt, const GVariantType **st,
                         GVariant **h, GVariant **s) {
  return g_action_group_query_action(G_ACTION_GROUP(acts(g)), n, en, pt, st, h,
                                     s);
}
static void ag_change(GActionGroup *g, const char *n, GVariant *v) {
  g_action_group_change_action_state(G_ACTION_GROUP(acts(g)), n, v);
}
static void ag_activate(GActionGroup *g, const char *n, GVariant *v) {
  g_action_group_activate_action(G_ACTION_GROUP(acts(g)), n, v);
}
static void ag_init(gpointer i, gpointer d) {
  GActionGroupInterface *f = i;
  (void)d;
  f->list_actions = ag_list;
  f->query_action = ag_query;
  f->change_action_state = ag_change;
  f->activate_action = ag_activate;
}

static void app_startup(GApplication *a) {
  G_APPLICATION_CLASS(g_type_class_peek_parent(G_OBJECT_GET_CLASS(a)))
      ->startup(a);
  gtk_init();
}

static void app_class(gpointer c, gpointer d) {
  (void)d;
  G_APPLICATION_CLASS(c)->startup = app_startup;
}

static void types(void) {
  if (app_type)
    return;
  static const char *const names[K_LAST] = {
      "GtkWidget",       "GtkWindow",        "GtkBox",
      "GtkGrid",         "GtkLabel",         "GtkButton",
      "GtkToggleButton", "GtkCheckButton",   "GtkSwitch",
      "GtkMenuButton",   "GtkSpinner",       "GtkImage",
      "GtkEntry",        "GtkTextView",      "GtkStack",
      "GtkStackPage",    "GtkStackSwitcher", "GtkScrolledWindow",
      "GtkHeaderBar",    "GtkDrawingArea",   "GtkProgressBar",
      "GtkScale",        "GtkPaned",         "GtkNotebook",
      "GtkPopover",      "GtkDropDown",      "GtkListBox",
      "GtkListBoxRow",   "GtkFlowBox",       "GtkFlowBoxChild",
      "GtkOverlay",      "GtkListView",     "GtkGridView",      "GtkColumnView",
      "GtkListRow",      "GtkListCell"};
  for (int i = 0; i < K_LAST; i++) {
    GTypeInfo ti = {.class_size = sizeof(GtkWidgetClass),
                    .instance_size = sizeof(struct public_widget),
                    .instance_init = !i           ? widget_init
                                     : i == K_BOX ? box_init
                                                  : NULL,
                    .class_init = i ? NULL : class_init};
    tg_types[i] = g_type_register_static(
        i ? tg_types[0] : G_TYPE_INITIALLY_UNOWNED, names[i], &ti, 0);
  }
  g_type_add_interface_static(tg_types[K_WINDOW], G_TYPE_ACTION_GROUP,
                              &(GInterfaceInfo){ag_init, NULL, NULL});
  g_type_add_interface_static(tg_types[K_WINDOW], G_TYPE_ACTION_MAP,
                              &(GInterfaceInfo){am_init, NULL, NULL});
  g_type_class_unref(g_type_class_ref(tg_types[0]));
  g_type_class_ref(tg_types[0]);
  g_signal_new("activate", tg_types[K_ENTRY], G_SIGNAL_RUN_LAST, 0, NULL, NULL,
               NULL, G_TYPE_NONE, 0);
  for (int i = K_LISTVIEW; i <= K_COLUMNVIEW; i++)
    g_signal_new("activate", tg_types[i], G_SIGNAL_RUN_LAST, 0, NULL, NULL,
                 NULL, G_TYPE_NONE, 1, G_TYPE_UINT);
  static const char *const cn[] = {"GtkEventControllerKey",
                                   "GtkEventControllerFocus",
                                   "GtkEventControllerMotion",
                                   "GtkGestureClick",
                                   "GtkShortcutController",
                                   "GtkDropTarget",
                                   "GtkDragSource",
                                   "GtkEventControllerScroll",
                                   "GtkGestureZoom"};
  for (int i = 0; i < C_LAST; i++) {
    GTypeInfo ti = {.class_size = sizeof(GObjectClass),
                    .instance_size = sizeof(GtkEventController)};
    ctl_types[i] = g_type_register_static(G_TYPE_OBJECT, cn[i], &ti, 0);
  }
  g_signal_new("key-pressed", ctl_types[C_KEY], G_SIGNAL_RUN_LAST, 0,
               g_signal_accumulator_true_handled, NULL, NULL, G_TYPE_BOOLEAN, 3,
               G_TYPE_UINT, G_TYPE_UINT, G_TYPE_UINT);
  g_signal_new("enter", ctl_types[C_FOCUS], G_SIGNAL_RUN_LAST, 0, NULL, NULL,
               NULL, G_TYPE_NONE, 0);
  g_signal_new("leave", ctl_types[C_FOCUS], G_SIGNAL_RUN_LAST, 0, NULL, NULL,
               NULL, G_TYPE_NONE, 0);
  g_signal_new("enter", ctl_types[C_MOTION], G_SIGNAL_RUN_LAST, 0, NULL, NULL,
               NULL, G_TYPE_NONE, 2, G_TYPE_DOUBLE, G_TYPE_DOUBLE);
  g_signal_new("motion", ctl_types[C_MOTION], G_SIGNAL_RUN_LAST, 0, NULL, NULL,
               NULL, G_TYPE_NONE, 2, G_TYPE_DOUBLE, G_TYPE_DOUBLE);
  g_signal_new("leave", ctl_types[C_MOTION], G_SIGNAL_RUN_LAST, 0, NULL, NULL,
               NULL, G_TYPE_NONE, 0);
  g_signal_new("pressed", ctl_types[C_CLICK], G_SIGNAL_RUN_LAST, 0, NULL, NULL,
               NULL, G_TYPE_NONE, 3, G_TYPE_INT, G_TYPE_DOUBLE, G_TYPE_DOUBLE);
  g_signal_new("released", ctl_types[C_CLICK], G_SIGNAL_RUN_LAST, 0, NULL, NULL,
               NULL, G_TYPE_NONE, 3, G_TYPE_INT, G_TYPE_DOUBLE, G_TYPE_DOUBLE);
  g_signal_new("drop", ctl_types[C_DROP], G_SIGNAL_RUN_LAST, 0,
               g_signal_accumulator_true_handled, NULL, NULL, G_TYPE_BOOLEAN, 3,
               G_TYPE_VALUE, G_TYPE_DOUBLE, G_TYPE_DOUBLE);
  g_signal_new("prepare", ctl_types[C_DRAG], G_SIGNAL_RUN_LAST, 0, NULL, NULL,
               NULL, G_TYPE_POINTER, 2, G_TYPE_DOUBLE, G_TYPE_DOUBLE);
  g_signal_new("scroll", ctl_types[C_SCROLL], G_SIGNAL_RUN_LAST, 0,
               g_signal_accumulator_true_handled, NULL, NULL, G_TYPE_BOOLEAN, 2,
               G_TYPE_DOUBLE, G_TYPE_DOUBLE);
  g_signal_new("begin", ctl_types[C_ZOOM], G_SIGNAL_RUN_LAST, 0, NULL, NULL,
               NULL, G_TYPE_NONE, 1, G_TYPE_POINTER);
  g_signal_new("scale-changed", ctl_types[C_ZOOM], G_SIGNAL_RUN_LAST, 0, NULL,
               NULL, NULL, G_TYPE_NONE, 1, G_TYPE_DOUBLE);
  GTypeInfo ai = {.class_size = sizeof(GApplicationClass),
                  .instance_size = sizeof(GtkApplication),
                  .class_init = app_class};
  app_type =
      g_type_register_static(G_TYPE_APPLICATION, "GtkApplication", &ai, 0);
}

gboolean gtk_init_check(void) {
  types();
  if (!wl_up())
    return FALSE;
  if (!tg_pango) {
    PangoFontMap *m = pango_cairo_font_map_get_default();
    pango_cairo_font_map_set_resolution((PangoCairoFontMap *)m, 96);
    tg_pango = pango_font_map_create_context(m);
    cairo_font_options_t *o = cairo_font_options_create();
    cairo_font_options_set_antialias(o, CAIRO_ANTIALIAS_GRAY);
    cairo_font_options_set_hint_style(o, CAIRO_HINT_STYLE_SLIGHT);
    cairo_font_options_set_hint_metrics(o, CAIRO_HINT_METRICS_ON);
    pango_cairo_context_set_font_options(tg_pango, o);
    cairo_font_options_destroy(o);
  }
  return TRUE;
}

void gtk_init(void) {
  if (!gtk_init_check()) {
    g_printerr("%s: this program needs a Wayland desktop\n",
               g_get_prgname() ? g_get_prgname() : "tinygtk");
    exit(1);
  }
}

GType gtk_widget_get_type(void) {
  types();
  return tg_types[0];
}
GType gtk_window_get_type(void) {
  types();
  return tg_types[K_WINDOW];
}
GType gtk_list_box_get_type(void) {
  types();
  return tg_types[K_LISTBOX];
}
GType gtk_list_box_row_get_type(void) {
  types();
  return tg_types[K_LISTROW];
}
GType gtk_flow_box_child_get_type(void) {
  types();
  return tg_types[K_FLOWCHILD];
}

GtkWidget *tg_new(int kind, const char *css) {
  types();
  GtkWidget *w = g_object_new(tg_types[kind], NULL);
  w->kind = (short)kind;
  if (css)
    gtk_widget_add_css_class(w, css);
  return w;
}

Win *tg_win(GtkWidget *w) {
  while (w && w->parent)
    w = w->parent;
  return w ? w->win : NULL;
}

GtkWidget *tg_ancestor(GtkWidget *w, int kind) {
  while (w && w->kind != kind)
    w = w->parent;
  return w;
}

gboolean tg_mapped(GtkWidget *w) {
  for (; w; w = w->parent) {
    if (!w->visible || !w->shown)
      return FALSE;
    if (!w->parent)
      return w->win && w->win->surf;
  }
  return FALSE;
}

gboolean tg_usable(GtkWidget *w) {
  for (GtkWidget *i = w; i; i = i->parent)
    if (!i->visible || !i->shown || !i->sensitive)
      return FALSE;
  return w != NULL;
}

void tg_abs(GtkWidget *w, int *x, int *y) {
  *x = *y = 0;
  for (; w && w->parent; w = w->parent)
    *x += w->x, *y += w->y;
}

void tg_damage(GtkWidget *w, int x, int y, int width, int height) {
  Win *win = tg_win(w);
  if (!win || !win->configured || width <= 0 || height <= 0)
    return;
  int x1 = x, y1 = y, x2 = x + width, y2 = y + height;
  for (GtkWidget *i = w; i; i = i->parent) {
    if (!i->visible || !i->shown)
      return;
    x1 = MAX(x1, 0), y1 = MAX(y1, 0), x2 = MIN(x2, i->w), y2 = MIN(y2, i->h);
    if (x1 >= x2 || y1 >= y2)
      return;
    if (i->parent)
      x1 += i->x, x2 += i->x, y1 += i->y, y2 += i->y;
  }
  cairo_rectangle_int_t r = {x1, y1, x2 - x1, y2 - y1};
  if (!win->damage)
    win->damage = cairo_region_create();
  cairo_region_union_rectangle(win->damage, &r);
  if (cairo_region_num_rectangles(win->damage) > 24) {
    cairo_region_get_extents(win->damage, &r);
    cairo_region_union_rectangle(win->damage, &r);
  }
  wl_queue(win);
}

void tg_draw(GtkWidget *w) { tg_damage(w, 0, 0, w->w, w->h); }

void tg_layout(GtkWidget *w) {
  Win *win = NULL;
  for (GtkWidget *i = w; i; i = i->parent) {
    i->mvalid = 0;
    i->expvalid = 0;
    win = i->win;
  }
  if (win && !win->need_layout) {
    win->need_layout = TRUE;
    wl_queue(win);
  }
}

static void invalidate(GtkWidget *w) {
  w->mvalid = 0;
  w->expvalid = 0;
  for (GtkWidget *c = w->first; c; c = c->next)
    invalidate(c);
}

void tg_attach(GtkWidget *parent, GtkWidget *c, GtkWidget *before) {
  if (!c || c->parent == parent)
    return;
  g_object_ref_sink(c);
  c->parent = parent;
  c->next = before;
  c->prev = before ? before->prev : parent->last;
  if (c->prev)
    c->prev->next = c;
  else
    parent->first = c;
  if (before)
    before->prev = c;
  else
    parent->last = c;
  tg_restyle(c);
  invalidate(c);
  c->w = c->h = 0;
  tg_layout(parent);
  if (tg_bound(c))
    tg_action_changed();
}

void tg_detach(GtkWidget *c) {
  GtkWidget *p = c->parent;
  if (!p)
    return;
  tg_draw(c);
  in_forget(c);
  if (c->prev)
    c->prev->next = c->next;
  else
    p->first = c->next;
  if (c->next)
    c->next->prev = c->prev;
  else
    p->last = c->prev;
  c->parent = c->prev = c->next = NULL;
  tg_layout(p);
  if (!c->destroyed && G_OBJECT(c)->ref_count == 1)
    g_object_run_dispose(G_OBJECT(c));
  g_object_unref(c);
}

gboolean tg_expand(GtkWidget *w, int o) {
  signed char set = o ? w->vexpand : w->hexpand;
  if (!w->visible || !w->shown)
    return FALSE;
  if (set >= 0)
    return set;
  if (!w->expvalid) {
    w->expvalid = 1;
    w->cexph = w->cexpv = 0;
    for (GtkWidget *c = w->first; c; c = c->next) {
      w->cexph |= tg_expand(c, 0);
      w->cexpv |= tg_expand(c, 1);
    }
  }
  return o ? w->cexpv : w->cexph;
}

void tg_measure(GtkWidget *w, int o, int f, int *min, int *nat) {
  int mn = 0, nt = 0;
  if (!w->visible) {
    *min = *nat = 0;
    return;
  }
  int m = o ? w->mt + w->mb : w->ms + w->me,
      om = o ? w->ms + w->me : w->mt + w->mb;
  if (f >= 0)
    f = MAX(0, f - om);
  if ((w->mvalid & (1u << o)) && w->mc[o].for_size == f) {
    *min = w->mc[o].min;
    *nat = w->mc[o].nat;
    return;
  }
  const Style *s = tg_style(w);
  int pad = (o ? s->pad[0] + s->pad[2] : s->pad[1] + s->pad[3]) + 2 * s->bw;
  int opad = (o ? s->pad[1] + s->pad[3] : s->pad[0] + s->pad[2]) + 2 * s->bw;
  int inner = f;
  if (f >= 0) {
    if (o && w->halign != GTK_ALIGN_FILL && f > 0) {
      int a, b;
      tg_measure(w, 0, -1, &a, &b);
      inner = MIN(inner, MAX(a, b) - om);
    }
    inner = MAX(0, inner - opad);
  }
  tg_measure_kind(w, o, inner, &mn, &nt);
  int css = o ? s->minh : s->minw, req = o ? w->reqh : w->reqw;
  mn = MAX(mn, css) + pad;
  nt = MAX(nt + pad, mn);
  if (req >= 0)
    mn = MAX(mn, req), nt = MAX(nt, req);
  w->mc[o].for_size = f;
  w->mc[o].min = *min = mn + m;
  w->mc[o].nat = *nat = nt + m;
  w->mvalid |= 1u << o;
}

void tg_allocate(GtkWidget *w, int x, int y, int width, int height) {
  if (!w->visible)
    return;
  x += w->ms;
  y += w->mt;
  width -= w->ms + w->me;
  height -= w->mt + w->mb;
  int mn, nt, mh = w->ms + w->me, mv = w->mt + w->mb;
  if (w->halign != GTK_ALIGN_FILL) {
    tg_measure(w, 0, -1, &mn, &nt);
    int n = MIN(width, nt - mh);
    x += w->halign == GTK_ALIGN_END      ? width - n
         : w->halign == GTK_ALIGN_CENTER ? (width - n) / 2
                                         : 0;
    width = n;
  }
  if (w->valign != GTK_ALIGN_FILL) {
    tg_measure(w, 1, width + mh, &mn, &nt);
    int n = MIN(height, nt - mv);
    y += w->valign == GTK_ALIGN_END      ? height - n
         : w->valign == GTK_ALIGN_CENTER ? (height - n) / 2
                                         : 0;
    height = n;
  }
  width = MAX(0, width);
  height = MAX(0, height);
  gboolean moved = x != w->x || y != w->y || width != w->w || height != w->h;
  if (moved) {
    tg_draw(w);
    w->x = x;
    w->y = y;
    w->w = width;
    w->h = height;
  }
  tg_allocate_kind(w, width, height);
  if (moved)
    tg_draw(w);
}

void tg_paint(GtkWidget *w, cairo_t *cr) {
  if (!w->visible || !w->shown || w->w <= 0 || w->h <= 0)
    return;
  double x1, y1, x2, y2, old = tg_alpha;
  cairo_clip_extents(cr, &x1, &y1, &x2, &y2);
  if (x2 <= w->x || y2 <= w->y || x1 >= w->x + w->w || y1 >= w->y + w->h)
    return;
  const Style *s = tg_style(w);
  cairo_save(cr);
  if (w->parent)
    cairo_translate(cr, w->x, w->y);
  tg_alpha *= s->opacity * w->opacity;
  if (tg_alpha > 0) {
    tg_box(cr, s, 0, 0, w->w, w->h);
    if (w->clip) {
      cairo_rectangle(cr, 0, 0, w->w, w->h);
      cairo_clip(cr);
    }
    tg_paint_kind(w, cr);
    Win *win = tg_win(w);
    if (win && win->focus == w && win->focus_visible && w->kind != K_ENTRY &&
        w->kind != K_TEXTVIEW && w->kind < K_LISTVIEW) {
      cairo_set_source_rgba(cr, 0.1, 0.8, 0.75, 1);
      cairo_set_line_width(cr, 1);
      tg_round(cr, .5, .5, w->w - 1, w->h - 1, s->radius);
      cairo_stroke(cr);
    }
  }
  tg_alpha = old;
  cairo_restore(cr);
}

void tg_state(GtkWidget *w, int bit, gboolean on) {
  int n = on ? w->state | bit : w->state & ~bit;
  if (n == w->state)
    return;
  w->state = (short)n;
  tg_restyle(w);
  tg_draw(w);
}

GtkWidget *tg_pick(GtkWidget *w, double x, double y) {
  if (!w->visible || !w->shown || x < 0 || y < 0 || x >= w->w || y >= w->h)
    return NULL;
  if (w->kind == K_COLUMNVIEW && ls_header_hit(w, y))
    return w;
  if (w->kind == K_SCROLLED && tg_bar_hit(w, x, y))
    return w;
  for (GtkWidget *c = w->last; c; c = c->prev) {
    GtkWidget *r = tg_pick(c, x - c->x, y - c->y);
    if (r)
      return r;
  }
  return w;
}

void tg_show_child(GtkWidget *w, gboolean on) {
  if (w->shown == (on != 0))
    return;
  if (!on) {
    tg_draw(w);
    in_forget(w);
  }
  w->shown = on != 0;
  w->w = w->h = 0;
  tg_layout(w);
}

void gtk_widget_set_visible(GtkWidget *w, gboolean on) {
  on = on != 0;
  if (w->kind == K_WINDOW) {
    if (on)
      gtk_window_present(w);
    else if (w->win->surf) {
      wl_hide(w->win);
      g_signal_emit_by_name(w, "hide");
    }
    return;
  }
  if (w->visible == on)
    return;
  if (!on) {
    tg_draw(w);
    in_forget(w);
  }
  w->visible = on;
  w->w = w->h = 0;
  invalidate(w);
  tg_layout(w);
  g_object_notify_by_pspec(G_OBJECT(w), props[P_VISIBLE]);
  if (!on)
    g_signal_emit_by_name(w, "hide");
}

void gtk_widget_set_sensitive(GtkWidget *w, gboolean on) {
  on = on != 0;
  if (w->sensitive == on)
    return;
  w->sensitive = on;
  Win *win = tg_win(w);
  if (!on && win)
    for (GtkWidget *i = win->focus; i; i = i->parent)
      if (i == w) {
        tg_focus(win, NULL, FALSE);
        break;
      }
  tg_restyle(w);
  tg_draw(w);
  g_object_notify_by_pspec(G_OBJECT(w), props[P_SENSITIVE]);
}

static int class_index(GtkWidget *w, const char *n) {
  for (guint i = 0; w->classes && i < w->classes->len; i++)
    if (w->classes->pdata[i] == n)
      return (int)i;
  return -1;
}

void gtk_widget_add_css_class(GtkWidget *w, const char *name) {
  name = g_intern_string(name);
  if (class_index(w, name) >= 0)
    return;
  if (!w->classes)
    w->classes = g_ptr_array_new();
  g_ptr_array_add(w->classes, (gpointer)name);
  if (w->parent || w->win) {
    tg_restyle(w);
    invalidate(w);
    tg_draw(w);
    tg_layout(w);
  }
}

void gtk_widget_remove_css_class(GtkWidget *w, const char *name) {
  int i = class_index(w, g_intern_string(name));
  if (i < 0)
    return;
  g_ptr_array_remove_index(w->classes, (guint)i);
  tg_restyle(w);
  invalidate(w);
  tg_draw(w);
  tg_layout(w);
}

gboolean gtk_widget_has_css_class(GtkWidget *w, const char *name) {
  return class_index(w, g_intern_string(name)) >= 0;
}

gboolean gtk_widget_compute_point(GtkWidget *w, GtkWidget *t,
                                  const graphene_point_t *in,
                                  graphene_point_t *out) {
  int a, b, c, d;
  if (tg_win(w) != tg_win(t))
    return FALSE;
  tg_abs(w, &a, &b);
  tg_abs(t, &c, &d);
  *out = (graphene_point_t){in->x + (float)(a - c), in->y + (float)(b - d)};
  return TRUE;
}

gboolean gtk_widget_compute_bounds(GtkWidget *w, GtkWidget *t,
                                   graphene_rect_t *r) {
  if (!gtk_widget_compute_point(w, t, &(graphene_point_t){0, 0}, &r->origin))
    return FALSE;
  r->size = (graphene_size_t){(float)w->w, (float)w->h};
  return TRUE;
}

GtkWidget *gtk_widget_get_ancestor(GtkWidget *w, GType t) {
  while (w && !g_type_is_a(G_OBJECT_TYPE(w), t))
    w = w->parent;
  return w;
}

GtkWidget *gtk_widget_pick(GtkWidget *w, double x, double y, GtkPickFlags f) {
  (void)f;
  return tg_pick(w, x, y);
}
gboolean gtk_widget_get_child_visible(GtkWidget *w) { return w->shown; }
GtkWidget *gtk_widget_get_first_child(GtkWidget *w) { return w->first; }
GtkWidget *gtk_widget_get_last_child(GtkWidget *w) { return w->last; }
GtkWidget *gtk_widget_get_next_sibling(GtkWidget *w) { return w->next; }
GtkWidget *gtk_widget_get_prev_sibling(GtkWidget *w) { return w->prev; }
GtkWidget *gtk_widget_get_parent(GtkWidget *w) { return w->parent; }
GtkRoot *gtk_widget_get_root(GtkWidget *w) {
  while (w->parent)
    w = w->parent;
  while (w && w->kind == K_POPOVER && w->win && w->win->transient) {
    w = w->win->transient;
    while (w->parent)
      w = w->parent;
  }
  return w && w->win ? w : NULL;
}
gboolean gtk_widget_get_visible(GtkWidget *w) {
  return w->win ? w->win->surf != NULL : w->visible;
}
gboolean gtk_widget_get_sensitive(GtkWidget *w) { return w->sensitive; }
gboolean gtk_widget_get_mapped(GtkWidget *w) { return tg_mapped(w); }
gboolean gtk_widget_has_focus(GtkWidget *w) {
  Win *n = tg_win(w);
  return n && n->focus == w;
}
int gtk_widget_get_width(GtkWidget *w) { return w->win ? w->win->ww : w->w; }
int gtk_widget_get_height(GtkWidget *w) { return w->win ? w->win->wh : w->h; }
void gtk_widget_get_color(GtkWidget *w, GdkRGBA *c) { *c = tg_style(w)->color; }
void gtk_widget_queue_draw(GtkWidget *w) { tg_draw(w); }
void gtk_widget_queue_resize(GtkWidget *w) { tg_layout(w); }
void gtk_widget_set_focusable(GtkWidget *w, gboolean on) {
  w->focusable = on != 0;
}
#define SETTER(name, type, field)                                              \
  void gtk_widget_set_##name(GtkWidget *w, type v) {                           \
    if (w->field != v) {                                                       \
      w->field = v;                                                            \
      tg_layout(w);                                                            \
    }                                                                          \
  }
void gtk_widget_set_halign(GtkWidget *w, GtkAlign a) {
  w->halign = (unsigned char)a;
  tg_layout(w);
}
void gtk_widget_set_valign(GtkWidget *w, GtkAlign a) {
  w->valign = (unsigned char)a;
  tg_layout(w);
}
void gtk_widget_set_hexpand(GtkWidget *w, gboolean on) {
  w->hexpand = on != 0;
  tg_layout(w);
}
void gtk_widget_set_vexpand(GtkWidget *w, gboolean on) {
  w->vexpand = on != 0;
  tg_layout(w);
}
SETTER(margin_top, int, mt)
SETTER(margin_bottom, int, mb)
SETTER(margin_start, int, ms)
SETTER(margin_end, int, me)
void gtk_widget_set_opacity(GtkWidget *w, double o) {
  if (w->opacity != o) {
    w->opacity = o;
    tg_draw(w);
  }
}
void gtk_widget_set_size_request(GtkWidget *w, int a, int b) {
  if (w->reqw != a || w->reqh != b) {
    w->reqw = a;
    w->reqh = b;
    tg_layout(w);
  }
}
void gtk_widget_set_tooltip_text(GtkWidget *w, const char *t) {
  g_free(w->tooltip);
  w->tooltip = t && *t ? g_strdup(t) : NULL;
}
void gtk_widget_measure(GtkWidget *w, GtkOrientation o, int f, int *min,
                        int *nat, int *a, int *b) {
  int m, n;
  tg_measure(w, (int)o, f, &m, &n);
  if (min)
    *min = m;
  if (nat)
    *nat = n;
  if (a)
    *a = -1;
  if (b)
    *b = -1;
}

void gtk_widget_set_parent(GtkWidget *w, GtkWidget *p) {
  if (w->kind == K_POPOVER)
    tg_adopt(w, p);
  else
    tg_attach(p, w, NULL);
}

void gtk_widget_unparent(GtkWidget *w) {
  if (w->kind != K_POPOVER) {
    tg_detach(w);
    return;
  }
  if (w->win->transient) {
    g_object_remove_weak_pointer(G_OBJECT(w->win->transient),
                                 (gpointer *)&w->win->transient);
    w->win->transient = NULL;
    if (w->win->surf)
      wl_hide(w->win);
    g_object_run_dispose(G_OBJECT(w));
    g_object_unref(w);
  }
}

void tg_adopt(GtkWidget *w, GtkWidget *anchor) {
  g_object_ref_sink(w);
  w->win->transient = anchor;
  g_object_add_weak_pointer(G_OBJECT(anchor), (gpointer *)&w->win->transient);
}

void tg_track(GtkWidget *w) {
  if (!g_slist_find(actioned, w))
    actioned = g_slist_prepend(actioned, w);
  tg_action_changed();
}

void tg_unlist(GtkWidget *w) { actioned = g_slist_remove(actioned, w); }

static gboolean refresh_actions(gpointer d) {
  (void)d;
  action_idle = 0;
  for (GSList *l = actioned; l; l = l->next) {
    GtkWidget *w = l->data;
    Button *b = w->p;
    gboolean en = FALSE;
    GVariant *st = NULL;
    if (!b->action)
      continue;
    if (tg_action_state(w, b->action, &en, &st)) {
      gtk_widget_set_sensitive(w, en);
      if (st) {
        gboolean on = b->target
                          ? g_variant_equal(st, b->target)
                          : g_variant_is_of_type(st, G_VARIANT_TYPE_BOOLEAN) &&
                                g_variant_get_boolean(st);
        b->active = on;
        tg_state(w, S_CHECKED, on);
        tg_draw(w);
        g_variant_unref(st);
      }
    } else if (tg_win(w))
      gtk_widget_set_sensitive(w, FALSE);
  }
  return G_SOURCE_REMOVE;
}

void tg_action_changed(void) {
  if (!action_idle && actioned)
    action_idle =
        g_idle_add_full(G_PRIORITY_HIGH_IDLE, refresh_actions, NULL, NULL);
}

static GActionGroup *own_group(GtkWidget *w, const char **name) {
  const char *dot = strchr(*name, '.');
  GActionGroup *g = NULL;
  if (!dot)
    return NULL;
  char *key = g_strdup_printf("tg-group-%.*s", (int)(dot - *name), *name);
  while (w && !(g = g_object_get_data(G_OBJECT(w), key)))
    w = w->parent ? w->parent : w->win ? w->win->transient : NULL;
  g_free(key);
  if (g)
    *name = dot + 1;
  return g;
}

static GActionGroup *group_for(GtkWidget *w, const char **name) {
  GActionGroup *own = own_group(w, name);
  if (own)
    return own;
  Win *win = tg_win(w);
  while (win && win->w->kind == K_POPOVER)
    win = win->transient ? tg_win(win->transient) : NULL;
  if (g_str_has_prefix(*name, "app.")) {
    *name += 4;
    GApplication *a = g_application_get_default();
    return a ? G_ACTION_GROUP(a) : NULL;
  }
  if (g_str_has_prefix(*name, "win.") && win) {
    *name += 4;
    return G_ACTION_GROUP(acts(win->w));
  }
  return NULL;
}

gboolean tg_action_state(GtkWidget *w, const char *name, gboolean *en,
                         GVariant **st) {
  if (!strcmp(name, "window.close")) {
    *en = TRUE;
    *st = NULL;
    return TRUE;
  }
  GActionGroup *g = group_for(w, &name);
  return g && g_action_group_query_action(g, name, en, NULL, NULL, NULL, st);
}

gboolean tg_action(GtkWidget *w, const char *name, GVariant *target) {
  if (!strcmp(name, "window.close")) {
    GtkRoot *r = gtk_widget_get_root(w);
    if (r)
      gtk_window_close(r);
    return TRUE;
  }
  GActionGroup *g = group_for(w, &name);
  gboolean en = FALSE;
  if (!g ||
      !g_action_group_query_action(g, name, &en, NULL, NULL, NULL, NULL) || !en)
    return FALSE;
  g_action_group_activate_action(g, name, target);
  return TRUE;
}

static GtkEventController *ctl(int type) {
  types();
  GtkEventController *c = g_object_new(ctl_types[type], NULL);
  c->type = type;
  c->phase = GTK_PHASE_BUBBLE;
  c->button = 1;
  return c;
}
GtkEventController *gtk_event_controller_key_new(void) { return ctl(C_KEY); }
GtkEventController *gtk_event_controller_focus_new(void) {
  return ctl(C_FOCUS);
}
GtkEventController *gtk_event_controller_motion_new(void) {
  return ctl(C_MOTION);
}
GtkEventController *gtk_shortcut_controller_new(void) {
  return ctl(C_SHORTCUT);
}
GtkGesture *gtk_gesture_click_new(void) { return ctl(C_CLICK); }
GtkGesture *gtk_gesture_zoom_new(void) { return ctl(C_ZOOM); }
GtkEventController *
gtk_event_controller_scroll_new(GtkEventControllerScrollFlags f) {
  GtkEventController *c = ctl(C_SCROLL);
  c->actions = (int)f;
  return c;
}
GtkDragSource *gtk_drag_source_new(void) { return ctl(C_DRAG); }
GtkDropTarget *gtk_drop_target_new(GType t, GdkDragAction a) {
  GtkEventController *c = ctl(C_DROP);
  c->drop = t;
  c->actions = (int)a;
  return c;
}
void gtk_drag_source_set_actions(GtkDragSource *s, GdkDragAction a) {
  s->actions = (int)a;
}
GdkModifierType
gtk_event_controller_get_current_event_state(GtkEventController *c) {
  return (GdkModifierType)c->state;
}
GtkWidget *gtk_event_controller_get_widget(GtkEventController *c) {
  return c->w;
}
void gtk_event_controller_set_propagation_phase(GtkEventController *c,
                                                GtkPropagationPhase p) {
  c->phase = (int)p;
}
void gtk_gesture_single_set_button(GtkGestureSingle *g, guint b) {
  g->button = b;
}
gboolean gtk_gesture_set_state(GtkGesture *g, GtkEventSequenceState s) {
  g->claimed = s == GTK_EVENT_SEQUENCE_CLAIMED;
  return TRUE;
}
void gtk_widget_add_controller(GtkWidget *w, GtkEventController *c) {
  c->w = w;
  w->controllers = g_slist_append(w->controllers, c);
}
void gtk_widget_remove_controller(GtkWidget *w, GtkEventController *c) {
  if (c->w != w)
    return;
  c->w = NULL;
  w->controllers = g_slist_remove(w->controllers, c);
  g_object_unref(c);
}

GtkShortcutTrigger *gtk_shortcut_trigger_parse_string(const char *s) {
  GtkShortcutTrigger *t = g_new0(GtkShortcutTrigger, 1);
  char **v = g_strsplit(s, "|", 6);
  for (char **i = v; *i; i++) {
    guint m = 0;
    char *p = *i;
    while (*p == '<') {
      char *e = strchr(p, '>');
      if (!e)
        break;
      *e = 0;
      m |= !g_ascii_strcasecmp(p + 1, "shift")   ? GDK_SHIFT_MASK
           : !g_ascii_strcasecmp(p + 1, "alt")   ? GDK_ALT_MASK
           : !g_ascii_strcasecmp(p + 1, "super") ? GDK_SUPER_MASK
                                                 : GDK_CONTROL_MASK;
      p = e + 1;
    }
    guint k = xkb_keysym_from_name(p, 0);
    if (k == XKB_KEY_NoSymbol)
      k = xkb_keysym_from_name(p, XKB_KEYSYM_CASE_INSENSITIVE);
    if (k != XKB_KEY_NoSymbol) {
      t->alt[t->n].key = k;
      t->alt[t->n++].mods = m;
    }
  }
  g_strfreev(v);
  return t;
}

GtkShortcutTrigger *gtk_keyval_trigger_new(guint k, GdkModifierType m) {
  GtkShortcutTrigger *t = g_new0(GtkShortcutTrigger, 1);
  t->n = 1;
  t->alt[0].key = k;
  t->alt[0].mods = m;
  return t;
}

GtkShortcutAction *gtk_named_action_new(const char *n) {
  GtkShortcutAction *a = g_new0(GtkShortcutAction, 1);
  a->name = g_strdup(n);
  return a;
}

GtkShortcut *gtk_shortcut_new(GtkShortcutTrigger *t, GtkShortcutAction *a) {
  GtkShortcut *s = g_new0(GtkShortcut, 1);
  s->t = t;
  s->a = a;
  return s;
}

void gtk_shortcut_controller_add_shortcut(GtkShortcutController *c,
                                          GtkShortcut *s) {
  c->shortcuts = g_slist_append(c->shortcuts, s);
}

static gboolean trigger(const GtkShortcutTrigger *t, guint key, guint mods) {
  const guint all =
      GDK_SHIFT_MASK | GDK_CONTROL_MASK | GDK_ALT_MASK | GDK_SUPER_MASK;
  guint low = xkb_keysym_to_lower(key);
  for (int i = 0; t && i < t->n; i++) {
    guint k = xkb_keysym_to_lower(t->alt[i].key), m = t->alt[i].mods;
    if (k != low && !(k == XKB_KEY_Return && low == XKB_KEY_KP_Enter))
      continue;
    if ((mods & all) == m)
      return TRUE;
    if (!(m & GDK_SHIFT_MASK) && (mods & all) == (m | GDK_SHIFT_MASK) &&
        xkb_keysym_to_upper(k) == k && k < 256 && k > 32)
      return TRUE;
  }
  return FALSE;
}

GtkApplication *gtk_application_new(const char *id, GApplicationFlags f) {
  types();
  return g_object_new(app_type, "application-id", id, "flags", f, NULL);
}

typedef struct {
  char *action;
  GtkShortcutTrigger *t;
} Accel;

void gtk_application_set_accels_for_action(GtkApplication *a,
                                           const char *action,
                                           const char *const *accels) {
  for (; *accels; accels++) {
    Accel *x = g_new(Accel, 1);
    x->action = g_strdup(action);
    x->t = gtk_shortcut_trigger_parse_string(*accels);
    a->accels = g_slist_append(a->accels, x);
  }
}

GtkWindow *gtk_application_get_active_window(GtkApplication *a) {
  return a->windows ? a->windows->data : NULL;
}

GtkWidget *gtk_window_new(void) {
  gtk_init();
  GtkWidget *w = tg_new(K_WINDOW, NULL);
  g_object_ref_sink(w);
  Win *n = w->win = g_new0(Win, 1);
  n->w = w;
  n->resizable = TRUE;
  n->dw = n->dh = -1;
  n->scale = 1;
  tg_style(w);
  if (tg_small)
    gtk_widget_add_css_class(w, "tiny");
  tg_restyle(w);
  return w;
}

GtkWidget *gtk_application_window_new(GtkApplication *a) {
  GtkWidget *w = gtk_window_new();
  gtk_application_add_window(a, w);
  return w;
}

void gtk_application_add_window(GtkApplication *a, GtkWindow *w) {
  if (w->win->app)
    return;
  w->win->app = a;
  a->windows = g_slist_prepend(a->windows, w);
  g_application_hold(G_APPLICATION(a));
}

void gtk_window_destroy(GtkWindow *w) {
  Win *n = w->win;
  if (n->closing)
    return;
  n->closing = TRUE;
  wl_hide(n);
  g_object_run_dispose(G_OBJECT(w));
  if (n->app) {
    n->app->windows = g_slist_remove(n->app->windows, w);
    g_application_release(G_APPLICATION(n->app));
    n->app = NULL;
  }
  g_object_unref(w);
}

void gtk_window_close(GtkWindow *w) {
  gboolean stop = FALSE;
  if (w->win->closing || !w->win->surf)
    return;
  g_object_ref(w);
  g_signal_emit_by_name(w, "close-request", &stop);
  if (!stop && !w->win->closing)
    gtk_window_destroy(w);
  g_object_unref(w);
}

static GtkWidget *first_focus(GtkWidget *w) {
  if (!w->visible || !w->shown || !w->sensitive)
    return NULL;
  if (w->focusable && w->kind != K_SCROLLED)
    return w;
  for (GtkWidget *c = w->first; c; c = c->next) {
    GtkWidget *r = first_focus(c);
    if (r)
      return r;
  }
  return NULL;
}

static void waiting(GtkWidget *w, guint id, GPtrArray *a) {
  if (g_signal_has_handler_pending(w, id, 0, TRUE))
    g_ptr_array_add(a, g_object_ref(w));
  for (GtkWidget *c = w->first; c; c = c->next)
    waiting(c, id, a);
}
static void tell(GtkWidget *w, const char *name) {
  GPtrArray *a = g_ptr_array_new_with_free_func(g_object_unref);
  guint id = g_signal_lookup(name, tg_types[0]);
  waiting(w, id, a);
  for (guint i = 0; i < a->len; i++)
    g_signal_emit(a->pdata[i], id, 0);
  g_ptr_array_unref(a);
}

void gtk_window_present(GtkWindow *w) {
  Win *n = w->win;
  if (n->surf)
    return;
  w->visible = 1;
  invalidate(w);
  wl_show(n);
  tell(w, "realize");
  if (!n->focus && n->child)
    tg_focus(n, first_focus(n->child), FALSE);
  tg_action_changed();
  tell(w, "map");
}

void gtk_window_set_child(GtkWindow *w, GtkWidget *c) {
  if (w->win->child)
    tg_detach(w->win->child);
  w->win->child = c;
  if (c)
    tg_attach(w, c, NULL);
}

void gtk_window_set_titlebar(GtkWindow *w, GtkWidget *b) {
  w->win->titlebar = b;
  tg_attach(w, b, w->first);
  tg_bar_buttons(b);
}

void gtk_window_set_title(GtkWindow *w, const char *t) {
  if (!g_strcmp0(t, w->win->title))
    return;
  g_free(w->win->title);
  w->win->title = g_strdup(t);
  wl_title(w->win);
  if (w->win->titlebar)
    tg_layout(w->win->titlebar), tg_draw(w->win->titlebar);
}

gboolean gtk_window_is_active(GtkWindow *w) { return w->win->active; }
void gtk_window_set_default_size(GtkWindow *w, int a, int b) {
  w->win->dw = a;
  w->win->dh = b;
}
void gtk_window_set_default_widget(GtkWindow *w, GtkWidget *d) {
  w->win->defw = d;
}
void gtk_window_set_focus(GtkWindow *w, GtkWidget *f) {
  tg_focus(w->win, f, FALSE);
}
void gtk_window_set_icon_name(GtkWindow *w, const char *n) { (void)w, (void)n; }
void gtk_window_set_modal(GtkWindow *w, gboolean on) { w->win->modal = on; }
void gtk_window_set_resizable(GtkWindow *w, gboolean on) {
  w->win->resizable = on;
}
void gtk_window_set_transient_for(GtkWindow *w, GtkWindow *p) {
  if (w->win->transient)
    g_object_remove_weak_pointer(G_OBJECT(w->win->transient),
                                 (gpointer *)&w->win->transient);
  w->win->transient = p;
  if (p)
    g_object_add_weak_pointer(G_OBJECT(p), (gpointer *)&w->win->transient);
}
void gtk_window_fullscreen(GtkWindow *w) {
  w->win->maximized = 2;
  wl_max(w->win, 2);
}
void gtk_window_unfullscreen(GtkWindow *w) {
  w->win->maximized = 0;
  wl_max(w->win, -1);
}
void gtk_window_set_decorated(GtkWindow *w, gboolean on) { (void)w, (void)on; }
GtkWidget *gtk_root_get_focus(GtkRoot *w) { return w->win->focus; }
void gtk_window_maximize(GtkWindow *w) {
  w->win->maximized = 1;
  wl_max(w->win, 1);
}
void gtk_window_minimize(GtkWindow *w) {
  wl_min(w->win);
}

static gboolean inside(GtkWidget *w, GtkWidget *in) {
  for (; w; w = w->parent)
    if (w == in)
      return TRUE;
  return FALSE;
}

void tg_focus(Win *win, GtkWidget *w, gboolean visible) {
  GtkWidget *old = win->focus;
  if (win->focus_visible != visible && w)
    tg_draw(w);
  win->focus_visible = visible;
  if (old == w)
    return;
  win->focus = w;
  if (old) {
    tg_state(old, S_FOCUS, FALSE);
    tg_draw(old);
    ed_focus(old, FALSE);
    ls_focus(old, FALSE);
  }
  if (w) {
    tg_state(w, S_FOCUS, TRUE);
    tg_draw(w);
    ed_focus(w, TRUE);
    ls_focus(w, TRUE);
    if (visible)
      tg_scroll_to(w, 0, 0, w->w, w->h);
  }
  for (GtkWidget *i = old; i; i = i->parent)
    if (!inside(w, i))
      for (GSList *l = i->controllers; l; l = l->next)
        if (((GtkEventController *)l->data)->type == C_FOCUS)
          g_signal_emit_by_name(l->data, "leave");
  for (GtkWidget *i = w; i; i = i->parent)
    if (!inside(old, i))
      for (GSList *l = i->controllers; l; l = l->next)
        if (((GtkEventController *)l->data)->type == C_FOCUS)
          g_signal_emit_by_name(l->data, "enter");
}

gboolean gtk_widget_grab_focus(GtkWidget *w) {
  return GTK_WIDGET_GET_CLASS(w)->grab_focus(w);
}

static gboolean real_grab(GtkWidget *w) {
  Win *win = tg_win(w);
  GtkWidget *t = w->focusable ? w : first_focus(w);
  if (!win || !t)
    return FALSE;
  tg_focus(win, t, win->focus_visible);
  return TRUE;
}

static void collect(GtkWidget *w, GPtrArray *a) {
  if (!w->visible || !w->shown || !w->sensitive ||
      (w->win && w->kind == K_POPOVER && w->parent))
    return;
  if (w->focusable && w->kind != K_SCROLLED) {
    gboolean ok = TRUE;
    if (w->kind == K_LISTROW && w->parent && w->parent->kind == K_LISTBOX) {
      ListB *l = w->parent->p;
      GtkWidget *cur = l->cursor && tg_usable(l->cursor) ? l->cursor
                       : l->sel && tg_usable(l->sel)     ? l->sel
                                                         : NULL;
      if (!cur)
        for (cur = w->parent->first; cur && !(tg_usable(cur) && cur->focusable);
             cur = cur->next)
          ;
      Win *n = tg_win(w);
      ok = w == cur || (n && n->focus == w);
    }
    if (ok)
      g_ptr_array_add(a, w);
  }
  for (GtkWidget *c = w->first; c; c = c->next)
    collect(c, a);
}

gboolean tg_focus_move(Win *win, int dir) {
  GPtrArray *a = g_ptr_array_new();
  GtkWidget *best = NULL;
  collect(win->w, a);
  guint at = 0;
  gboolean have = win->focus && g_ptr_array_find(a, win->focus, &at);
  if (a->len &&
      (dir == GTK_DIR_TAB_FORWARD || dir == GTK_DIR_TAB_BACKWARD || !have))
    best =
        a->pdata[!have ? (dir == GTK_DIR_TAB_BACKWARD ? a->len - 1 : 0)
                       : (at + (dir == GTK_DIR_TAB_BACKWARD ? a->len - 1 : 1)) %
                             a->len];
  else if (a->len) {
    int fx, fy;
    double score = 1e9;
    tg_abs(win->focus, &fx, &fy);
    double cx = fx + win->focus->w / 2.0, cy = fy + win->focus->h / 2.0;
    for (guint i = 0; i < a->len; i++) {
      GtkWidget *w = a->pdata[i];
      int x, y;
      if (w == win->focus || inside(w, win->focus) || inside(win->focus, w))
        continue;
      tg_abs(w, &x, &y);
      double dx = x + w->w / 2.0 - cx, dy = y + w->h / 2.0 - cy, along, across;
      if (dir == GTK_DIR_UP || dir == GTK_DIR_DOWN) {
        along =
            dir == GTK_DIR_DOWN ? y - (fy + win->focus->h) : fy - (y + w->h);
        across = MAX(0, MAX(x - (fx + win->focus->w), fx - (x + w->w))) * 3 +
                 fabs(dx) / 8;
      } else {
        along =
            dir == GTK_DIR_RIGHT ? x - (fx + win->focus->w) : fx - (x + w->w);
        across = MAX(0, MAX(y - (fy + win->focus->h), fy - (y + w->h))) * 6 +
                 fabs(dy) / 8;
        if (across > 200)
          continue;
      }
      if (along < -4)
        continue;
      if (along + across < score) {
        score = along + across;
        best = w;
      }
    }
  }
  g_ptr_array_free(a, TRUE);
  if (!best || best == win->focus)
    return FALSE;
  tg_focus(win, best, TRUE);
  return TRUE;
}

gboolean gtk_widget_child_focus(GtkWidget *w, GtkDirectionType d) {
  Win *n = tg_win(w);
  return n && tg_focus_move(n, (int)d);
}

void in_forget(GtkWidget *w) {
  Win *n = tg_win(w);
  if (!n)
    return;
  if (inside(n->hover, w)) {
    for (GtkWidget *i = n->hover; i; i = i->parent)
      tg_state(i, S_HOVER | S_ACTIVE, FALSE);
    n->hover = NULL;
  }
  if (inside(n->grab, w))
    n->grab = NULL;
  if (inside(n->defw, w))
    n->defw = NULL;
  if (inside(n->focus, w))
    tg_focus(n, NULL, n->focus_visible);
  if (n->child == w)
    n->child = NULL;
  if (n->titlebar == w)
    n->titlebar = NULL;
}

static struct {
  guint timer;
  GtkWidget *w, *pop;
  double x, y;
} tip;

static void tip_hide(void) {
  g_clear_handle_id(&tip.timer, g_source_remove);
  if (tip.w)
    g_object_remove_weak_pointer(G_OBJECT(tip.w), (gpointer *)&tip.w);
  tip.w = NULL;
  if (tip.pop) {
    GtkWidget *p = tip.pop;
    tip.pop = NULL;
    wl_hide(p->win);
    g_object_run_dispose(G_OBJECT(p));
    g_object_unref(p);
  }
}

static gboolean tip_show(gpointer d) {
  (void)d;
  tip.timer = 0;
  if (!tip.w || tip.pop || !tg_mapped(tip.w))
    return G_SOURCE_REMOVE;
  int x, y;
  tg_abs(tip.w, &x, &y);
  GdkRectangle area = {0, 0, tip.w->w, tip.w->h};
  GtkWidget *l = NULL;
  if (tip.w->hastip) {
    GtkTooltip *t = tg_tooltip();
    gboolean ok = FALSE;
    g_signal_emit_by_name(tip.w, "query-tooltip", (int)(tip.x - x),
                          (int)(tip.y - y), FALSE, t, &ok);
    if (ok)
      l = t->child ? t->child : gtk_label_new(t->text);
    if (l)
      g_object_ref_sink(l);
    if (t->has)
      area = t->area;
    g_object_unref(t);
  } else if (tip.w->tooltip)
    l = g_object_ref_sink(gtk_label_new(tip.w->tooltip));
  if (!l || !tip.w || l->parent)
    return G_SOURCE_REMOVE;
  GtkWidget *p = tip.pop = gtk_popover_menu_new_from_model(NULL);
  if (l->kind == K_LABEL) {
    gtk_label_set_wrap(l, TRUE);
    gtk_label_set_max_width_chars(l, 50);
  }
  g_object_ref_sink(p);
  gtk_widget_add_css_class(p, "tooltip");
  tg_attach(p, l, NULL);
  g_object_unref(l);
  p->win->auto_hide = FALSE;
  GtkWidget *top = tip.w;
  while (top->parent)
    top = top->parent;
  p->win->transient = top;
  g_object_add_weak_pointer(G_OBJECT(top), (gpointer *)&p->win->transient);
  p->win->px = x + area.x, p->win->py = y + area.y, p->win->pw = area.width,
  p->win->ph = area.height + 2;
  wl_show(p->win);
  return G_SOURCE_REMOVE;
}

static void tip_arm(GtkWidget *w, double x, double y) {
  while (w && !w->tooltip && !w->hastip)
    w = w->parent;
  if (w == tip.w && (!w || !w->hastip || (x == tip.x && y == tip.y)))
    return;
  tip_hide();
  if (!w)
    return;
  tip.w = w;
  tip.x = x, tip.y = y;
  g_object_add_weak_pointer(G_OBJECT(w), (gpointer *)&tip.w);
  tip.timer = g_timeout_add(600, tip_show, NULL);
}

void gtk_widget_set_has_tooltip(GtkWidget *w, gboolean on) {
  w->hastip = on != 0;
}
void gtk_widget_trigger_tooltip_query(GtkWidget *w) {
  if (tip.w != w || tip.pop)
    return;
  g_clear_handle_id(&tip.timer, g_source_remove);
  tip_show(NULL);
}

static const char *cursor_of(GtkWidget *w) {
  if (w && tg_usable(w) &&
      (w->kind == K_ENTRY || w->kind == K_TEXTVIEW ||
       (w->kind == K_LABEL && ((Label *)w->p)->selectable)))
    return "text";
  for (; w; w = w->parent) {
    const char *s = g_object_get_data(G_OBJECT(w), "tg-cursor");
    if (s)
      return s;
  }
  return "default";
}
void gtk_widget_set_cursor_from_name(GtkWidget *w, const char *name) {
  Win *n = tg_win(w);
  g_object_set_data(G_OBJECT(w), "tg-cursor",
                    (gpointer)g_intern_string(name));
  if (n && n->hover && inside(n->hover, w))
    wl_cursor(cursor_of(n->hover));
}

static gboolean hovers(GtkWidget *w) {
  switch (w->kind) {
  case K_BUTTON:
  case K_TOGGLE:
  case K_CHECK:
  case K_MENUBUTTON:
  case K_DROPDOWN:
  case K_LISTROW:
  case K_FLOWCHILD:
  case K_ROW:
  case K_SWITCH:
    return w->kind != K_LISTROW || !((RowP *)w->p)->noactivate;
  }
  return FALSE;
}

static void hover(Win *n, GtkWidget *t) {
  GtkWidget *old = n->hover;
  if (old == t)
    return;
  n->hover = t;
  for (GtkWidget *i = old; i; i = i->parent)
    if (!inside(t, i)) {
      if (hovers(i))
        tg_state(i, S_HOVER, FALSE);
      for (GSList *l = i->controllers; l; l = l->next)
        if (((GtkEventController *)l->data)->type == C_MOTION)
          g_signal_emit_by_name(l->data, "leave");
    }
  for (GtkWidget *i = t; i; i = i->parent)
    if (!inside(old, i) && hovers(i))
      tg_state(i, S_HOVER, TRUE);
  wl_cursor(cursor_of(t));
}

static gboolean blocked(Win *n) {
  for (Win *i = tg_wins; i; i = i->next)
    if (i != n && i->modal && i->transient && tg_win(i->transient) == n)
      return TRUE;
  return FALSE;
}

static Win *popup_of(Win *n) {
  for (Win *i = tg_wins; i; i = i->next)
    if (i->popup && i->auto_hide && i->transient && tg_win(i->transient) == n)
      return i;
  return NULL;
}

static struct {
  GtkWidget *w;
  GtkEventController *c;
  double x, y;
  Win *win;
  guint32 t;
  int n, b;
  double cx, cy;
  GtkWidget *cw, *hold;
  GSList *held;
} drag;

static void let_go(void) {
  g_slist_free_full(g_steal_pointer(&drag.held), g_object_unref);
  g_clear_object(&drag.hold);
}
static void released(Win *n, double x, double y, int button, guint mods) {
  GSList *held = g_steal_pointer(&drag.held);
  let_go();
  for (GSList *l = held; l; l = l->next) {
    GtkEventController *c = l->data;
    int ax, ay;
    if (!c->w || tg_win(c->w) != n || c->cur != (guint)button)
      continue;
    tg_abs(c->w, &ax, &ay);
    c->state = mods | tg_event.state;
    g_signal_emit_by_name(c, "released", drag.n, x - ax, y - ay);
  }
  g_slist_free_full(held, g_object_unref);
}

void in_enter(Win *n, double x, double y) { in_motion(n, x, y); }

void in_leave(Win *n) {
  tip_hide();
  let_go();
  if (!n->grab)
    hover(n, NULL);
}

void in_motion(Win *n, double x, double y) {
  if (blocked(n))
    return;
  if (drag.c && drag.win == n && fabs(x - drag.x) + fabs(y - drag.y) > 8) {
    GtkEventController *c = drag.c;
    GdkContentProvider *p = NULL;
    int ax, ay;
    drag.c = NULL;
    if (c->w) {
      tg_abs(c->w, &ax, &ay);
      g_signal_emit_by_name(c, "prepare", drag.x - ax, drag.y - ay, &p);
    }
    if (p) {
      GdkFileList *fl = G_VALUE_HOLDS(&p->v, GDK_TYPE_FILE_LIST)
                            ? g_value_get_boxed(&p->v)
                            : NULL;
      if (fl) {
        if (n->grab)
          tg_release_kind(n->grab, -1, -1, 1, FALSE);
        n->grab = NULL;
        let_go();
        wl_drag(n,
                g_slist_copy_deep(fl->l, (GCopyFunc)(void *)g_object_ref, NULL),
                c->actions);
      }
      g_value_unset(&p->v);
      g_object_unref(p);
    }
    g_object_unref(c);
    return;
  }
  if (n->grab) {
    int ax, ay;
    tg_abs(n->grab, &ax, &ay);
    tg_drag_kind(n->grab, x - ax, y - ay);
    return;
  }
  gboolean hold = drag.hold && tg_win(drag.hold) == n;
  GtkWidget *t = hold ? drag.hold : tg_pick(n->w, x, y);
  if (!hold) {
    hover(n, t);
    tip_arm(t, x, y);
  }
  for (GtkWidget *i = t; i; i = i->parent)
    for (GSList *l = i->controllers; l; l = l->next) {
      GtkEventController *c = l->data;
      if (c->type == C_MOTION) {
        int ax, ay;
        tg_abs(i, &ax, &ay);
        c->state = tg_event.state;
        g_signal_emit_by_name(c, "motion", x - ax, y - ay);
      }
    }
  for (GtkWidget *i = t; i; i = i->parent)
    if (i->kind == K_PANED || i->kind == K_COLUMNVIEW ||
        i->kind == K_SCROLLED) {
      int ax, ay;
      tg_abs(i, &ax, &ay);
      tg_drag_kind(i, x - ax, y - ay);
    }
}

static gboolean clicks(GtkWidget *w, int phase, double x, double y, int button,
                       int n, guint mods) {
  GSList *copy = g_slist_copy(w->controllers);
  gboolean stop = FALSE;
  for (GSList *l = copy; l && !stop; l = l->next) {
    GtkEventController *c = l->data;
    if (c->type != C_CLICK || c->phase != phase ||
        (c->button && c->button != (guint)button) ||
        !g_slist_find(w->controllers, c))
      continue;
    int ax, ay;
    tg_abs(w, &ax, &ay);
    c->state = mods | tg_event.state;
    c->cur = (guint)button;
    c->claimed = FALSE;
    g_object_ref(c);
    g_signal_emit_by_name(c, "pressed", n, x - ax, y - ay);
    stop = c->claimed;
    if (c->w)
      drag.held = g_slist_append(drag.held, g_object_ref(c));
    g_object_unref(c);
  }
  g_slist_free(copy);
  return stop;
}

void in_button(Win *n, double x, double y, int button, gboolean down, guint32 t,
               guint mods) {
  tip_hide();
  if (blocked(n))
    return;
  if (!down) {
    g_clear_object(&drag.c);
    if (drag.held) {
      g_object_ref(n->w);
      released(n, x, y, button, mods);
      if (n->surf && !n->grab)
        hover(n, tg_pick(n->w, x, y));
      g_object_unref(n->w);
    }
    if (n->grab && button == 1) {
      GtkWidget *g = n->grab, *root = g_object_ref(n->w);
      int ax, ay;
      n->grab = NULL;
      tg_abs(g, &ax, &ay);
      g_object_ref(g);
      tg_release_kind(g, x - ax, y - ay, button,
                      x >= ax && y >= ay && x < ax + g->w && y < ay + g->h);
      g_object_unref(g);
      if (n->surf)
        in_motion(n, x, y);
      g_object_unref(root);
    }
    return;
  }
  Win *pop = popup_of(n);
  if (pop) {
    in_close(pop);
    return;
  }
  GtkWidget *target = tg_pick(n->w, x, y);
  if (!target)
    return;
  hover(n, target);
  if (t - drag.t < 400 && drag.b == button && fabs(x - drag.cx) < 5 &&
      fabs(y - drag.cy) < 5 && drag.cw == target)
    drag.n++;
  else
    drag.n = 1;
  let_go();
  drag.t = t, drag.b = button, drag.cx = x, drag.cy = y, drag.cw = target;
  int count = drag.n;
  g_object_ref(n->w);
  GPtrArray *chain = g_ptr_array_new_with_free_func(g_object_unref);
  for (GtkWidget *i = target; i; i = i->parent)
    g_ptr_array_add(chain, g_object_ref(i));
  gboolean stop = FALSE;
  for (guint i = chain->len; i-- > 0 && !stop;)
    stop =
        tg_win(chain->pdata[i]) == n &&
        clicks(chain->pdata[i], GTK_PHASE_CAPTURE, x, y, button, count, mods);
  if (!stop && button <= 3)
    for (guint i = 0; i < chain->len; i++) {
      GtkWidget *w = chain->pdata[i];
      if (w->focusable && tg_usable(w) && tg_win(w) == n) {
        tg_focus(n, w, FALSE);
        break;
      }
    }
  for (guint i = 0; i < chain->len && !stop; i++) {
    GtkWidget *w = chain->pdata[i];
    if (tg_win(w) != n)
      break;
    if (button == 1 && !drag.c)
      for (GSList *l = w->controllers; l; l = l->next)
        if (((GtkEventController *)l->data)->type == C_DRAG) {
          drag.c = g_object_ref(l->data);
          drag.x = x, drag.y = y, drag.win = n;
        }
    stop = clicks(w, GTK_PHASE_BUBBLE, x, y, button, count, mods);
    if (stop || tg_win(w) != n || !tg_usable(w))
      continue;
    int ax, ay;
    tg_abs(w, &ax, &ay);
    if (tg_press_kind(w, x - ax, y - ay, button, count, mods)) {
      if (button == 1 && tg_win(w) == n)
        n->grab = w;
      stop = TRUE;
    }
  }
  if (drag.held)
    g_set_object(&drag.hold, target);
  g_ptr_array_free(chain, TRUE);
  g_object_unref(n->w);
}

static gboolean scrolls(GtkWidget *w, int phase, double dx, double dy) {
  gboolean stop = FALSE;
  double k = tg_event.disc ? 48 : 1;
  GSList *copy =
      g_slist_copy_deep(w->controllers, (GCopyFunc)(void *)g_object_ref, NULL);
  for (GSList *l = copy; l && !stop; l = l->next) {
    GtkEventController *c = l->data;
    double h = c->actions & GTK_EVENT_CONTROLLER_SCROLL_HORIZONTAL ? dx / k : 0,
           v = c->actions & GTK_EVENT_CONTROLLER_SCROLL_VERTICAL ? dy / k : 0;
    if (c->type != C_SCROLL || c->phase != phase || !c->w || (!h && !v))
      continue;
    c->state = tg_event.state;
    g_signal_emit_by_name(c, "scroll", h, v, &stop);
  }
  g_slist_free_full(copy, g_object_unref);
  return stop;
}

void in_scroll(Win *n, double x, double y, double dx, double dy) {
  tip_hide();
  if (blocked(n))
    return;
  GPtrArray *chain = g_ptr_array_new_with_free_func(g_object_unref);
  gboolean stop = FALSE;
  for (GtkWidget *i = tg_pick(n->w, x, y); i; i = i->parent)
    g_ptr_array_add(chain, g_object_ref(i));
  for (guint i = chain->len; i-- > 0 && !stop;)
    stop = scrolls(chain->pdata[i], GTK_PHASE_CAPTURE, dx, dy);
  for (guint i = 0; i < chain->len && !stop; i++)
    stop = scrolls(chain->pdata[i], GTK_PHASE_BUBBLE, dx, dy) ||
           (tg_win(chain->pdata[i]) == n &&
            tg_scroll_kind(chain->pdata[i], dx, dy));
  g_ptr_array_free(chain, TRUE);
  if (n->surf && !n->grab)
    hover(n, tg_pick(n->w, x, y));
}

static gboolean keys(GtkWidget *w, int phase, guint key, guint mods) {
  GSList *copy =
      g_slist_copy_deep(w->controllers, (GCopyFunc)(void *)g_object_ref, NULL);
  gboolean stop = FALSE;
  for (GSList *l = copy; l && !stop; l = l->next) {
    GtkEventController *c = l->data;
    if (c->phase != phase || !c->w)
      continue;
    c->state = mods;
    if (c->type == C_KEY)
      g_signal_emit_by_name(c, "key-pressed", key, 0u, mods, &stop);
    else if (c->type == C_SHORTCUT)
      for (GSList *s = c->shortcuts; s && !stop; s = s->next)
        if (trigger(((GtkShortcut *)s->data)->t, key, mods))
          stop = tg_action(w, ((GtkShortcut *)s->data)->a->name, NULL);
  }
  g_slist_free_full(copy, g_object_unref);
  return stop;
}

static gboolean accels(Win *n, guint key, guint mods) {
  GApplication *a = g_application_get_default();
  if (!a || !G_TYPE_CHECK_INSTANCE_TYPE(a, app_type))
    return FALSE;
  for (GSList *l = ((GtkApplication *)a)->accels; l; l = l->next)
    if (trigger(((Accel *)l->data)->t, key, mods) &&
        tg_action(n->w, ((Accel *)l->data)->action, NULL))
      return TRUE;
  return FALSE;
}

static GtkWidget *mnemonic(GtkWidget *w, gunichar c) {
  if (!w->visible || !w->shown || !w->sensitive)
    return NULL;
  if (w->kind == K_LABEL && ((Label *)w->p)->mnemonic == c &&
      ((Label *)w->p)->mwidget)
    return ((Label *)w->p)->mwidget;
  if ((w->kind == K_BUTTON || w->kind == K_TOGGLE || w->kind == K_CHECK) &&
      ((Button *)w->p)->mnemonic == c)
    return w;
  for (GtkWidget *i = w->first; i; i = i->next) {
    GtkWidget *r = mnemonic(i, c);
    if (r)
      return r;
  }
  return NULL;
}

void in_key(Win *n, guint key, guint mods, const char *utf8) {
  tip_hide();
  Win *pop = popup_of(n);
  if (pop) {
    in_key(pop, key, mods, utf8);
    return;
  }
  if (blocked(n))
    return;
  guint all = mods & (GDK_CONTROL_MASK | GDK_ALT_MASK | GDK_SUPER_MASK);
  GtkWidget *f = n->focus ? n->focus : n->w;
  GPtrArray *chain = g_ptr_array_new_with_free_func(g_object_unref);
  for (GtkWidget *i = f; i; i = i->parent)
    g_ptr_array_add(chain, g_object_ref(i));
  gboolean stop = FALSE, text = f->kind == K_ENTRY || f->kind == K_TEXTVIEW;
  for (guint i = chain->len; i-- > 0 && !stop;)
    stop = keys(chain->pdata[i], GTK_PHASE_CAPTURE, key, mods);
  if (!stop && !text)
    stop = accels(n, key, mods);
  for (guint i = 0; i < chain->len && !stop; i++) {
    GtkWidget *w = chain->pdata[i];
    if (tg_win(w) != n)
      break;
    if (!i && text)
      stop = tg_key_kind(w, key, mods, utf8);
    if (!stop)
      stop = keys(w, GTK_PHASE_BUBBLE, key, mods);
    if (!stop && !(!i && text) && tg_win(w) == n)
      stop = tg_key_kind(w, key, mods, utf8);
    GtkWidget *cap = g_object_get_data(G_OBJECT(w), "tg-capture");
    if (!stop && cap && !all && *utf8 && *utf8 != ' ' && tg_usable(cap)) {
      stop = ed_key(cap, key, mods, utf8);
      tg_focus(n, cap, FALSE);
    }
  }
  if (!stop && text && n->surf)
    stop = accels(n, key, mods);
  if (!stop && n->surf) {
    int dir = key == XKB_KEY_ISO_Left_Tab ||
                      (key == XKB_KEY_Tab && (mods & GDK_SHIFT_MASK))
                  ? GTK_DIR_TAB_BACKWARD
              : key == XKB_KEY_Tab   ? GTK_DIR_TAB_FORWARD
              : key == XKB_KEY_Up    ? GTK_DIR_UP
              : key == XKB_KEY_Down  ? GTK_DIR_DOWN
              : key == XKB_KEY_Left  ? GTK_DIR_LEFT
              : key == XKB_KEY_Right ? GTK_DIR_RIGHT
                                     : -1;
    gunichar c =
        (mods & GDK_ALT_MASK) ? g_unichar_tolower(xkb_keysym_to_utf32(key)) : 0;
    GtkWidget *m = c ? mnemonic(n->w, c) : NULL;
    if (dir >= 0 && !all)
      tg_focus_move(n, dir);
    else if (m) {
      if (m->focusable)
        tg_focus(n, m, TRUE);
      if (m->kind != K_ENTRY)
        tg_activate(m);
    } else if ((key == XKB_KEY_Return || key == XKB_KEY_KP_Enter) && !all &&
               n->defw && tg_usable(n->defw))
      tg_activate(n->defw);
    else if (key == XKB_KEY_Escape && n->w->kind == K_POPOVER)
      in_close(n);
  }
  g_ptr_array_free(chain, TRUE);
}

gboolean in_drop(Win *n, double x, double y, GSList *files) {
  if (blocked(n))
    return FALSE;
  for (GtkWidget *i = tg_pick(n->w, x, y); i; i = i->parent)
    for (GSList *l = i->controllers; l; l = l->next) {
      GtkEventController *c = l->data;
      if (c->type != C_DROP)
        continue;
      int ax, ay;
      gboolean ok = FALSE;
      tg_abs(i, &ax, &ay);
      GValue v = G_VALUE_INIT;
      if (c->drop == G_TYPE_FILE) {
        g_value_init(&v, G_TYPE_FILE);
        g_value_set_object(&v, files->data);
      } else {
        g_value_init(&v, GDK_TYPE_FILE_LIST);
        g_value_take_boxed(&v, gdk_file_list_new_from_list(files));
      }
      g_signal_emit_by_name(c, "drop", &v, x - ax, y - ay, &ok);
      g_value_unset(&v);
      return ok;
    }
  return FALSE;
}

void in_close(Win *n) {
  if (n->w->kind == K_WINDOW) {
    if (!blocked(n))
      gtk_window_close(n->w);
    return;
  }
  if (tip.pop == n->w) {
    tip_hide();
    return;
  }
  gtk_popover_popdown(n->w);
}

void in_active(Win *n, gboolean on) {
  n->active = on;
  if (on && n->app) {
    n->app->windows = g_slist_remove(n->app->windows, n->w);
    n->app->windows = g_slist_prepend(n->app->windows, n->w);
  }
  if (n->focus)
    tg_draw(n->focus);
}

void in_natural(Win *n, int *width, int *height) {
  int mn, nt, aw = 0, ah = 0;
  GtkWidget *w = n->w;
  int dw = n->resizable ? n->dw : -1, dh = n->resizable ? n->dh : -1;
  w->visible = 1;
  tg_measure(w, 0, -1, &mn, &nt);
  int cw = dw > 0 ? MAX(dw, mn) : MAX(nt, n->resizable ? 0 : n->dw);
  wl_area(&aw, &ah);
  ah -= tg_small ? 21 : 29;
  if (ah > 480) {
    aw = aw * 94 / 100;
    ah = ah * 94 / 100;
  }
  gboolean large = aw > 0 && cw > aw;
  if (aw > 0 && w->kind == K_WINDOW)
    cw = MIN(cw, aw);
  tg_measure(w, 1, cw, &mn, &nt);
  int ch = dh > 0 ? MAX(dh, mn) : nt;
  large |= ah > 0 && ch > ah;
  if (ah > 0)
    ch = MIN(ch, ah);
  if (large && n->titlebar)
    tg_bar_only_close(n->titlebar);
  *width = MAX(1, cw);
  *height = MAX(1, ch);
}

void in_configure(Win *n, int width, int height) {
  GtkWidget *w = n->w;
  n->need_layout = FALSE;
  int mn, nt;
  if (w->kind == K_WINDOW && !n->cw && !n->maximized) {
    if (!n->resizable) {
      int a, b;
      in_natural(n, &a, &b);
      width = a;
      height = b;
    } else {
      tg_measure(w, 0, -1, &mn, &nt);
      width = MAX(width, mn);
      tg_measure(w, 1, width, &mn, &nt);
      height = MAX(height, mn);
      int aw = 0, ah = 0;
      wl_area(&aw, &ah);
      if (aw > 0)
        width = MIN(width, aw), height = MIN(height, ah);
    }
  }
  n->ww = width;
  n->wh = height;
  if (w->w != width || w->h != height) {
    w->w = width;
    w->h = height;
    if (!n->resizable)
      wl_sizes(n);
    tg_draw(w);
  }
  tg_allocate_kind(w, width, height);
  n->need_layout = FALSE;
}

void in_render(Win *n, cairo_t *cr) {
  if (n->w->kind == K_POPOVER) {
    cairo_set_operator(cr, CAIRO_OPERATOR_CLEAR);
    cairo_paint(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_OVER);
  }
  tg_alpha = 1;
  tg_paint(n->w, cr);
}

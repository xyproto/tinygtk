#include "internal.h"
#include <xkbcommon/xkbcommon.h>

GdkEvent tg_event;

static GType plain_type(const char *name, gsize size, GClassInitFunc init) {
  return g_type_register_static(G_TYPE_OBJECT, name,
                                &(GTypeInfo){.class_size = sizeof(GObjectClass),
                                             .instance_size = (guint16)size,
                                             .class_init = init},
                                0);
}
#define PARENT_FIN(o)                                                          \
  ((GObjectClass *)g_type_class_peek(G_TYPE_OBJECT))->finalize(o)

GType gtk_scrollable_policy_get_type(void) {
  static GType t;
  static const GEnumValue v[] = {
      {GTK_SCROLL_MINIMUM, "GTK_SCROLL_MINIMUM", "minimum"},
      {GTK_SCROLL_NATURAL, "GTK_SCROLL_NATURAL", "natural"},
      {0, NULL, NULL}};
  if (!t)
    t = g_enum_register_static("GtkScrollablePolicy", v);
  return t;
}
static void scrollable_init(gpointer i, gpointer d) {
  (void)d;
  GParamFlags rw = G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS;
  static const char *const adj[] = {"hadjustment", "vadjustment"},
                           *const pol[] = {"hscroll-policy", "vscroll-policy"};
  for (int n = 0; n < 2; n++) {
    g_object_interface_install_property(
        i, g_param_spec_object(adj[n], NULL, NULL, gtk_adjustment_get_type(),
                               rw | G_PARAM_CONSTRUCT));
    g_object_interface_install_property(
        i, g_param_spec_enum(pol[n], NULL, NULL,
                             gtk_scrollable_policy_get_type(),
                             GTK_SCROLL_MINIMUM, rw));
  }
}
GType gtk_scrollable_get_type(void) {
  static GType t;
  if (!t) {
    t = g_type_register_static(
        G_TYPE_INTERFACE, "GtkScrollable",
        &(GTypeInfo){.class_size = sizeof(GTypeInterface),
                     .class_init = scrollable_init},
        0);
    g_type_interface_add_prerequisite(t, GTK_TYPE_WIDGET);
  }
  return t;
}
static GtkAdjustment *scrollable_adj(GtkScrollable *s, const char *name) {
  GtkAdjustment *a = NULL;
  g_object_get(s, name, &a, NULL);
  if (a)
    g_object_unref(a);
  return a;
}
GtkAdjustment *gtk_scrollable_get_hadjustment(GtkScrollable *s) {
  return scrollable_adj(s, "hadjustment");
}
GtkAdjustment *gtk_scrollable_get_vadjustment(GtkScrollable *s) {
  return scrollable_adj(s, "vadjustment");
}

GType gtk_box_get_type(void) {
  GTK_TYPE_WIDGET;
  return tg_types[K_BOX];
}
GType gtk_stack_get_type(void) {
  GTK_TYPE_WIDGET;
  return tg_types[K_STACK];
}
GType gtk_label_get_type(void) {
  GTK_TYPE_WIDGET;
  return tg_types[K_LABEL];
}
GType gtk_bin_layout_get_type(void) { return G_TYPE_OBJECT; }
void gtk_widget_class_set_layout_manager_type(GtkWidgetClass *c, GType t) {
  (void)c, (void)t;
}

GtkTextDirection gtk_widget_get_direction(GtkWidget *w) {
  (void)w;
  return GTK_TEXT_DIR_LTR;
}
GtkNative *gtk_widget_get_native(GtkWidget *w) {
  while (w && !w->win)
    w = w->parent;
  return w;
}
gboolean gtk_widget_get_realized(GtkWidget *w) {
  Win *n = tg_win(w);
  return n && n->surf;
}
int gtk_widget_get_scale_factor(GtkWidget *w) {
  Win *n = tg_win(w);
  return n ? MAX(1, n->scale) : 1;
}
void gtk_widget_get_preferred_size(GtkWidget *w, GtkRequisition *min,
                                   GtkRequisition *nat) {
  GtkRequisition a, b;
  int x;
  tg_measure(w, 0, -1, &a.width, &b.width);
  tg_measure(w, 1, a.width, &a.height, &x);
  tg_measure(w, 1, b.width, &x, &b.height);
  if (min)
    *min = a;
  if (nat)
    *nat = b;
}
void gtk_widget_get_size_request(GtkWidget *w, int *a, int *b) {
  if (a)
    *a = w->reqw;
  if (b)
    *b = w->reqh;
}
gboolean gtk_widget_is_ancestor(GtkWidget *w, GtkWidget *up) {
  for (w = w->parent; w; w = w->parent)
    if (w == up)
      return TRUE;
  return FALSE;
}
void gtk_widget_queue_allocate(GtkWidget *w) {
  Win *n = tg_win(w);
  if (n && !n->need_layout) {
    n->need_layout = TRUE;
    wl_queue(n);
  }
}
gboolean gtk_widget_should_layout(GtkWidget *w) {
  return w->visible && w->shown && !(w->kind == K_POPOVER && w->win);
}
void gtk_widget_size_allocate(GtkWidget *w, const GtkAllocation *a, int base) {
  (void)base;
  tg_allocate(w, a->x, a->y, a->width, a->height);
}
void gtk_widget_set_overflow(GtkWidget *w, GtkOverflow o) {
  w->clip = o == GTK_OVERFLOW_HIDDEN;
  tg_draw(w);
}
void gtk_widget_set_name(GtkWidget *w, const char *name) {
  char *s = g_strconcat("#", name, NULL);
  gtk_widget_add_css_class(w, s);
  g_free(s);
}
void gtk_widget_insert_action_group(GtkWidget *w, const char *name,
                                    GActionGroup *g) {
  char *s = g_strconcat("tg-group-", name, NULL);
  g_object_set_data_full(G_OBJECT(w), s, g ? g_object_ref(g) : NULL,
                         g_object_unref);
  g_free(s);
  tg_action_changed();
}
void gtk_orientable_set_orientation(GtkOrientable *w, GtkOrientation o) {
  if (w->kind != K_BOX)
    return;
  ((Box *)w->p)->horiz = o == GTK_ORIENTATION_HORIZONTAL;
  tg_layout(w);
}

GtkWidget *gtk_overlay_new(void) { return tg_new(K_OVERLAY, NULL); }
void gtk_overlay_set_child(GtkOverlay *w, GtkWidget *c) {
  if (w->first)
    tg_detach(w->first);
  if (c)
    tg_attach(w, c, w->first);
}

static void settings_get(GObject *o, guint id, GValue *v, GParamSpec *p) {
  (void)o, (void)id, (void)p;
  g_value_set_int(v, 96 * 1024);
}
static void settings_init(gpointer c, gpointer d) {
  (void)d;
  G_OBJECT_CLASS(c)->get_property = settings_get;
  g_object_class_install_property(
      c, 1,
      g_param_spec_int("gtk-xft-dpi", NULL, NULL, -1, G_MAXINT, 96 * 1024,
                       G_PARAM_READABLE | G_PARAM_STATIC_STRINGS));
}
GtkSettings *gtk_widget_get_settings(GtkWidget *w) {
  static GtkSettings *s;
  (void)w;
  if (!s)
    s = g_object_new(plain_type("GtkSettings", sizeof(GObject), settings_init),
                     NULL);
  return s;
}

static void surface_get(GObject *o, guint id, GValue *v, GParamSpec *p) {
  (void)id, (void)p;
  g_value_set_double(v, gdk_surface_get_scale((GdkSurface *)o));
}
static void surface_init(gpointer c, gpointer d) {
  GType t = G_TYPE_FROM_CLASS(c);
  (void)d;
  G_OBJECT_CLASS(c)->get_property = surface_get;
  g_object_class_install_property(
      c, 1,
      g_param_spec_double("scale", NULL, NULL, 1, G_MAXDOUBLE, 1,
                          G_PARAM_READABLE | G_PARAM_STATIC_STRINGS));
  g_signal_new("after-paint", t, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
               G_TYPE_NONE, 0);
  g_signal_new("enter-monitor", t, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
               G_TYPE_NONE, 1, G_TYPE_OBJECT);
  g_signal_new("leave-monitor", t, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
               G_TYPE_NONE, 1, G_TYPE_OBJECT);
}
GdkSurface *gtk_native_get_surface(GtkNative *w) {
  static GType t;
  Win *n = w ? w->win : NULL;
  if (!n || !n->surf)
    return NULL;
  if (!t)
    t = plain_type("GdkSurface", sizeof(GdkSurface), surface_init);
  if (!n->surface) {
    n->surface = g_object_new(t, NULL);
    n->surface->win = n;
  }
  return n->surface;
}
GdkFrameClock *gtk_widget_get_frame_clock(GtkWidget *w) {
  return gtk_native_get_surface(gtk_widget_get_native(w));
}
void gtk_native_get_surface_transform(GtkNative *w, double *x, double *y) {
  (void)w;
  *x = *y = 0;
}
double gdk_surface_get_scale(GdkSurface *s) {
  return s->win ? MAX(1, s->win->scale) : 1;
}
GdkMonitor *gdk_display_get_monitor_at_surface(GdkDisplay *d, GdkSurface *s) {
  (void)d, (void)s;
  return NULL;
}
int gdk_monitor_get_width_mm(GdkMonitor *m) {
  (void)m;
  return 0;
}
void gdk_display_flush(GdkDisplay *d) {
  (void)d;
  wl_sync();
}

GdkEvent *gtk_event_controller_get_current_event(GtkEventController *c) {
  (void)c;
  return &tg_event;
}
GdkEventType gdk_event_get_event_type(GdkEvent *e) {
  return (GdkEventType)e->type;
}
gboolean gdk_event_get_position(GdkEvent *e, double *x, double *y) {
  *x = e->x;
  *y = e->y;
  return e->type != GDK_KEY_PRESS;
}
GdkModifierType gdk_key_event_get_consumed_modifiers(GdkEvent *e) {
  return (GdkModifierType)e->consumed;
}
gboolean gdk_key_event_is_modifier(GdkEvent *e) {
  return (e->key >= XKB_KEY_Shift_L && e->key <= XKB_KEY_Hyper_R) ||
         (e->key >= XKB_KEY_ISO_Lock && e->key <= XKB_KEY_ISO_Level5_Lock) ||
         e->key == XKB_KEY_Mode_switch || e->key == XKB_KEY_Num_Lock;
}
GdkScrollDirection gdk_scroll_event_get_direction(GdkEvent *e) {
  return !e->disc ? GDK_SCROLL_SMOOTH
         : e->dy < 0 ? GDK_SCROLL_UP
         : e->dy > 0 ? GDK_SCROLL_DOWN
         : e->dx < 0 ? GDK_SCROLL_LEFT
                     : GDK_SCROLL_RIGHT;
}
GdkScrollUnit gtk_event_controller_scroll_get_unit(GtkEventControllerScroll *c) {
  (void)c;
  return tg_event.disc ? GDK_SCROLL_UNIT_WHEEL : GDK_SCROLL_UNIT_SURFACE;
}
guint gtk_gesture_single_get_current_button(GtkGestureSingle *g) {
  return g->cur;
}
guint gdk_unicode_to_keyval(guint32 c) { return xkb_utf32_to_keysym(c); }

gboolean gdk_rgba_equal(gconstpointer a, gconstpointer b) {
  const GdkRGBA *x = a, *y = b;
  return x->red == y->red && x->green == y->green && x->blue == y->blue &&
         x->alpha == y->alpha;
}
char *gdk_rgba_to_string(const GdkRGBA *c) {
  int r = (int)(c->red * 255 + .5f), g = (int)(c->green * 255 + .5f),
      b = (int)(c->blue * 255 + .5f);
  char a[G_ASCII_DTOSTR_BUF_SIZE];
  if (c->alpha >= 1)
    return g_strdup_printf("rgb(%d,%d,%d)", r, g, b);
  g_ascii_formatd(a, sizeof a, "%.3f", c->alpha);
  return g_strdup_printf("rgba(%d,%d,%d,%s)", r, g, b, a);
}

static void tooltip_fin(GObject *o) {
  GtkTooltip *t = (GtkTooltip *)o;
  g_free(t->text);
  g_clear_object(&t->child);
  PARENT_FIN(o);
}
static void tooltip_init(gpointer c, gpointer d) {
  (void)d;
  G_OBJECT_CLASS(c)->finalize = tooltip_fin;
}
GtkTooltip *tg_tooltip(void) {
  static GType t;
  if (!t)
    t = plain_type("GtkTooltip", sizeof(GtkTooltip), tooltip_init);
  return g_object_new(t, NULL);
}
void gtk_tooltip_set_text(GtkTooltip *t, const char *s) {
  g_free(t->text);
  t->text = g_strdup(s);
}
void gtk_tooltip_set_custom(GtkTooltip *t, GtkWidget *w) {
  g_set_object(&t->child, w);
}
void gtk_tooltip_set_tip_area(GtkTooltip *t, const GdkRectangle *r) {
  t->area = *r;
  t->has = TRUE;
}

static void toggle_row(GtkGestureClick *g, int n, double x, double y,
                       gpointer arrow) {
  GtkTreeListRow *r = g_object_get_data(G_OBJECT(arrow), "tg-row");
  (void)n, (void)x, (void)y;
  if (r && gtk_tree_list_row_is_expandable(r)) {
    gtk_gesture_set_state(g, GTK_EVENT_SEQUENCE_CLAIMED);
    gtk_tree_list_row_set_expanded(r, !gtk_tree_list_row_get_expanded(r));
  }
}
static void draw_arrow(GtkDrawingArea *a, cairo_t *cr, int w, int h,
                       gpointer d) {
  GtkTreeListRow *r = g_object_get_data(G_OBJECT(a), "tg-row");
  (void)d;
  if (!r || !gtk_tree_list_row_is_expandable(r))
    return;
  cairo_translate(cr, w / 2., h / 2.);
  if (gtk_tree_list_row_get_expanded(r))
    cairo_rotate(cr, G_PI / 2);
  cairo_move_to(cr, -2, -4);
  cairo_line_to(cr, 3, 0);
  cairo_line_to(cr, -2, 4);
  tg_rgba(cr, &tg_style(a)->color, 1);
  cairo_fill(cr);
}
GtkWidget *gtk_tree_expander_new(void) {
  GtkWidget *w = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2),
            *a = gtk_drawing_area_new();
  GtkGesture *g = gtk_gesture_click_new();
  gtk_drawing_area_set_content_width(a, 12);
  gtk_drawing_area_set_content_height(a, 12);
  gtk_drawing_area_set_draw_func(a, draw_arrow, NULL, NULL);
  g_signal_connect(g, "pressed", G_CALLBACK(toggle_row), a);
  gtk_widget_add_controller(a, g);
  gtk_box_append(w, a);
  return w;
}
void gtk_tree_expander_set_child(GtkTreeExpander *w, GtkWidget *c) {
  if (w->first->next)
    tg_detach(w->first->next);
  if (c)
    gtk_box_append(w, c);
}
GtkWidget *gtk_tree_expander_get_child(GtkTreeExpander *w) {
  return w->first->next;
}
void gtk_tree_expander_set_list_row(GtkTreeExpander *w, GtkTreeListRow *r) {
  GObject *a = G_OBJECT(w->first);
  GtkTreeListRow *old = g_object_get_data(a, "tg-row");
  if (old)
    g_signal_handlers_disconnect_by_func(old, (gpointer)tg_draw, a);
  g_object_set_data_full(a, "tg-row", r ? g_object_ref(r) : NULL,
                         g_object_unref);
  if (r) {
    g_signal_connect_object(r, "changed", G_CALLBACK(tg_draw), a,
                            G_CONNECT_SWAPPED);
    gtk_widget_set_margin_start(w->first,
                                12 * (int)gtk_tree_list_row_get_depth(r));
  }
  tg_draw(w->first);
}

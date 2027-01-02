#include "internal.h"
#include <xkbcommon/xkbcommon.h>

typedef struct {
  int a, b;
} Row;

static GType buf_type(void) {
  static GType t;
  if (!t) {
    t = g_type_register_static(
        G_TYPE_OBJECT, "GtkTextBuffer",
        &(GTypeInfo){.class_size = sizeof(GObjectClass),
                     .instance_size = sizeof(GtkTextBuffer)},
        0);
    g_signal_new("changed", t, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
                 G_TYPE_NONE, 0);
  }
  return t;
}

static GType mark_type(void) {
  static GType t;
  if (!t)
    t = g_type_register_static(
        G_TYPE_OBJECT, "GtkTextMark",
        &(GTypeInfo){.class_size = sizeof(GObjectClass),
                     .instance_size = sizeof(GtkTextMark)},
        0);
  return t;
}

GtkTextBuffer *gtk_text_buffer_new(gpointer table) {
  (void)table;
  GtkTextBuffer *b = g_object_new(buf_type(), NULL);
  b->s = g_string_new(NULL);
  return b;
}

static void buf_touched(GtkTextBuffer *b, int from) {
  for (GSList *l = b->views; l; l = l->next) {
    GtkWidget *w = l->data;
    Edit *e = w->p;
    int keep = 0;
    if (e->rows) {
      while (keep < (int)e->rows->len &&
             g_array_index(e->rows, Row, keep).b < from)
        keep++;
      while (keep > 0 && g_array_index(e->rows, Row, keep - 1).b > 0 &&
             b->s->len >= (gsize)g_array_index(e->rows, Row, keep - 1).b &&
             b->s->str[g_array_index(e->rows, Row, keep - 1).b - 1] != '\n')
        keep--;
      g_array_set_size(e->rows, (guint)keep);
      e->stale = TRUE;
    }
    tg_draw(w);
    if (w->kind == K_TEXTVIEW)
      tg_layout(w);
  }
}

static void buf_replace(GtkTextBuffer *b, int at, int del, const char *t,
                        int len) {
  at = CLAMP(at, 0, (int)b->s->len);
  del = MIN(del, (int)b->s->len - at);
  if (del > 0)
    g_string_erase(b->s, at, del);
  if (len > 0)
    g_string_insert_len(b->s, at, t, len);
  int *p[] = {&b->cur, &b->sel};
  for (int i = 0; i < 2; i++)
    if (*p[i] > at || (*p[i] == at && len > 0))
      *p[i] = *p[i] <= at + del ? at + len : *p[i] + len - del;
  for (GSList *l = b->marks; l; l = l->next) {
    GtkTextMark *m = l->data;
    if (m->pos > at || (m->pos == at && !m->left))
      m->pos =
          m->pos <= at + del ? (m->left ? at : at + len) : m->pos + len - del;
  }
  buf_touched(b, at);
  g_signal_emit_by_name(b, "changed");
}

void gtk_text_buffer_set_text(GtkTextBuffer *b, const char *t, int len) {
  char *v = g_utf8_make_valid(t ? t : "", len);
  buf_replace(b, 0, (int)b->s->len, v, (int)strlen(v));
  b->cur = b->sel = 0;
  g_free(v);
}
void gtk_text_buffer_insert(GtkTextBuffer *b, GtkTextIter *i, const char *t,
                            int len) {
  char *v = g_utf8_make_valid(t, len);
  int n = (int)strlen(v);
  buf_replace(b, i->pos, 0, v, n);
  i->pos += n;
  g_free(v);
}
void gtk_text_buffer_delete(GtkTextBuffer *b, GtkTextIter *s, GtkTextIter *e) {
  int a = MIN(s->pos, e->pos), z = MAX(s->pos, e->pos);
  buf_replace(b, a, z - a, NULL, 0);
  s->pos = e->pos = a;
}
GtkTextMark *gtk_text_buffer_create_mark(GtkTextBuffer *b, const char *name,
                                         const GtkTextIter *at, gboolean left) {
  (void)name;
  GtkTextMark *m = g_object_new(mark_type(), NULL);
  m->pos = at->pos;
  m->left = left;
  m->b = b;
  b->marks = g_slist_prepend(b->marks, m);
  return m;
}
void gtk_text_buffer_get_bounds(GtkTextBuffer *b, GtkTextIter *s,
                                GtkTextIter *e) {
  *s = (GtkTextIter){b, 0};
  *e = (GtkTextIter){b, (int)b->s->len};
}
void gtk_text_buffer_get_start_iter(GtkTextBuffer *b, GtkTextIter *i) {
  *i = (GtkTextIter){b, 0};
}
void gtk_text_buffer_get_end_iter(GtkTextBuffer *b, GtkTextIter *i) {
  *i = (GtkTextIter){b, (int)b->s->len};
}
int gtk_text_buffer_get_char_count(GtkTextBuffer *b) {
  return (int)g_utf8_strlen(b->s->str, (gssize)b->s->len);
}
void gtk_text_buffer_get_iter_at_offset(GtkTextBuffer *b, GtkTextIter *i,
                                        int off) {
  const char *p = b->s->str;
  for (; off > 0 && *p; off--)
    p = g_utf8_next_char(p);
  *i = (GtkTextIter){b, (int)(p - b->s->str)};
}
char *gtk_text_buffer_get_text(GtkTextBuffer *b, const GtkTextIter *s,
                               const GtkTextIter *e, gboolean h) {
  (void)h;
  return g_strndup(b->s->str + s->pos, (gsize)MAX(0, e->pos - s->pos));
}
gboolean gtk_text_iter_forward_line(GtkTextIter *i) {
  const char *s = i->buffer->s->str, *n = strchr(s + i->pos, '\n');
  i->pos = n ? (int)(n + 1 - s) : (int)i->buffer->s->len;
  return n && n[1];
}

static GtkWidget *make(int kind, GtkTextBuffer *b) {
  GtkWidget *w = tg_new(kind, NULL);
  Edit *e = w->p = g_new0(Edit, 1);
  e->buf = b ? g_object_ref(b) : gtk_text_buffer_new(NULL);
  e->buf->views = g_slist_prepend(e->buf->views, w);
  e->editable = e->cursor = TRUE;
  e->want = -1;
  e->width = -1;
  w->focusable = 1;
  return w;
}

GtkWidget *gtk_entry_new(void) { return make(K_ENTRY, NULL); }
GtkWidget *gtk_search_entry_new(void) {
  GtkWidget *w = make(K_ENTRY, NULL);
  ((Edit *)w->p)->search = TRUE;
  return w;
}
GtkWidget *gtk_password_entry_new(void) {
  GtkWidget *w = make(K_ENTRY, NULL);
  ((Edit *)w->p)->password = TRUE;
  return w;
}
void gtk_entry_set_placeholder_text(GtkEntry *w, const char *t) {
  Edit *e = w->p;
  g_free(e->ph);
  e->ph = g_strdup(t);
  tg_draw(w);
}
void gtk_search_entry_set_placeholder_text(GtkSearchEntry *w, const char *t) {
  gtk_entry_set_placeholder_text(w, t);
}
void gtk_entry_set_max_length(GtkEntry *w, int n) {
  ((Edit *)w->p)->maxlen = n;
}
void gtk_entry_set_input_purpose(GtkEntry *w, GtkInputPurpose p) {
  ((Edit *)w->p)->purpose = (int)p;
}
void gtk_search_entry_set_key_capture_widget(GtkSearchEntry *w, GtkWidget *c) {
  if (c)
    g_object_set_data(G_OBJECT(c), "tg-capture", w);
}
void gtk_password_entry_set_show_peek_icon(GtkPasswordEntry *w, gboolean on) {
  ((Edit *)w->p)->peek = on;
}
const char *gtk_editable_get_text(GtkEditable *w) {
  return ((Edit *)w->p)->buf->s->str;
}
void gtk_editable_set_width_chars(GtkEditable *w, int n) {
  ((Edit *)w->p)->width = n;
  tg_layout(w);
}
static int byte_at(const char *s, int n) {
  const char *p = s;
  if (n < 0)
    return (int)strlen(s);
  for (; n > 0 && *p; n--)
    p = g_utf8_next_char(p);
  return (int)(p - s);
}
void gtk_editable_select_region(GtkEditable *w, int a, int b) {
  GtkTextBuffer *t = ((Edit *)w->p)->buf;
  t->sel = byte_at(t->s->str, a);
  t->cur = byte_at(t->s->str, b);
  tg_draw(w);
}
void gtk_editable_set_position(GtkEditable *w, int p) {
  gtk_editable_select_region(w, p, p);
}

void gtk_entry_set_has_frame(GtkEntry *w, gboolean on) {
  (void)w, (void)on;
}
void gtk_entry_set_visibility(GtkEntry *w, gboolean on) {
  ((Edit *)w->p)->password = !on;
  tg_draw(w);
}
void gtk_editable_set_editable(GtkEditable *w, gboolean on) {
  ((Edit *)w->p)->editable = on;
}
int gtk_editable_get_position(GtkEditable *w) {
  const GtkTextBuffer *b = ((Edit *)w->p)->buf;
  return (int)g_utf8_pointer_to_offset(b->s->str, b->s->str + b->cur);
}
char *gtk_editable_get_chars(GtkEditable *w, int start, int end) {
  const char *s = ((Edit *)w->p)->buf->s->str;
  int a = byte_at(s, start), b = byte_at(s, end);
  return g_strndup(s + a, (gsize)MAX(0, b - a));
}

static gboolean search_fire(gpointer d) {
  ((Edit *)((GtkWidget *)d)->p)->timer = 0;
  g_signal_emit_by_name(d, "search-changed");
  return G_SOURCE_REMOVE;
}

static void edited(GtkWidget *w) {
  Edit *e = w->p;
  g_object_ref(w);
  if (w->kind == K_ENTRY)
    g_signal_emit_by_name(w, "changed");
  if (e->search) {
    g_clear_handle_id(&e->timer, g_source_remove);
    e->timer = g_timeout_add(150, search_fire, w);
  }
  g_object_unref(w);
}

void gtk_editable_set_text(GtkEditable *w, const char *t) {
  Edit *e = w->p;
  if (!strcmp(e->buf->s->str, t ? t : ""))
    return;
  gtk_text_buffer_set_text(e->buf, t ? t : "", -1);
  e->scroll = 0;
  edited(w);
}

void gtk_editable_delete_text(GtkEditable *w, int start, int end) {
  GtkTextBuffer *t = ((Edit *)w->p)->buf;
  int a = byte_at(t->s->str, start), b = byte_at(t->s->str, end);
  if (b <= a)
    return;
  buf_replace(t, a, b - a, "", 0);
  edited(w);
}
void gtk_editable_insert_text(GtkEditable *w, const char *s, int len,
                              int *pos) {
  GtkTextBuffer *t = ((Edit *)w->p)->buf;
  len = len < 0 ? (int)strlen(s) : len;
  if (!len)
    return;
  buf_replace(t, byte_at(t->s->str, *pos), 0, s, len);
  *pos += (int)g_utf8_strlen(s, len);
  edited(w);
}

GtkWidget *gtk_text_view_new_with_buffer(GtkTextBuffer *b) {
  GtkWidget *w = make(K_TEXTVIEW, b);
  ((Edit *)w->p)->multi = TRUE;
  ((Edit *)w->p)->rows = g_array_new(FALSE, FALSE, sizeof(Row));
  ((Edit *)w->p)->stale = TRUE;
  return w;
}
GtkWidget *gtk_text_view_new(void) {
  return gtk_text_view_new_with_buffer(NULL);
}
GtkTextBuffer *gtk_text_view_get_buffer(GtkTextView *w) {
  return ((Edit *)w->p)->buf;
}
void gtk_text_view_set_accepts_tab(GtkTextView *w, gboolean on) {
  ((Edit *)w->p)->tabs = on;
}
void gtk_text_view_set_cursor_visible(GtkTextView *w, gboolean on) {
  ((Edit *)w->p)->cursor = on;
}
void gtk_text_view_set_editable(GtkTextView *w, gboolean on) {
  ((Edit *)w->p)->editable = on;
}
void gtk_text_view_set_monospace(GtkTextView *w, gboolean on) {
  if (on)
    gtk_widget_add_css_class(w, "monospace");
  else
    gtk_widget_remove_css_class(w, "monospace");
}
void gtk_text_view_set_wrap_mode(GtkTextView *w, GtkWrapMode m) {
  ((Edit *)w->p)->wrap = (int)m;
  ((Edit *)w->p)->cols = 0;
  tg_layout(w);
}
void gtk_text_view_set_top_margin(GtkTextView *w, int m) {
  ((Edit *)w->p)->mtop = m;
  tg_layout(w);
}
void gtk_text_view_set_bottom_margin(GtkTextView *w, int m) {
  ((Edit *)w->p)->mbot = m;
  tg_layout(w);
}
void gtk_text_view_set_left_margin(GtkTextView *w, int m) {
  ((Edit *)w->p)->ml = m;
  tg_layout(w);
}
void gtk_text_view_set_right_margin(GtkTextView *w, int m) {
  ((Edit *)w->p)->mr = m;
  tg_layout(w);
}
void gtk_text_view_scroll_mark_onscreen(GtkTextView *w, GtkTextMark *m) {
  ((Edit *)w->p)->want = m->pos;
  tg_layout(w);
}
void gtk_text_view_scroll_to_mark(GtkTextView *w, GtkTextMark *m, double g,
                                  gboolean al, double x, double y) {
  (void)g, (void)al, (void)x, (void)y;
  gtk_text_view_scroll_mark_onscreen(w, m);
}

static PangoLayout *layout(GtkWidget *w) {
  Edit *e = w->p;
  const Style *s = tg_style(w);
  if (!e->layout) {
    e->layout = pango_layout_new(tg_pango);
    pango_layout_set_single_paragraph_mode(e->layout, TRUE);
    e->lsize = 0;
  }
  if (e->lsize != s->size) {
    int a, b;
    tg_font(e->layout, s);
    pango_layout_set_text(e->layout, "0000000000", -1);
    pango_layout_get_size(e->layout, &a, &b);
    e->cell = MAX(1, a / 10.0 / PANGO_SCALE);
    e->lineh = MAX(1, PANGO_PIXELS(b));
    e->lsize = s->size;
    e->cols = 0;
  }
  return e->layout;
}

static void reflow(GtkWidget *w, int width) {
  Edit *e = w->p;
  const char *s = e->buf->s->str;
  int len = (int)e->buf->s->len;
  layout(w);
  int cols =
      e->wrap ? MAX(4, (int)((width - e->ml - e->mr) / e->cell)) : G_MAXINT;
  if (cols != e->cols) {
    g_array_set_size(e->rows, 0);
    e->stale = TRUE;
    e->cols = cols;
    e->tw = 0;
  }
  if (!e->stale)
    return;
  e->stale = FALSE;
  int at = 0;
  if (e->rows->len) {
    at = g_array_index(e->rows, Row, e->rows->len - 1).b;
    if (at < len && s[at] == '\n')
      at++;
  }
  while (at <= len) {
    Row r = {at, at};
    int col = 0, brk = -1;
    for (;;) {
      if (r.b >= len || s[r.b] == '\n')
        break;
      gunichar c = g_utf8_get_char(s + r.b);
      int cw = c == '\t'                  ? 8 - col % 8
               : g_unichar_iswide(c)      ? 2
               : g_unichar_iszerowidth(c) ? 0
                                          : 1;
      if (col + cw > cols && col) {
        if (brk > r.a && e->wrap != GTK_WRAP_CHAR)
          r.b = brk;
        break;
      }
      col += cw;
      r.b = (int)(g_utf8_next_char(s + r.b) - s);
      if (c == ' ' || c == '\t' || c == '-' || c == '/')
        brk = r.b;
    }
    e->tw = MAX(e->tw, (int)(col * e->cell) + 1);
    g_array_append_val(e->rows, r);
    if (r.b >= len)
      break;
    at = s[r.b] == '\n' ? r.b + 1 : r.b;
  }
}

static int row_of(const Edit *e, int pos) {
  int lo = 0, hi = (int)e->rows->len - 1;
  while (lo < hi) {
    int m = (lo + hi + 1) / 2;
    if (g_array_index(e->rows, Row, m).a <= pos)
      lo = m;
    else
      hi = m - 1;
  }
  return MAX(0, lo);
}

static void set_row(GtkWidget *w, Row r) {
  const Edit *e = w->p;
  pango_layout_set_text(layout(w), e->buf->s->str + r.a, r.b - r.a);
}

static int text_x(PangoLayout *l, int i) {
  PangoRectangle r;
  pango_layout_index_to_pos(l, i, &r);
  return PANGO_PIXELS(r.x);
}

static int text_index(PangoLayout *l, double x) {
  int i, t;
  const char *s = pango_layout_get_text(l);
  pango_layout_xy_to_index(l, (int)(x * PANGO_SCALE), 0, &i, &t);
  while (t-- > 0 && s[i])
    i = (int)(g_utf8_next_char(s + i) - s);
  return i;
}

static void set_line(GtkWidget *w) {
  const Edit *e = w->p;
  PangoLayout *l = layout(w);
  if (e->password && !e->cache) {
    GString *s = g_string_new(NULL);
    for (const char *p = e->buf->s->str; *p; p = g_utf8_next_char(p))
      g_string_append(s, "\342\200\242");
    pango_layout_set_text(l, s->str, -1);
    g_string_free(s, TRUE);
  } else
    pango_layout_set_text(l, e->buf->s->str, -1);
}

static int to_shown(const Edit *e, int i) {
  return e->password && !e->cache ? (int)g_utf8_pointer_to_offset(
                                        e->buf->s->str, e->buf->s->str + i) *
                                        3
                                  : i;
}
static int from_shown(const Edit *e, int i) {
  return e->password && !e->cache ? byte_at(e->buf->s->str, i / 3) : i;
}

static void entry_area(GtkWidget *w, int *x, int *width) {
  const Edit *e = w->p;
  const Style *s = tg_style(w);
  *x = s->pad[3] + (e->search ? 20 : 0);
  *width = w->w - *x - s->pad[1] -
           ((e->search && e->buf->s->len) || e->peek ? 20 : 0);
}

void ed_measure(GtkWidget *w, int o, int f, int *min, int *nat) {
  Edit *e = w->p;
  layout(w);
  if (w->kind == K_ENTRY) {
    if (o)
      *min = *nat = e->lineh;
    else {
      *nat = (int)((e->width > 0 ? e->width : 20) * e->cell) +
             (e->search ? 20 : 0) + (e->peek ? 20 : 0);
      *min = e->width > 0 ? *nat : (int)(6 * e->cell);
    }
    return;
  }
  if (o) {
    reflow(w, f >= 0 ? f : 400);
    *min = *nat = (int)e->rows->len * e->lineh + e->mtop + e->mbot;
  } else {
    if (!e->wrap)
      reflow(w, 0);
    *min = e->wrap ? 40 : e->tw + e->ml + e->mr;
    *nat = MAX(*min, (int)(20 * e->cell));
  }
}

void ed_allocate(GtkWidget *w, int width, int height) {
  Edit *e = w->p;
  (void)height;
  if (w->kind != K_TEXTVIEW)
    return;
  reflow(w, width);
  if (e->want >= 0) {
    int r = row_of(e, MIN(e->want, (int)e->buf->s->len));
    e->want = -1;
    tg_scroll_to(w, 0, r * e->lineh, 1,
                 e->lineh + e->mtop +
                     (r == (int)e->rows->len - 1 ? e->mbot : 0));
  }
}

static void draw_range(cairo_t *cr, PangoLayout *l, int a, int b, int x, int y,
                       int h, int extra) {
  int x1 = text_x(l, a), x2 = text_x(l, b) + extra;
  cairo_set_source_rgba(cr, .07, .63, .6, .6);
  cairo_rectangle(cr, x + MIN(x1, x2), y, ABS(x2 - x1), h);
  cairo_fill(cr);
}

void ed_paint(GtkWidget *w, cairo_t *cr) {
  Edit *e = w->p;
  const Style *s = tg_style(w);
  PangoLayout *l = layout(w);
  Win *n = tg_win(w);
  gboolean focus = n && n->focus == w;
  int cur = e->buf->cur, sel = e->buf->sel, a = MIN(cur, sel),
      b = MAX(cur, sel);
  if (w->kind == K_TEXTVIEW) {
    double x1, y1, x2, y2;
    cairo_clip_extents(cr, &x1, &y1, &x2, &y2);
    int first = MAX(0, (int)((y1 - e->mtop) / e->lineh)),
        last = MIN((int)e->rows->len - 1, (int)((y2 - e->mtop) / e->lineh)),
        x = s->pad[3] + e->ml;
    int crow = row_of(e, cur);
    for (int i = first; i <= last; i++) {
      Row r = g_array_index(e->rows, Row, i);
      int y = e->mtop + i * e->lineh;
      if (r.b > (int)e->buf->s->len)
        break;
      set_row(w, r);
      if (a < b && b > r.a && a <= r.b)
        draw_range(cr, l, MAX(a, r.a) - r.a, MIN(b, r.b) - r.a, x, y, e->lineh,
                   b > r.b ? 4 : 0);
      tg_rgba(cr, &s->color, 1);
      cairo_move_to(cr, x, y);
      pango_cairo_show_layout(cr, l);
      if (focus && e->cursor && e->editable && i == crow) {
        cairo_rectangle(cr, x + text_x(l, cur - r.a), y, 1.5, e->lineh);
        cairo_fill(cr);
      }
    }
    return;
  }
  int x, aw, y = (w->h - e->lineh) / 2, tw;
  entry_area(w, &x, &aw);
  if (e->search) {
    cairo_surface_t *ic = tg_icon("edit-find-symbolic", 16);
    if (!ic)
      ic = tg_icon("system-search-symbolic", 16);
    if (ic)
      tg_paint_surface(cr, ic, s->pad[3] - 2, (w->h - 16) / 2, 16, 16);
  }
  if (e->search && e->buf->s->len) {
    double cx = w->w - s->pad[1] - 7, cy = w->h / 2.0;
    tg_rgba(cr, &s->color, .7);
    cairo_set_line_width(cr, 1.5);
    cairo_move_to(cr, cx - 4, cy - 4), cairo_line_to(cr, cx + 4, cy + 4);
    cairo_move_to(cr, cx + 4, cy - 4), cairo_line_to(cr, cx - 4, cy + 4);
    cairo_stroke(cr);
  }
  if (e->peek) {
    double cx = w->w - s->pad[1] - 7, cy = w->h / 2.0;
    tg_rgba(cr, &s->color, e->cache ? 1 : .5);
    cairo_set_line_width(cr, 1.2);
    cairo_save(cr);
    cairo_translate(cr, cx, cy);
    cairo_scale(cr, 1, .55);
    cairo_arc(cr, 0, 0, 7, 0, 2 * G_PI);
    cairo_restore(cr);
    cairo_stroke(cr);
    cairo_arc(cr, cx, cy, 2, 0, 2 * G_PI);
    cairo_fill(cr);
  }
  cairo_save(cr);
  cairo_rectangle(cr, x - 1, 0, aw + 2, w->h);
  cairo_clip(cr);
  if (!e->buf->s->len && e->ph) {
    pango_layout_set_text(l, e->ph, -1);
    tg_rgba(cr, &s->color, .5);
    cairo_move_to(cr, x, y);
    pango_cairo_show_layout(cr, l);
  }
  set_line(w);
  int cx = text_x(l, to_shown(e, cur));
  pango_layout_get_pixel_size(l, &tw, NULL);
  if (cx - e->scroll > aw - 2)
    e->scroll = cx - aw + 2;
  if (cx < e->scroll)
    e->scroll = cx;
  e->scroll = CLAMP(e->scroll, 0, MAX(0, tw - aw + 2));
  if (a < b && focus)
    draw_range(cr, l, to_shown(e, a), to_shown(e, b), x - e->scroll, y,
               e->lineh, 0);
  if (e->buf->s->len) {
    tg_rgba(cr, &s->color, 1);
    cairo_move_to(cr, x - e->scroll, y);
    pango_cairo_show_layout(cr, l);
  }
  if (focus && e->editable) {
    tg_rgba(cr, &s->color, 1);
    cairo_rectangle(cr, x - e->scroll + cx, y, 1.5, e->lineh);
    cairo_fill(cr);
  }
  cairo_restore(cr);
}

static int hit(GtkWidget *w, double x, double y) {
  Edit *e = w->p;
  const Style *s = tg_style(w);
  if (w->kind == K_ENTRY) {
    int ax, aw;
    entry_area(w, &ax, &aw);
    set_line(w);
    return from_shown(e, text_index(layout(w), x - ax + e->scroll));
  }
  if (!e->rows->len)
    return 0;
  int i = CLAMP((int)((y - e->mtop) / e->lineh), 0, (int)e->rows->len - 1);
  Row r = g_array_index(e->rows, Row, i);
  set_row(w, r);
  return r.a + text_index(layout(w), x - s->pad[3] - e->ml);
}

static gboolean wordy(const char *p) {
  gunichar c = g_utf8_get_char(p);
  return g_unichar_isalnum(c) || c == '_';
}
static int word(const char *s, int i, int d) {
  if (d < 0) {
    while (i > 0 && !wordy(g_utf8_prev_char(s + i)))
      i = (int)(g_utf8_prev_char(s + i) - s);
    while (i > 0 && wordy(g_utf8_prev_char(s + i)))
      i = (int)(g_utf8_prev_char(s + i) - s);
  } else {
    while (s[i] && !wordy(s + i))
      i = (int)(g_utf8_next_char(s + i) - s);
    while (s[i] && wordy(s + i))
      i = (int)(g_utf8_next_char(s + i) - s);
  }
  return i;
}

static void show_cursor(GtkWidget *w) {
  Edit *e = w->p;
  tg_draw(w);
  if (w->kind != K_TEXTVIEW)
    return;
  reflow(w, w->w);
  tg_scroll_to(w, 0, row_of(e, e->buf->cur) * e->lineh, 1, e->lineh + e->mtop);
}

static void paste(char *t, gpointer d);

gboolean ed_press(GtkWidget *w, double x, double y, int button, int n,
                  guint mods) {
  Edit *e = w->p;
  GtkTextBuffer *b = e->buf;
  if (button != 1)
    return FALSE;
  int right = w->w - tg_style(w)->pad[1] - 18;
  if (w->kind == K_ENTRY && x > right && e->search && b->s->len) {
    gtk_editable_set_text(w, "");
    return TRUE;
  }
  if (w->kind == K_ENTRY && x > right && e->peek) {
    if (e->cache)
      g_clear_pointer(&e->cache, g_free);
    else
      e->cache = g_strdup("");
    tg_draw(w);
    return TRUE;
  }
  b->cur = hit(w, x, y);
  if (!(mods & GDK_SHIFT_MASK))
    b->sel = b->cur;
  if (n == 2 && !e->password) {
    int c = b->cur;
    b->sel = c > 0 && wordy(g_utf8_prev_char(b->s->str + c))
                 ? word(b->s->str, c, -1)
                 : c;
    b->cur = b->s->str[c] && wordy(b->s->str + c) ? word(b->s->str, c, 1) : c;
  } else if (n >= 2) {
    b->sel = 0;
    b->cur = (int)b->s->len;
  }
  tg_draw(w);
  return TRUE;
}

void ed_drag(GtkWidget *w, double x, double y) {
  GtkTextBuffer *b = ((Edit *)w->p)->buf;
  int c = hit(w, x, y);
  if (c != b->cur) {
    b->cur = c;
    show_cursor(w);
  }
}

void ed_focus(GtkWidget *w, gboolean in) {
  if (w->kind != K_ENTRY)
    return;
  GtkTextBuffer *b = ((Edit *)w->p)->buf;
  Win *n = tg_win(w);
  if (in && n && n->focus_visible)
    b->sel = 0, b->cur = (int)b->s->len;
}

static void insert(GtkWidget *w, const char *t) {
  Edit *e = w->p;
  GtkTextBuffer *b = e->buf;
  if (!e->editable)
    return;
  int a = MIN(b->cur, b->sel), z = MAX(b->cur, b->sel);
  char *v = g_utf8_make_valid(t, -1);
  if (w->kind == K_ENTRY)
    g_strdelimit(v, "\r\n", ' ');
  if (e->maxlen > 0) {
    int room = e->maxlen - (int)g_utf8_strlen(b->s->str, -1) +
               (int)g_utf8_strlen(b->s->str + a, z - a);
    v[byte_at(v, MAX(0, room))] = 0;
  }
  int len = (int)strlen(v);
  buf_replace(b, a, z - a, v, len);
  b->cur = b->sel = a + len;
  g_free(v);
  show_cursor(w);
  edited(w);
}

static void paste(char *t, gpointer d) {
  GtkWidget *w = d;
  if (t && !w->destroyed)
    insert(w, t);
  g_object_unref(w);
}

gboolean ed_key(GtkWidget *w, guint key, guint mods, const char *utf8) {
  Edit *e = w->p;
  GtkTextBuffer *b = e->buf;
  const char *s = b->s->str;
  gboolean ctrl = mods & GDK_CONTROL_MASK, shift = mods & GDK_SHIFT_MASK;
  int c = b->cur, len = (int)b->s->len, a = MIN(b->cur, b->sel),
      z = MAX(b->cur, b->sel);
  guint low = xkb_keysym_to_lower(key);
  if (mods & (GDK_ALT_MASK | GDK_SUPER_MASK) && !*utf8)
    return FALSE;
  if (ctrl && !(mods & GDK_ALT_MASK)) {
    if (low == XKB_KEY_a) {
      b->sel = 0;
      b->cur = len;
      tg_draw(w);
      return TRUE;
    }
    if (low == XKB_KEY_c || low == XKB_KEY_x) {
      if (a < z && !e->password) {
        wl_clip_set(g_strndup(s + a, (gsize)(z - a)), NULL);
        if (low == XKB_KEY_x)
          insert(w, "");
      }
      return a < z;
    }
    if (low == XKB_KEY_v && e->editable) {
      if (!wl_clip_get(FALSE, paste, g_object_ref(w)))
        g_object_unref(w);
      return TRUE;
    }
  }
  gboolean ro = w->kind == K_TEXTVIEW && !e->editable;
  int row = 0;
  switch (key) {
  case XKB_KEY_Left:
  case XKB_KEY_KP_Left:
    if (ro)
      return FALSE;
    c = a < z && !shift && !ctrl ? a
        : ctrl                   ? word(s, c, -1)
        : c > 0                  ? (int)(g_utf8_prev_char(s + c) - s)
                                 : 0;
    break;
  case XKB_KEY_Right:
  case XKB_KEY_KP_Right:
    if (ro)
      return FALSE;
    c = a < z && !shift && !ctrl ? z
        : ctrl                   ? word(s, c, 1)
        : c < len                ? (int)(g_utf8_next_char(s + c) - s)
                                 : len;
    break;
  case XKB_KEY_Home:
  case XKB_KEY_KP_Home:
    c = w->kind == K_TEXTVIEW && !ctrl && !ro
            ? g_array_index(e->rows, Row, row_of(e, c)).a
            : 0;
    break;
  case XKB_KEY_End:
  case XKB_KEY_KP_End:
    c = w->kind == K_TEXTVIEW && !ctrl && !ro
            ? g_array_index(e->rows, Row, row_of(e, c)).b
            : len;
    break;
  case XKB_KEY_Up:
  case XKB_KEY_Down:
  case XKB_KEY_Page_Up:
  case XKB_KEY_Page_Down: {
    if (w->kind == K_ENTRY)
      return FALSE;
    GtkWidget *sw = tg_ancestor(w, K_SCROLLED);
    int page = sw ? MAX(1, sw->h / e->lineh - 1) : 10;
    int d = key == XKB_KEY_Up        ? -1
            : key == XKB_KEY_Down    ? 1
            : key == XKB_KEY_Page_Up ? -page
                                     : page;
    if (ro) {
      if (!sw)
        return FALSE;
      GtkAdjustment *v = gtk_scrolled_window_get_vadjustment(sw);
      double old = v->value;
      gtk_adjustment_set_value(v, old + d * e->lineh);
      return v->value != old;
    }
    reflow(w, w->w);
    row = row_of(e, c);
    Row r = g_array_index(e->rows, Row, row);
    set_row(w, r);
    int x = text_x(e->layout, c - r.a);
    row = CLAMP(row + d, 0, (int)e->rows->len - 1);
    r = g_array_index(e->rows, Row, row);
    set_row(w, r);
    c = r.a + text_index(e->layout, x);
    break;
  }
  case XKB_KEY_BackSpace:
  case XKB_KEY_Delete:
  case XKB_KEY_KP_Delete:
    if (!e->editable)
      return FALSE;
    if (a == z) {
      int t = key == XKB_KEY_BackSpace
                  ? (ctrl    ? word(s, c, -1)
                     : c > 0 ? (int)(g_utf8_prev_char(s + c) - s)
                             : 0)
              : ctrl    ? word(s, c, 1)
              : c < len ? (int)(g_utf8_next_char(s + c) - s)
                        : len;
      if (t == c)
        return TRUE;
      b->sel = t;
    }
    insert(w, "");
    return TRUE;
  case XKB_KEY_Return:
  case XKB_KEY_KP_Enter:
    if (w->kind == K_ENTRY) {
      if (ctrl)
        return FALSE;
      guint id = g_signal_lookup("activate", G_OBJECT_TYPE(w));
      gboolean any = g_signal_has_handler_pending(w, id, 0, TRUE);
      g_signal_emit_by_name(w, "activate");
      return any;
    }
    if (!e->editable)
      return FALSE;
    insert(w, "\n");
    return TRUE;
  case XKB_KEY_Tab:
    if (w->kind == K_TEXTVIEW && e->editable && e->tabs && !shift) {
      insert(w, "\t");
      return TRUE;
    }
    return FALSE;
  case XKB_KEY_Escape:
    if (e->search) {
      guint id = g_signal_lookup("stop-search", G_OBJECT_TYPE(w));
      gboolean any = g_signal_has_handler_pending(w, id, 0, TRUE);
      g_signal_emit_by_name(w, "stop-search");
      return any;
    }
    return FALSE;
  default:
    if (*utf8 && (!ctrl || (mods & GDK_ALT_MASK)) && e->editable) {
      insert(w, utf8);
      return TRUE;
    }
    return FALSE;
  }
  b->cur = c;
  if (!shift)
    b->sel = c;
  show_cursor(w);
  return TRUE;
}

void ed_free(GtkWidget *w) {
  Edit *e = w->p;
  g_clear_handle_id(&e->timer, g_source_remove);
  e->buf->views = g_slist_remove(e->buf->views, w);
  g_object_unref(e->buf);
  g_clear_object(&e->layout);
  if (e->rows)
    g_array_free(e->rows, TRUE);
  g_free(e->ph);
  g_free(e->cache);
}

#include "internal.h"
#include <stdlib.h>
#include <xkbcommon/xkbcommon.h>

static int char_width(GtkWidget *w) {
  static double size;
  static int cw, mono;
  const Style *s = tg_style(w);
  if (!cw || s->size != size || s->mono != mono) {
    PangoLayout *l = pango_layout_new(tg_pango);
    tg_font(l, s);
    pango_layout_set_text(l, "0000000000", -1);
    int x;
    pango_layout_get_pixel_size(l, &x, NULL);
    g_object_unref(l);
    cw = MAX(1, (x + 5) / 10);
    size = s->size;
    mono = s->mono;
  }
  return cw;
}

static gboolean scale_row(int n, const int *mn, const int *nt, const char *ex,
                          int avail, int *out, gboolean homog) {
  int smin = 0, snat = 0, nex = 0;
  if (homog && n > 0) {
    for (int i = 0; i < n; i++)
      out[i] = avail / n + (i < avail % n);
    return TRUE;
  }
  for (int i = 0; i < n; i++)
    smin += mn[i], snat += nt[i], nex += ex[i] != 0;
  if (avail >= snat) {
    int left = avail - snat, k = 0;
    for (int i = 0; i < n; i++) {
      out[i] = nt[i];
      if (ex[i]) {
        out[i] += left / nex + (k < left % nex);
        k++;
      }
    }
  } else if (avail >= smin) {
    int extra = avail - smin, want = snat - smin;
    for (int i = 0; i < n; i++) {
      int d = want > 0 ? (int)((gint64)extra * (nt[i] - mn[i]) / want) : 0;
      out[i] = mn[i] + d;
    }
  } else
    for (int i = 0; i < n; i++)
      out[i] = mn[i];
  return nex > 0;
}

static int kids(GtkWidget *w) {
  int n = 0;
  for (GtkWidget *c = w->first; c; c = c->next)
    n += c->visible && c->shown;
  return n;
}

static void box_sizes(GtkWidget *w, int along, int cross, int *out, int n) {
  const Box *b = w->p;
  int *mn = g_newa(int, n + 1), *nt = g_newa(int, n + 1), i = 0,
      o = b->horiz ? 0 : 1;
  char *ex = g_newa(char, n + 1);
  for (GtkWidget *c = w->first; c; c = c->next)
    if (c->visible && c->shown) {
      tg_measure(c, o, cross, &mn[i], &nt[i]);
      ex[i++] = (char)tg_expand(c, o);
    }
  scale_row(n, mn, nt, ex, along - b->spacing * MAX(0, n - 1), out, b->homog);
}

static void box_measure(GtkWidget *w, int o, int f, int *min, int *nat) {
  const Box *b = w->p;
  int n = kids(w), i = 0;
  if (o == (b->horiz ? 0 : 1)) {
    int bm = 0, bn = 0;
    for (GtkWidget *c = w->first; c; c = c->next) {
      int a, d;
      if (!c->visible || !c->shown)
        continue;
      tg_measure(c, o, f, &a, &d);
      *min += a, *nat += d;
      bm = MAX(bm, a), bn = MAX(bn, d);
    }
    if (b->homog)
      *min = bm * n, *nat = bn * n;
    *min += b->spacing * MAX(0, n - 1);
    *nat += b->spacing * MAX(0, n - 1);
    return;
  }
  int *sz = NULL;
  if (f >= 0 && b->horiz) {
    sz = g_newa(int, n + 1);
    box_sizes(w, f, -1, sz, n);
  }
  for (GtkWidget *c = w->first; c; c = c->next) {
    int a, d;
    if (!c->visible || !c->shown)
      continue;
    tg_measure(c, o, sz ? sz[i] : -1, &a, &d);
    *min = MAX(*min, a), *nat = MAX(*nat, d);
    i++;
  }
}

static void box_allocate(GtkWidget *w, int x, int y, int width, int height) {
  const Box *b = w->p;
  int n = kids(w), i = 0, *sz = g_newa(int, n + 1);
  box_sizes(w, b->horiz ? width : height, b->horiz ? -1 : width, sz, n);
  for (GtkWidget *c = w->first; c; c = c->next) {
    if (!c->visible || !c->shown)
      continue;
    tg_allocate(c, x, y, b->horiz ? sz[i] : width, b->horiz ? height : sz[i]);
    if (b->horiz)
      x += sz[i] + b->spacing;
    else
      y += sz[i] + b->spacing;
    i++;
  }
}

static GtkWidget *make_box(int kind, int horiz, int spacing) {
  GtkWidget *w = tg_new(kind, NULL);
  Box *b = w->p ? w->p : (w->p = g_new0(Box, 1));
  b->horiz = horiz;
  b->spacing = spacing;
  return w;
}
GtkWidget *gtk_box_new(GtkOrientation o, int s) {
  return make_box(K_BOX, o == GTK_ORIENTATION_HORIZONTAL, s);
}
void gtk_box_append(GtkBox *b, GtkWidget *c) { tg_attach(b, c, NULL); }
void gtk_box_prepend(GtkBox *b, GtkWidget *c) { tg_attach(b, c, b->first); }
void gtk_box_remove(GtkBox *b, GtkWidget *c) {
  (void)b;
  tg_detach(c);
}
void gtk_box_insert_child_after(GtkBox *b, GtkWidget *c, GtkWidget *a) {
  tg_attach(b, c, a ? a->next : b->first);
}
void gtk_box_set_spacing(GtkBox *b, int s) {
  ((Box *)b->p)->spacing = s;
  tg_layout(b);
}
void gtk_box_set_homogeneous(GtkBox *b, gboolean on) {
  ((Box *)b->p)->homog = on;
  tg_layout(b);
}

GtkWidget *gtk_grid_new(void) {
  GtkWidget *w = tg_new(K_GRID, NULL);
  w->p = g_new0(Grid, 1);
  return w;
}
void gtk_grid_attach(GtkGrid *g, GtkWidget *c, int col, int row, int cw,
                     int rh) {
  GridPos *p = g_new(GridPos, 1);
  *p = (GridPos){col, row, cw, rh};
  g_object_set_data_full(G_OBJECT(c), "tg-pos", p, g_free);
  tg_attach(g, c, NULL);
}
void gtk_grid_set_column_spacing(GtkGrid *g, guint s) {
  ((Grid *)g->p)->cs = (int)s;
  tg_layout(g);
}
void gtk_grid_set_row_spacing(GtkGrid *g, guint s) {
  ((Grid *)g->p)->rs = (int)s;
  tg_layout(g);
}
void gtk_grid_set_column_homogeneous(GtkGrid *g, gboolean on) {
  ((Grid *)g->p)->homog = on;
  tg_layout(g);
}

enum { MAXGRID = 256 };
typedef struct {
  int n, mn[MAXGRID], nt[MAXGRID], sz[MAXGRID];
  char ex[MAXGRID], used[MAXGRID];
} Lines;

static void grid_lines(GtkWidget *w, int o, Lines *l, const Lines *cols) {
  const Grid *g = w->p;
  int sp = o ? g->rs : g->cs;
  memset(l, 0, sizeof *l);
  for (int pass = 0; pass < 2; pass++)
    for (GtkWidget *c = w->first; c; c = c->next) {
      const GridPos *p = g_object_get_data(G_OBJECT(c), "tg-pos");
      int at = o ? p->row : p->col, span = o ? p->rh : p->cw, mn, nt, f = -1;
      if (!c->visible || !c->shown || at < 0 || at + span > MAXGRID ||
          (span > 1) != pass)
        continue;
      if (cols) {
        f = g->cs * (p->cw - 1);
        for (int i = 0; i < p->cw; i++)
          f += cols->sz[p->col + i];
      }
      tg_measure(c, o, f, &mn, &nt);
      l->n = MAX(l->n, at + span);
      gboolean ex = tg_expand(c, o);
      if (span == 1) {
        l->mn[at] = MAX(l->mn[at], mn);
        l->nt[at] = MAX(l->nt[at], nt);
        l->ex[at] |= (char)ex;
        l->used[at] = 1;
        continue;
      }
      int hm = sp * (span - 1), hn = hm, any = 0;
      for (int i = 0; i < span; i++)
        hm += l->mn[at + i], hn += l->nt[at + i], any |= l->ex[at + i],
            l->used[at + i] = 1;
      if (mn > hm)
        l->mn[at + span - 1] += mn - hm;
      if (nt > hn)
        l->nt[at + span - 1] += nt - hn;
      if (ex && !any)
        l->ex[at + span - 1] = 1;
    }
  for (int i = 0; i < l->n; i++)
    l->nt[i] = MAX(l->nt[i], l->mn[i]);
}

static int grid_gaps(const Lines *l, int sp) {
  int n = 0;
  for (int i = 0; i < l->n; i++)
    n += l->used[i];
  return sp * MAX(0, n - 1);
}

static void grid_measure(GtkWidget *w, int o, int f, int *min, int *nat) {
  const Grid *g = w->p;
  Lines *c = g_new(Lines, 2), *r = c + 1, *l = c;
  grid_lines(w, 0, c, NULL);
  if (o) {
    int cn = 0;
    for (int i = 0; i < c->n; i++)
      cn += c->nt[i];
    scale_row(c->n, c->mn, c->nt, c->ex, f >= 0 ? f - grid_gaps(c, g->cs) : cn,
              c->sz, g->homog);
    grid_lines(w, 1, r, c);
    l = r;
  }
  int bm = 0, bn = 0;
  for (int i = 0; i < l->n; i++)
    *min += l->mn[i], *nat += l->nt[i], bm = MAX(bm, l->mn[i]),
                                        bn = MAX(bn, l->nt[i]);
  if (!o && g->homog)
    *min = bm * l->n, *nat = bn * l->n;
  int gap = grid_gaps(l, o ? g->rs : g->cs);
  *min += gap;
  *nat += gap;
  g_free(c);
}

static void grid_allocate(GtkWidget *w, int x, int y, int width, int height) {
  const Grid *g = w->p;
  Lines *c = g_new(Lines, 2), *r = c + 1;
  int px[MAXGRID + 1], py[MAXGRID + 1];
  grid_lines(w, 0, c, NULL);
  scale_row(c->n, c->mn, c->nt, c->ex, width - grid_gaps(c, g->cs), c->sz,
            g->homog);
  grid_lines(w, 1, r, c);
  scale_row(r->n, r->mn, r->nt, r->ex, height - grid_gaps(r, g->rs), r->sz,
            FALSE);
  px[0] = x;
  py[0] = y;
  for (int i = 0; i < c->n; i++)
    px[i + 1] = px[i] + c->sz[i] + (c->used[i] ? g->cs : 0);
  for (int i = 0; i < r->n; i++)
    py[i + 1] = py[i] + r->sz[i] + (r->used[i] ? g->rs : 0);
  for (GtkWidget *k = w->first; k; k = k->next) {
    const GridPos *p = g_object_get_data(G_OBJECT(k), "tg-pos");
    if (k->visible && k->shown && p->col + p->cw <= c->n &&
        p->row + p->rh <= r->n)
      tg_allocate(k, px[p->col], py[p->row],
                  px[p->col + p->cw] - px[p->col] - g->cs,
                  py[p->row + p->rh] - py[p->row] - g->rs);
  }
  g_free(c);
}

static PangoLayout *label_layout(GtkWidget *w, int width) {
  Label *l = w->p;
  const Style *s = tg_style(w);
  if (!l->layout) {
    l->layout = pango_layout_new(tg_pango);
    pango_layout_set_text(l->layout, l->text ? l->text : "", -1);
    pango_layout_set_attributes(l->layout, l->attrs);
    pango_layout_set_ellipsize(l->layout, (PangoEllipsizeMode)l->ellipsize);
    pango_layout_set_wrap(l->layout, (PangoWrapMode)l->wrapmode);
    pango_layout_set_alignment(
        l->layout, l->justify == GTK_JUSTIFY_CENTER  ? PANGO_ALIGN_CENTER
                   : l->justify == GTK_JUSTIFY_RIGHT ? PANGO_ALIGN_RIGHT
                                                     : PANGO_ALIGN_LEFT);
    if (l->lines > 0)
      pango_layout_set_height(l->layout, -l->lines);
    else if (l->ellipsize && l->wrap)
      pango_layout_set_height(l->layout, -1);
    l->lsize = 0;
    l->lw = -1;
  }
  if (l->lsize != s->size || l->lweight != s->weight || l->lmono != s->mono) {
    tg_font(l->layout, s);
    l->lsize = s->size, l->lweight = s->weight, l->lmono = s->mono;
  }
  if (l->lw != width) {
    pango_layout_set_width(l->layout, width < 0 ? -1 : width * PANGO_SCALE);
    l->lw = width;
  }
  return l->layout;
}

static void label_measure(GtkWidget *w, int o, int f, int *min, int *nat) {
  Label *l = w->p;
  int a, b;
  if (o) {
    gboolean flex = l->wrap || l->ellipsize;
    if (f < 0 && flex && l->maxchars > 0) {
      pango_layout_get_pixel_size(label_layout(w, -1), &a, &b);
      f = MIN(a, l->maxchars * char_width(w));
    }
    pango_layout_get_pixel_size(label_layout(w, flex && f >= 0 ? f : -1), &a,
                                &b);
    *min = *nat = b;
    return;
  }
  pango_layout_get_pixel_size(label_layout(w, -1), &a, &b);
  *nat = *min = a;
  int cw =
      (l->maxchars > 0 || l->chars > 0 || l->ellipsize) ? char_width(w) : 0;
  if (l->wrap && l->wrapmode == PANGO_WRAP_WORD) {
    pango_layout_get_pixel_size(label_layout(w, 0), min, &b);
    *min = MIN(*min, a);
  } else if (l->wrap)
    *min = MIN(a, 3 * MAX(8, cw));
  else if (l->ellipsize)
    *min = MIN(a, 3 * cw);
  if (l->maxchars > 0 && (l->wrap || l->ellipsize))
    *nat = MAX(*min, MIN(*nat, l->maxchars * cw));
  if (l->chars > 0)
    *min = MAX(*min, MIN(l->chars * cw, MAX(*nat, l->chars * cw))),
    *nat = MAX(*nat, *min);
}

static void label_origin(GtkWidget *w, PangoLayout *p, int *x, int *y) {
  const Label *l = w->p;
  const Style *s = tg_style(w);
  PangoRectangle r;
  int iw = w->w - s->pad[1] - s->pad[3], ih = w->h - s->pad[0] - s->pad[2];
  pango_layout_get_pixel_extents(p, NULL, &r);
  *x = s->pad[3] + (int)((iw - r.width) * l->xalign) - r.x;
  *y = s->pad[0] + (int)MAX(0, (ih - r.height) * l->yalign);
}

static PangoLayout *label_final(GtkWidget *w) {
  const Label *l = w->p;
  const Style *s = tg_style(w);
  return label_layout(
      w, l->wrap || l->ellipsize ? MAX(0, w->w - s->pad[1] - s->pad[3]) : -1);
}

static void label_paint(GtkWidget *w, cairo_t *cr) {
  Label *l = w->p;
  PangoLayout *p = label_final(w);
  const Style *s = tg_style(w);
  int x, y;
  label_origin(w, p, &x, &y);
  if (l->sel0 != l->sel1) {
    int a = MIN(l->sel0, l->sel1), b = MAX(l->sel0, l->sel1);
    PangoLayoutIter *it = pango_layout_get_iter(p);
    cairo_set_source_rgba(cr, .07, .63, .6, .6);
    do {
      PangoLayoutLine *ln = pango_layout_iter_get_line_readonly(it);
      PangoRectangle r;
      int *rg, n;
      pango_layout_iter_get_line_extents(it, NULL, &r);
      if (b <= ln->start_index || a > ln->start_index + ln->length)
        continue;
      pango_layout_line_get_x_ranges(ln, MAX(a, ln->start_index),
                                     MIN(b, ln->start_index + ln->length), &rg,
                                     &n);
      for (int i = 0; i < n; i++)
        cairo_rectangle(cr, x + rg[2 * i] / (double)PANGO_SCALE,
                        y + r.y / (double)PANGO_SCALE,
                        (rg[2 * i + 1] - rg[2 * i]) / (double)PANGO_SCALE,
                        r.height / (double)PANGO_SCALE);
      g_free(rg);
      cairo_fill(cr);
    } while (pango_layout_iter_next_line(it));
    pango_layout_iter_free(it);
  }
  cairo_move_to(cr, x, y);
  tg_rgba(cr, &s->color, 1);
  pango_cairo_show_layout(cr, p);
}

static void label_dirty(GtkWidget *w, gboolean layout) {
  Label *l = w->p;
  int ow = w->w;
  g_clear_object(&l->layout);
  l->sel0 = l->sel1 = 0;
  tg_draw(w);
  (void)ow;
  if (layout)
    tg_layout(w);
}

GtkWidget *gtk_label_new(const char *t) {
  GtkWidget *w = tg_new(K_LABEL, NULL);
  Label *l = w->p = g_new0(Label, 1);
  l->text = g_strdup(t ? t : "");
  l->xalign = l->yalign = .5;
  return w;
}

static char *strip_mnemonic(const char *t, gunichar *m) {
  GString *s = g_string_new(NULL);
  *m = 0;
  for (; *t; t = g_utf8_next_char(t)) {
    if (*t == '_' && t[1]) {
      t++;
      if (*t != '_' && !*m)
        *m = g_unichar_tolower(g_utf8_get_char(t));
    }
    g_string_append_unichar(s, g_utf8_get_char(t));
  }
  return g_string_free(s, FALSE);
}

GtkWidget *gtk_label_new_with_mnemonic(const char *t) {
  gunichar m;
  char *s = strip_mnemonic(t, &m);
  GtkWidget *w = gtk_label_new(s);
  ((Label *)w->p)->mnemonic = m;
  g_free(s);
  return w;
}

const char *gtk_label_get_text(GtkLabel *w) { return ((Label *)w->p)->text; }
void gtk_label_set_text(GtkLabel *w, const char *t) {
  Label *l = w->p;
  t = t ? t : "";
  if (!l->attrs && !strcmp(l->text, t))
    return;
  g_clear_pointer(&l->attrs, pango_attr_list_unref);
  g_free(l->text);
  l->text = g_utf8_make_valid(t, -1);
  label_dirty(w, TRUE);
}
void gtk_label_set_markup(GtkLabel *w, const char *m) {
  Label *l = w->p;
  PangoAttrList *a = NULL;
  char *t = NULL;
  if (!pango_parse_markup(m, -1, 0, &a, &t, NULL, NULL)) {
    gtk_label_set_text(w, m);
    return;
  }
  g_clear_pointer(&l->attrs, pango_attr_list_unref);
  g_free(l->text);
  l->text = t;
  l->attrs = a;
  label_dirty(w, TRUE);
}
#define LSET(fn, type, field)                                                  \
  void gtk_label_set_##fn(GtkLabel *w, type v) {                               \
    ((Label *)w->p)->field = v;                                                \
    label_dirty(w, TRUE);                                                      \
  }
LSET(use_markup, gboolean, markup)
LSET(ellipsize, PangoEllipsizeMode, ellipsize)
LSET(justify, GtkJustification, justify)
LSET(lines, int, lines)
LSET(max_width_chars, int, maxchars)
LSET(width_chars, int, chars)
LSET(wrap, gboolean, wrap)
LSET(wrap_mode, PangoWrapMode, wrapmode)
LSET(xalign, float, xalign)
LSET(yalign, float, yalign)
void gtk_label_set_mnemonic_widget(GtkLabel *w, GtkWidget *m) {
  ((Label *)w->p)->mwidget = m;
}
void gtk_label_set_selectable(GtkLabel *w, gboolean on) {
  ((Label *)w->p)->selectable = on;
  w->focusable = on != 0;
}

static int label_index(GtkWidget *w, double px, double py) {
  PangoLayout *p = label_final(w);
  int x, y, i, t;
  label_origin(w, p, &x, &y);
  pango_layout_xy_to_index(p, (int)((px - x) * PANGO_SCALE),
                           (int)((py - y) * PANGO_SCALE), &i, &t);
  const char *s = pango_layout_get_text(p);
  while (t-- > 0 && s[i])
    i = (int)(g_utf8_next_char(s + i) - s);
  return i;
}

static GtkWidget *make_button(int kind) {
  GtkWidget *w = tg_new(kind, NULL);
  w->p = g_new0(Button, 1);
  w->focusable = 1;
  return w;
}

static void button_child(GtkWidget *w, GtkWidget *c) {
  Button *b = w->p;
  while (w->first)
    tg_detach(w->first);
  b->label = b->image = NULL;
  gtk_widget_remove_css_class(w, "image");
  if (c)
    tg_attach(w, c, NULL);
}

static void button_text(GtkWidget *w, const char *t, gboolean mn) {
  Button *b = w->p;
  char *s = mn ? strip_mnemonic(t, &b->mnemonic) : g_strdup(t ? t : "");
  if (b->label)
    gtk_label_set_text(b->label, s);
  else {
    GtkWidget *l = gtk_label_new(s);
    button_child(w, l);
    b->label = l;
    if (w->kind == K_CHECK)
      gtk_label_set_xalign(l, 0);
  }
  g_free(s);
}

GtkWidget *gtk_button_new(void) { return make_button(K_BUTTON); }
GtkWidget *gtk_button_new_with_label(const char *t) {
  GtkWidget *w = gtk_button_new();
  button_text(w, t, FALSE);
  return w;
}
GtkWidget *gtk_button_new_with_mnemonic(const char *t) {
  GtkWidget *w = gtk_button_new();
  button_text(w, t, TRUE);
  return w;
}
GtkWidget *gtk_button_new_from_icon_name(const char *n) {
  GtkWidget *w = gtk_button_new();
  gtk_button_set_icon_name(w, n);
  return w;
}
void gtk_button_set_label(GtkButton *w, const char *t) {
  button_text(w, t, FALSE);
}
void gtk_button_set_icon_name(GtkButton *w, const char *n) {
  Button *b = w->p;
  if (b->image) {
    gtk_image_set_from_icon_name(b->image, n);
    return;
  }
  GtkWidget *i = gtk_image_new_from_icon_name(n);
  button_child(w, i);
  b->image = i;
  gtk_widget_add_css_class(w, "image");
}
void gtk_button_set_child(GtkButton *w, GtkWidget *c) { button_child(w, c); }
GtkWidget *gtk_button_get_child(GtkButton *w) { return w->first; }
void gtk_actionable_set_action_name(GtkActionable *w, const char *n) {
  Button *b = w->p;
  g_free(b->action);
  b->action = g_strdup(n);
  tg_track(w);
}
gboolean tg_bound(GtkWidget *w) {
  if ((w->kind >= K_BUTTON && w->kind <= K_CHECK) && ((Button *)w->p)->action)
    return TRUE;
  for (GtkWidget *c = w->first; c; c = c->next)
    if (tg_bound(c))
      return TRUE;
  return FALSE;
}
GtkWidget *gtk_toggle_button_new(void) { return make_button(K_TOGGLE); }
GtkWidget *gtk_toggle_button_new_with_label(const char *t) {
  GtkWidget *w = gtk_toggle_button_new();
  button_text(w, t, FALSE);
  return w;
}
GtkWidget *gtk_check_button_new(void) { return make_button(K_CHECK); }
GtkWidget *gtk_check_button_new_with_label(const char *t) {
  GtkWidget *w = gtk_check_button_new();
  if (t)
    button_text(w, t, FALSE);
  return w;
}
GtkWidget *gtk_switch_new(void) {
  GtkWidget *w = make_button(K_SWITCH);
  w->valign = GTK_ALIGN_CENTER;
  return w;
}

static void set_active(GtkWidget *w, gboolean on) {
  Button *b = w->p;
  on = on != 0;
  if (b->active == on)
    return;
  b->active = on;
  tg_state(w, S_CHECKED, on);
  tg_draw(w);
  for (GSList *l = on ? b->group : NULL; l; l = l->next)
    if (l->data != w)
      set_active(l->data, FALSE);
  if (w->kind != K_SWITCH)
    g_signal_emit_by_name(w, "toggled");
  g_object_notify(G_OBJECT(w), "active");
}

gboolean gtk_toggle_button_get_active(GtkToggleButton *w) {
  return ((Button *)w->p)->active;
}
void gtk_toggle_button_set_active(GtkToggleButton *w, gboolean on) {
  set_active(w, on);
}
gboolean gtk_check_button_get_active(GtkCheckButton *w) {
  return ((Button *)w->p)->active;
}
void gtk_check_button_set_active(GtkCheckButton *w, gboolean on) {
  set_active(w, on);
}
gboolean gtk_switch_get_active(GtkSwitch *w) {
  return ((Button *)w->p)->active;
}
void gtk_switch_set_state(GtkSwitch *w, gboolean on) { set_active(w, on); }
void gtk_switch_set_active(GtkSwitch *w, gboolean on) {
  gboolean stop = FALSE;
  if (((Button *)w->p)->active == (on != 0))
    return;
  g_signal_emit_by_name(w, "state-set", on, &stop);
  if (!stop)
    set_active(w, on);
}
void gtk_check_button_set_child(GtkCheckButton *w, GtkWidget *c) {
  button_child(w, c);
}
void gtk_check_button_set_label(GtkCheckButton *w, const char *t) {
  button_text(w, t, FALSE);
}

static void group_leave(GtkWidget *w) {
  Button *b = w->p;
  if (!b->group)
    return;
  GSList *g = g_slist_remove(b->group, w);
  for (GSList *l = g; l; l = l->next)
    ((Button *)((GtkWidget *)l->data)->p)->group = g;
  b->group = NULL;
}
void gtk_check_button_set_group(GtkCheckButton *w, GtkCheckButton *o) {
  group_leave(w);
  ((Button *)w->p)->radio = TRUE;
  if (!o)
    return;
  ((Button *)o->p)->radio = TRUE;
  GSList *g = ((Button *)o->p)->group;
  if (!g)
    g = g_slist_prepend(NULL, o);
  g = g_slist_prepend(g, w);
  for (GSList *l = g; l; l = l->next)
    ((Button *)((GtkWidget *)l->data)->p)->group = g;
}

void tg_activate(GtkWidget *w) {
  if (!tg_usable(w))
    return;
  g_object_ref(w);
  if (w->kind == K_BUTTON) {
    Button *b = w->p;
    if (b->action) {
      char *a = g_strdup(b->action);
      GVariant *t = b->target ? g_variant_ref(b->target) : NULL;
      GtkWidget *top = w;
      while (top->parent)
        top = top->parent;
      GtkWidget *from = top->kind == K_POPOVER && top->win->transient
                            ? g_object_ref(top->win->transient)
                            : g_object_ref(w);
      if (top->kind == K_POPOVER)
        gtk_popover_popdown(top);
      tg_action(from, a, t);
      g_object_unref(from);
      if (t)
        g_variant_unref(t);
      g_free(a);
    }
    g_signal_emit_by_name(w, "clicked");
  } else if (w->kind == K_TOGGLE) {
    if (((Button *)w->p)->action)
      tg_action(w, ((Button *)w->p)->action, ((Button *)w->p)->target);
    else
      set_active(w, !((Button *)w->p)->active);
    g_signal_emit_by_name(w, "clicked");
  } else if (w->kind == K_CHECK) {
    if (!((Button *)w->p)->radio || !((Button *)w->p)->active)
      set_active(w, !((Button *)w->p)->active);
  } else if (w->kind == K_SWITCH)
    gtk_switch_set_active(w, !((Button *)w->p)->active);
  else if (w->kind == K_MENUBUTTON)
    gtk_menu_button_popup(w);
  else if (w->kind == K_LISTROW) {
    if (w->parent && !((RowP *)w->p)->noactivate)
      g_signal_emit_by_name(w->parent, "row-activated", w);
  } else if (w->kind == K_FLOWCHILD && w->parent)
    g_signal_emit_by_name(w->parent, "child-activated", w);
  g_object_unref(w);
}

GtkWidget *gtk_popover_menu_new_from_model(GMenuModel *m) {
  GtkWidget *w = tg_new(K_POPOVER, NULL);
  w->win = g_new0(Win, 1);
  w->win->w = w;
  w->win->dw = w->win->dh = -1;
  w->win->scale = 1;
  w->win->auto_hide = w->win->resizable = TRUE;
  Pop *p = w->p = g_new0(Pop, 1);
  p->m = m ? g_object_ref(m) : NULL;
  if (tg_small)
    gtk_widget_add_css_class(w, "tiny");
  return w;
}
void gtk_popover_set_has_arrow(GtkPopover *w, gboolean on) {
  w->win->arrow = on;
}
void gtk_popover_set_pointing_to(GtkPopover *w, const GdkRectangle *r) {
  Pop *p = w->p;
  p->has = r != NULL;
  if (r)
    p->x = r->x, p->y = r->y, p->w = MAX(1, r->width), p->h = MAX(1, r->height);
}

static GtkWidget *menu_item(GMenuModel *m, int i, GtkWidget *pop) {
  char *label = NULL, *action = NULL, *accel = NULL, *hide = NULL;
  GtkWidget *w = NULL;
  g_menu_model_get_item_attribute(m, i, "label", "s", &label);
  g_menu_model_get_item_attribute(m, i, "action", "s", &action);
  g_menu_model_get_item_attribute(m, i, "accel", "s", &accel);
  g_menu_model_get_item_attribute(m, i, "hidden-when", "s", &hide);
  gboolean en = FALSE, known = FALSE;
  GVariant *st = NULL;
  if (action)
    known = tg_action_state(pop, action, &en, &st);
  if (!hide || !((!known && !strcmp(hide, "action-missing")) ||
                 (!en && !strcmp(hide, "action-disabled")))) {
    w = gtk_button_new();
    Button *b = w->p;
    b->menuitem = TRUE;
    b->target = g_menu_model_get_item_attribute_value(m, i, "target", NULL);
    gtk_widget_add_css_class(w, "menuitem");
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
    GtkWidget *l = gtk_label_new_with_mnemonic(label ? label : "");
    b->mnemonic = ((Label *)l->p)->mnemonic;
    gtk_label_set_xalign(l, 0);
    l->hexpand = 1;
    tg_attach(box, l, NULL);
    if (accel) {
      GString *s = g_string_new(NULL);
      for (const char *p = accel; *p; p++) {
        if (g_str_has_prefix(p, "<Control>") ||
            g_str_has_prefix(p, "<Primary>"))
          g_string_append(s, "Ctrl+"), p += 8;
        else if (g_str_has_prefix(p, "<Shift>"))
          g_string_append(s, "Shift+"), p += 6;
        else if (g_str_has_prefix(p, "<Alt>"))
          g_string_append(s, "Alt+"), p += 4;
        else {
          static const char *const sym[][2] = {
              {"plus", "+"},   {"minus", "-"},    {"backslash", "\\"},
              {"slash", "/"},  {"asterisk", "*"}, {"comma", ","},
              {"period", "."}, {"question", "?"}};
          const char *n = p;
          for (gsize k = 0; k < G_N_ELEMENTS(sym); k++)
            if (!strcmp(p, sym[k][0]))
              n = sym[k][1];
          char *c = p[1] ? g_strdup(n) : g_ascii_strup(n, -1);
          g_string_append(s, c);
          g_free(c);
          break;
        }
      }
      GtkWidget *a = gtk_label_new(s->str);
      gtk_widget_add_css_class(a, "dim-label");
      tg_attach(box, a, NULL);
      g_string_free(s, TRUE);
    }
    if (st)
      box->ms = 18;
    tg_attach(w, box, NULL);
    if (action)
      gtk_actionable_set_action_name(w, action);
    if (action)
      w->sensitive = en != 0;
    if (st)
      b->active = b->target
                      ? g_variant_equal(st, b->target)
                      : g_variant_is_of_type(st, G_VARIANT_TYPE_BOOLEAN) &&
                            g_variant_get_boolean(st);
  }
  if (st)
    g_variant_unref(st);
  g_free(label);
  g_free(action);
  g_free(accel);
  g_free(hide);
  return w;
}

static void fill(GtkWidget *box, GMenuModel *m, GtkWidget *pop) {
  int n = g_menu_model_get_n_items(m);
  for (int i = 0; i < n; i++) {
    GMenuModel *sec = g_menu_model_get_item_link(m, i, G_MENU_LINK_SECTION);
    if (!sec)
      sec = g_menu_model_get_item_link(m, i, G_MENU_LINK_SUBMENU);
    if (sec) {
      GtkWidget *last = box->last, *sep = NULL;
      if (last) {
        sep = tg_new(K_WIDGET, NULL);
        sep->mt = sep->mb = 4;
        tg_attach(box, sep, NULL);
      }
      fill(box, sec, pop);
      if (sep && box->last == sep)
        tg_detach(sep);
      g_object_unref(sec);
      continue;
    }
    GtkWidget *w = menu_item(m, i, pop);
    if (w)
      tg_attach(box, w, NULL);
  }
}

void gtk_popover_popup(GtkPopover *w) {
  Win *n = w->win;
  Pop *p = w->p;
  if (n->surf || !n->transient)
    return;
  if (p->m) {
    while (w->first)
      tg_detach(w->first);
    GtkWidget *b = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    fill(b, p->m, w);
    GtkWidget *sw = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(sw, GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_propagate_natural_height(sw, TRUE);
    gtk_scrolled_window_set_child(sw, b);
    sw->vexpand = 1;
    tg_attach(w, sw, NULL);
  }
  int x, y;
  tg_abs(n->transient, &x, &y);
  n->px = x + (p->has ? p->x : 0);
  n->py = y + (p->has ? p->y : 0);
  n->pw = p->has ? p->w : n->transient->w;
  n->ph = p->has ? p->h : n->transient->h;
  w->visible = 1;
  wl_show(n);
  tg_action_changed();
}

void gtk_popover_popdown(GtkPopover *w) {
  if (!w->win->surf)
    return;
  wl_hide(w->win);
  tg_focus(w->win, NULL, FALSE);
  w->win->hover = w->win->grab = NULL;
  g_signal_emit_by_name(w, "closed");
}

GtkWidget *gtk_menu_button_new(void) {
  GtkWidget *w = make_button(K_MENUBUTTON);
  return w;
}
void gtk_menu_button_set_icon_name(GtkMenuButton *w, const char *n) {
  gtk_button_set_icon_name(w, n);
}
void gtk_menu_button_set_menu_model(GtkMenuButton *w, GMenuModel *m) {
  Button *b = w->p;
  if (b->popover)
    gtk_widget_unparent(b->popover);
  b->popover = gtk_popover_menu_new_from_model(m);
  tg_adopt(b->popover, w);
}
void gtk_menu_button_popup(GtkMenuButton *w) {
  Button *b = w->p;
  if (b->popover)
    b->popover->win->surf ? gtk_popover_popdown(b->popover)
                          : gtk_popover_popup(b->popover);
}

GtkWidget *gtk_image_new(void) {
  GtkWidget *w = tg_new(K_IMAGE, NULL);
  ((Image *)(w->p = g_new0(Image, 1)))->px = -1;
  return w;
}
static void image_clear(GtkWidget *w) {
  Image *i = w->p;
  g_clear_pointer(&i->icon, g_free);
  g_clear_object(&i->tex);
  tg_draw(w);
}
void gtk_image_set_from_icon_name(GtkImage *w, const char *n) {
  Image *i = w->p;
  if (n && !g_strcmp0(i->icon, n))
    return;
  image_clear(w);
  i->icon = g_strdup(n);
}
void gtk_image_set_from_gicon(GtkImage *w, GIcon *g) {
  char *n = g ? tg_gicon_name(g) : NULL;
  image_clear(w);
  ((Image *)w->p)->icon = n;
}
void gtk_image_set_from_paintable(GtkImage *w, GdkPaintable *p) {
  image_clear(w);
  ((Image *)w->p)->tex = p ? g_object_ref(p) : NULL;
}
void gtk_image_set_from_file(GtkImage *w, const char *f) {
  image_clear(w);
  if (f)
    ((Image *)w->p)->tex = gdk_texture_new_from_filename(f, NULL);
}
void gtk_image_set_pixel_size(GtkImage *w, int px) {
  Image *i = w->p;
  if (i->px != px) {
    i->px = px;
    tg_layout(w);
  }
}
GtkWidget *gtk_image_new_from_icon_name(const char *n) {
  GtkWidget *w = gtk_image_new();
  gtk_image_set_from_icon_name(w, n);
  return w;
}
GtkWidget *gtk_image_new_from_gicon(GIcon *g) {
  GtkWidget *w = gtk_image_new();
  gtk_image_set_from_gicon(w, g);
  return w;
}
GtkWidget *gtk_image_new_from_paintable(GdkPaintable *p) {
  GtkWidget *w = gtk_image_new();
  gtk_image_set_from_paintable(w, p);
  return w;
}

GtkWidget *gtk_spinner_new(void) {
  GtkWidget *w = tg_new(K_SPINNER, NULL);
  ((Image *)(w->p = g_new0(Image, 1)))->px = -1;
  return w;
}
static gboolean spin(gpointer d) {
  Image *i = ((GtkWidget *)d)->p;
  i->phase = (i->phase + 1) % 12;
  tg_draw(d);
  return G_SOURCE_CONTINUE;
}
void gtk_spinner_set_spinning(GtkSpinner *w, gboolean on) {
  Image *i = w->p;
  if (!on == !i->spin)
    return;
  i->spin = on != 0;
  if (on)
    i->tick = g_timeout_add(120, spin, w);
  else
    g_clear_handle_id(&i->tick, g_source_remove);
  tg_draw(w);
}
void gtk_spinner_start(GtkSpinner *w) { gtk_spinner_set_spinning(w, TRUE); }
void gtk_spinner_stop(GtkSpinner *w) { gtk_spinner_set_spinning(w, FALSE); }

GtkWidget *gtk_drawing_area_new(void) {
  GtkWidget *w = tg_new(K_DRAWING, NULL);
  w->p = g_new0(Drawing, 1);
  return w;
}
void gtk_drawing_area_set_content_width(GtkDrawingArea *w, int v) {
  if (((Drawing *)w->p)->cw != v) {
    ((Drawing *)w->p)->cw = v;
    tg_layout(w);
  }
}
void gtk_drawing_area_set_content_height(GtkDrawingArea *w, int v) {
  if (((Drawing *)w->p)->ch != v) {
    ((Drawing *)w->p)->ch = v;
    tg_layout(w);
  }
}
void gtk_drawing_area_set_draw_func(GtkDrawingArea *w, GtkDrawingAreaDrawFunc f,
                                    gpointer data, GDestroyNotify d) {
  Drawing *g = w->p;
  if (g->d)
    g->d(g->data);
  g->f = f, g->data = data, g->d = d;
  tg_draw(w);
}

GtkWidget *gtk_progress_bar_new(void) {
  GtkWidget *w = tg_new(K_PROGRESS, NULL);
  w->p = g_new0(Range, 1);
  return w;
}
void gtk_progress_bar_set_fraction(GtkProgressBar *w, double f) {
  Range *r = w->p;
  f = CLAMP(f, 0, 1);
  if ((int)(r->v * w->w) != (int)(f * w->w))
    tg_draw(w);
  r->v = f;
}
GtkWidget *gtk_scale_new_with_range(GtkOrientation o, double min, double max,
                                    double step) {
  GtkWidget *w = tg_new(K_SCALE, NULL);
  Range *r = w->p = g_new0(Range, 1);
  *r = (Range){.v = min,
               .min = min,
               .max = max,
               .step = step,
               .horiz = o == GTK_ORIENTATION_HORIZONTAL};
  w->focusable = 1;
  return w;
}
void gtk_scale_set_draw_value(GtkScale *w, gboolean on) { (void)w, (void)on; }
void gtk_scale_add_mark(GtkScale *w, double v, GtkPositionType p,
                        const char *m) {
  Range *r = w->p;
  (void)p, (void)m;
  r->mark = v;
  r->hasmark = TRUE;
}
double gtk_range_get_value(GtkRange *w) { return ((Range *)w->p)->v; }
void gtk_range_set_value(GtkRange *w, double v) {
  Range *r = w->p;
  v = CLAMP(v, r->min, r->max);
  if (v == r->v)
    return;
  r->v = v;
  tg_draw(w);
  g_signal_emit_by_name(w, "value-changed");
}

static void range_at(GtkWidget *w, double x, double y) {
  Range *r = w->p;
  double f =
      r->horiz ? (x - 8) / MAX(1, w->w - 16) : 1 - (y - 8) / MAX(1, w->h - 16);
  double v = r->min + CLAMP(f, 0, 1) * (r->max - r->min);
  if (r->hasmark && fabs(v - r->mark) < (r->max - r->min) * .015)
    v = r->mark;
  gtk_range_set_value(w, v);
}

GtkWidget *gtk_stack_new(void) {
  GtkWidget *w = tg_new(K_STACK, NULL);
  Stack *s = w->p = g_new0(Stack, 1);
  s->hh = s->vh = TRUE;
  return w;
}

static void switcher_update(GtkWidget *w);
static GSList *switchers;
static void stack_changed(GtkWidget *s) {
  for (GSList *l = switchers; l; l = l->next)
    if (((Button *)((GtkWidget *)l->data)->p)->popover == s)
      switcher_update(l->data);
}

static Page *page_of(GtkWidget *c) {
  GtkWidget *p = c ? g_object_get_data(G_OBJECT(c), "tg-page") : NULL;
  return p ? p->p : NULL;
}

GtkStackPage *gtk_stack_add_titled(GtkStack *s, GtkWidget *c, const char *name,
                                   const char *title) {
  GtkWidget *pg = tg_new(K_STACKPAGE, NULL);
  Page *p = pg->p = g_new0(Page, 1);
  Stack *st = s->p;
  p->name = g_strdup(name);
  p->title = g_strdup(title);
  p->child = c;
  p->stack = s;
  g_object_set_data_full(G_OBJECT(c), "tg-page", g_object_ref_sink(pg),
                         g_object_unref);
  tg_attach(s, c, NULL);
  if (!st->cur)
    st->cur = c;
  else
    c->shown = 0;
  stack_changed(s);
  return pg;
}
GtkStackPage *gtk_stack_add_named(GtkStack *s, GtkWidget *c, const char *name) {
  return gtk_stack_add_titled(s, c, name, NULL);
}
GtkStackPage *gtk_stack_get_page(GtkStack *s, GtkWidget *c) {
  (void)s;
  return g_object_get_data(G_OBJECT(c), "tg-page");
}
const char *gtk_stack_get_visible_child_name(GtkStack *s) {
  Page *p = page_of(((Stack *)s->p)->cur);
  return p ? p->name : NULL;
}
void gtk_stack_set_visible_child(GtkStack *s, GtkWidget *c) {
  Stack *st = s->p;
  GtkWidget *old = st->cur;
  if (c == old)
    return;
  st->cur = c;
  if (old)
    tg_show_child(old, FALSE);
  if (c)
    tg_show_child(c, TRUE);
  tg_layout(s);
  tg_draw(s);
  stack_changed(s);
  g_object_notify(G_OBJECT(s), "visible-child-name");
}
void gtk_stack_set_visible_child_name(GtkStack *s, const char *name) {
  for (GtkWidget *c = s->first; c; c = c->next) {
    Page *p = page_of(c);
    if (p && !g_strcmp0(p->name, name)) {
      gtk_stack_set_visible_child(s, c);
      return;
    }
  }
}
GtkWidget *gtk_stack_get_visible_child(GtkStack *s) {
  return ((Stack *)s->p)->cur;
}
void gtk_stack_add_child(GtkStack *s, GtkWidget *c) {
  gtk_stack_add_titled(s, c, NULL, NULL);
}
void gtk_stack_remove(GtkStack *s, GtkWidget *c) {
  if (c->parent != s)
    return;
  if (((Stack *)s->p)->cur == c)
    gtk_stack_set_visible_child(s, c->prev ? c->prev : c->next);
  c->shown = 1;
  tg_detach(c);
}
void gtk_stack_set_transition_type(GtkStack *s, GtkStackTransitionType t) {
  (void)s, (void)t;
}
void gtk_stack_set_hhomogeneous(GtkStack *s, gboolean on) {
  ((Stack *)s->p)->hh = on;
}
void gtk_stack_set_vhomogeneous(GtkStack *s, gboolean on) {
  ((Stack *)s->p)->vh = on;
}
void gtk_stack_set_interpolate_size(GtkStack *s, gboolean on) {
  (void)s, (void)on;
}
void gtk_stack_page_set_visible(GtkStackPage *p, gboolean on) {
  ((Page *)p->p)->hidden = !on;
  stack_changed(((Page *)p->p)->stack);
}

static void tab_clicked(GtkWidget *b, gpointer s) {
  gtk_stack_set_visible_child_name(s,
                                   g_object_get_data(G_OBJECT(b), "tg-name"));
  stack_changed(s);
}

static void switcher_update(GtkWidget *w) {
  GtkWidget *s = ((Button *)w->p)->popover;
  for (GtkWidget *c = s->first; c; c = c->next) {
    Page *p = page_of(c);
    if (!p || !p->title)
      continue;
    if (!p->tab) {
      p->tab = gtk_button_new_with_label(p->title);
      gtk_widget_add_css_class(p->tab, "tab");
      g_object_set_data(G_OBJECT(p->tab), "tg-name",
                        (gpointer)g_intern_string(p->name));
      g_signal_connect(p->tab, "clicked", G_CALLBACK(tab_clicked), s);
      tg_attach(w, p->tab, NULL);
    }
    gtk_widget_set_visible(p->tab, !p->hidden);
    tg_state(p->tab, S_CHECKED, c == ((Stack *)s->p)->cur);
  }
}

GtkWidget *gtk_stack_switcher_new(void) {
  GtkWidget *w = tg_new(K_SWITCHER, NULL);
  w->p = g_new0(Button, 1);
  return w;
}
void gtk_stack_switcher_set_stack(GtkStackSwitcher *w, GtkStack *s) {
  ((Button *)w->p)->popover = s;
  switchers = g_slist_prepend(switchers, w);
  switcher_update(w);
}

GtkWidget *gtk_notebook_new(void) {
  GtkWidget *w = make_box(K_NOTEBOOK, 0, 0),
            *t = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0),
            *s = gtk_stack_new();
  s->vexpand = 1;
  gtk_box_append(w, t);
  gtk_box_append(w, s);
  return w;
}
static void note_clicked(GtkWidget *b, gpointer s) {
  gtk_stack_set_visible_child_name(s,
                                   g_object_get_data(G_OBJECT(b), "tg-name"));
  for (GtkWidget *c = b->parent->first; c; c = c->next)
    tg_state(c, S_CHECKED, c == b);
}
int gtk_notebook_append_page(GtkNotebook *w, GtkWidget *c, GtkWidget *label) {
  GtkWidget *t = w->first, *s = w->last, *b = gtk_button_new();
  int n = 0;
  for (GtkWidget *i = t->first; i; i = i->next)
    n++;
  char *name = g_strdup_printf("%d", n);
  gtk_stack_add_named(s, c, name);
  button_child(b, label ? label : gtk_label_new(name));
  gtk_widget_add_css_class(b, "tab");
  g_object_set_data(G_OBJECT(b), "tg-name", (gpointer)g_intern_string(name));
  g_signal_connect(b, "clicked", G_CALLBACK(note_clicked), s);
  gtk_box_append(t, b);
  tg_state(b, S_CHECKED, !n);
  g_free(name);
  return n;
}

GType gtk_adjustment_get_type(void) {
  static GType t;
  if (!t) {
    t = g_type_register_static(
        G_TYPE_INITIALLY_UNOWNED, "GtkAdjustment",
        &(GTypeInfo){.class_size = sizeof(GObjectClass),
                     .instance_size = sizeof(GtkAdjustment)},
        0);
    g_signal_new("value-changed", t, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
                 G_TYPE_NONE, 0);
    g_signal_new("changed", t, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
                 G_TYPE_NONE, 0);
  }
  return t;
}
double gtk_adjustment_get_value(GtkAdjustment *a) { return a->value; }
double gtk_adjustment_get_upper(GtkAdjustment *a) { return a->upper; }
double gtk_adjustment_get_page_size(GtkAdjustment *a) { return a->page; }
double gtk_adjustment_get_lower(GtkAdjustment *a) { return a->lower; }
double gtk_adjustment_get_step_increment(GtkAdjustment *a) { return a->step; }
double gtk_adjustment_get_page_increment(GtkAdjustment *a) {
  return a->pageinc;
}
#define ASET(fn, field)                                                        \
  void gtk_adjustment_set_##fn(GtkAdjustment *a, double v) {                   \
    if (a->field == v)                                                         \
      return;                                                                  \
    a->field = v;                                                              \
    if (a->w)                                                                  \
      tg_draw(a->w);                                                           \
    g_signal_emit_by_name(a, "changed");                                       \
  }
ASET(lower, lower)
ASET(upper, upper)
ASET(page_size, page)
ASET(step_increment, step)
ASET(page_increment, pageinc)
GtkAdjustment *gtk_adjustment_new(double value, double lower, double upper,
                                  double step, double page_inc, double page) {
  GtkAdjustment *a = g_object_new(gtk_adjustment_get_type(), NULL);
  a->raw = TRUE;
  a->lower = lower, a->upper = upper, a->page = page;
  a->step = step, a->pageinc = page_inc;
  a->value = CLAMP(value, lower, MAX(lower, upper - page));
  return a;
}
void gtk_adjustment_set_value(GtkAdjustment *a, double v) {
  v = CLAMP(v, a->lower, MAX(a->lower, a->upper - a->page));
  if (!a->raw)
    v = floor(v);
  if (v == a->value)
    return;
  a->value = v;
  if (a->w && a->raw)
    tg_draw(a->w);
  else if (a->w)
    tg_scroll_child(a->w);
  g_signal_emit_by_name(a, "value-changed");
}
void gtk_adjustment_clamp_page(GtkAdjustment *a, double lo, double hi) {
  double v = a->value;
  if (hi > v + a->page)
    v = hi - a->page;
  if (lo < v)
    v = lo;
  gtk_adjustment_set_value(a, v);
}

GtkWidget *gtk_scrolled_window_new(void) {
  GtkWidget *w = tg_new(K_SCROLLED, NULL);
  Scrolled *s = w->p = g_new0(Scrolled, 1);
  s->h = g_object_ref_sink(g_object_new(gtk_adjustment_get_type(), NULL));
  s->v = g_object_ref_sink(g_object_new(gtk_adjustment_get_type(), NULL));
  s->h->w = s->v->w = w;
  s->hp = s->vp = GTK_POLICY_AUTOMATIC;
  s->minh = s->maxh = -1;
  return w;
}
GtkAdjustment *gtk_scrolled_window_get_hadjustment(GtkScrolledWindow *w) {
  return ((Scrolled *)w->p)->h;
}
GtkAdjustment *gtk_scrolled_window_get_vadjustment(GtkScrolledWindow *w) {
  return ((Scrolled *)w->p)->v;
}
void gtk_scrolled_window_set_child(GtkScrolledWindow *w, GtkWidget *c) {
  if (w->first)
    tg_detach(w->first);
  Scrolled *s = w->p;
  s->h->raw = s->v->raw =
      c && G_TYPE_CHECK_INSTANCE_TYPE(c, GTK_TYPE_SCROLLABLE);
  if (c)
    tg_attach(w, c, NULL);
  if (s->v->raw)
    g_object_set(c, "hadjustment", s->h, "vadjustment", s->v, NULL);
}
GtkWidget *gtk_scrolled_window_get_child(GtkScrolledWindow *w) {
  return w->first;
}
void gtk_scrolled_window_set_kinetic_scrolling(GtkScrolledWindow *w,
                                               gboolean on) {
  (void)w, (void)on;
}
void gtk_scrolled_window_set_policy(GtkScrolledWindow *w, GtkPolicyType h,
                                    GtkPolicyType v) {
  ((Scrolled *)w->p)->hp = (int)h;
  ((Scrolled *)w->p)->vp = (int)v;
  tg_layout(w);
}
void gtk_scrolled_window_set_min_content_height(GtkScrolledWindow *w, int h) {
  ((Scrolled *)w->p)->minh = h;
  tg_layout(w);
}
void gtk_scrolled_window_set_max_content_height(GtkScrolledWindow *w, int h) {
  ((Scrolled *)w->p)->maxh = h;
  tg_layout(w);
}
void gtk_scrolled_window_set_propagate_natural_height(GtkScrolledWindow *w,
                                                      gboolean on) {
  ((Scrolled *)w->p)->prop = on;
  tg_layout(w);
}

static void scrolled_measure(GtkWidget *w, int o, int f, int *min, int *nat) {
  const Scrolled *s = w->p;
  int a = 0, b = 0;
  if (s->v->raw)
    a = b = 32;
  else if (w->first)
    tg_measure(w->first, o, f, &a, &b);
  if (!o) {
    *min = s->hp == GTK_POLICY_NEVER ? a : MIN(a, 32);
    *nat = b;
    return;
  }
  *min = s->vp == GTK_POLICY_NEVER ? a : MAX(s->minh, 24);
  *nat = s->vp == GTK_POLICY_NEVER || s->prop ? b : *min;
  if (s->maxh >= 0)
    *nat = MIN(*nat, s->maxh);
  *nat = MAX(*nat, *min);
}

void tg_scroll_child(GtkWidget *w) {
  const Scrolled *s = w->p;
  const Style *st = tg_style(w);
  GtkWidget *c = w->first;
  if (c && c->visible) {
    if (w->win || !tg_win(w) || tg_win(w)->need_layout) {
      tg_layout(w);
      return;
    }
    int x = st->pad[3] + st->bw - (int)s->h->value,
        y = st->pad[0] + st->bw - (int)s->v->value;
    c->x = x + c->ms;
    c->y = y + c->mt;
    ls_scrolled(c);
  }
  tg_draw(w);
}

static void scrolled_allocate(GtkWidget *w, int x, int y, int width,
                              int height) {
  Scrolled *s = w->p;
  GtkWidget *c = w->first;
  if (!c || !c->visible)
    return;
  if (s->v->raw) {
    tg_allocate(c, x, y, width, height);
    return;
  }
  int mw, nw, mh, nh, cw = width, ch = height;
  tg_measure(c, 0, -1, &mw, &nw);
  if (s->hp != GTK_POLICY_NEVER)
    cw = MAX(width, mw);
  tg_measure(c, 1, cw, &mh, &nh);
  if (s->vp != GTK_POLICY_NEVER)
    ch = MAX(height, c->kind == K_TEXTVIEW || c->kind >= K_LISTVIEW ? nh : mh);
  double ov = s->v->value;
  gboolean ch1 = s->v->upper != ch || s->v->page != height;
  s->h->upper = cw, s->h->page = width;
  s->v->upper = ch, s->v->page = height;
  s->h->value = CLAMP(s->h->value, 0, MAX(0, cw - width));
  s->v->value = CLAMP(s->v->value, 0, MAX(0, ch - height));
  tg_allocate(c, x - (int)s->h->value, y - (int)s->v->value, cw, ch);
  if (ch1) {
    tg_draw(w);
    g_signal_emit_by_name(s->v, "changed");
  }
  if (ov != s->v->value)
    g_signal_emit_by_name(s->v, "value-changed");
}

static gboolean bar(GtkWidget *w, double *y, double *h) {
  const Scrolled *s = w->p;
  if (s->vp == GTK_POLICY_NEVER || s->vp == GTK_POLICY_EXTERNAL ||
      s->v->upper <= s->v->page || s->v->page <= 0)
    return FALSE;
  *h = MAX(24, w->h * s->v->page / s->v->upper);
  *y = (w->h - *h) * s->v->value / (s->v->upper - s->v->page);
  return TRUE;
}

gboolean tg_bar_hit(GtkWidget *w, double x, double y) {
  double a, b;
  (void)y;
  return x >= w->w - 9 && bar(w, &a, &b);
}

static void scrolled_paint(GtkWidget *w, cairo_t *cr) {
  const Scrolled *s = w->p;
  double y, h;
  cairo_save(cr);
  cairo_rectangle(cr, 0, 0, w->w, w->h);
  cairo_clip(cr);
  if (w->first)
    tg_paint(w->first, cr);
  cairo_restore(cr);
  if (bar(w, &y, &h)) {
    tg_round(cr, w->w - 7, y + 1, 5, h - 2, 3);
    cairo_set_source_rgba(cr, .46, .49, .65, s->drag ? 1 : .7);
    cairo_fill(cr);
  }
  if (s->hp != GTK_POLICY_NEVER && s->hp != GTK_POLICY_EXTERNAL &&
      s->h->upper > s->h->page) {
    double k = MAX(24, w->w * s->h->page / s->h->upper),
           x = (w->w - k) * s->h->value / (s->h->upper - s->h->page);
    tg_round(cr, x + 1, w->h - 7, k - 2, 5, 3);
    cairo_set_source_rgba(cr, .46, .49, .65, .7);
    cairo_fill(cr);
  }
}

void tg_scroll_to(GtkWidget *w, int x, int y, int width, int height) {
  for (GtkWidget *i = w; i->parent; i = i->parent) {
    if (i->parent->kind == K_SCROLLED && i->parent->first == i) {
      Scrolled *s = i->parent->p;
      if (s->v->raw)
        return;
      if (s->v->page > 0)
        gtk_adjustment_clamp_page(s->v, y + i->mt, y + height + i->mt);
      if (s->h->page > 0 && s->h->upper > s->h->page)
        gtk_adjustment_clamp_page(s->h, x, x + MIN(width, s->h->page));
    }
    x += i->x;
    y += i->y;
  }
}

GtkWidget *gtk_header_bar_new(void) {
  GtkWidget *w = tg_new(K_HEADERBAR, NULL);
  Header *h = w->p = g_new0(Header, 1);
  h->start = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
  h->end = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
  h->title = h->own = gtk_label_new("");
  gtk_widget_add_css_class(h->own, "heading");
  gtk_label_set_ellipsize(h->own, PANGO_ELLIPSIZE_END);
  h->start->valign = h->end->valign = h->title->valign = GTK_ALIGN_CENTER;
  tg_attach(w, h->start, NULL);
  tg_attach(w, h->title, NULL);
  tg_attach(w, h->end, NULL);
  return w;
}
void gtk_header_bar_pack_start(GtkHeaderBar *w, GtkWidget *c) {
  tg_attach(((Header *)w->p)->start, c, NULL);
}
void gtk_header_bar_pack_end(GtkHeaderBar *w, GtkWidget *c) {
  GtkWidget *e = ((Header *)w->p)->end;
  tg_attach(e, c, e->first);
}
void gtk_header_bar_set_title_widget(GtkHeaderBar *w, GtkWidget *c) {
  Header *h = w->p;
  if (h->title)
    tg_detach(h->title);
  h->own = NULL;
  h->title = c;
  if (c) {
    c->valign = GTK_ALIGN_CENTER;
    tg_attach(w, c, h->end);
  }
}
static void toggle_max(GtkWidget *w) {
  Win *n = tg_win(w);
  if (n)
    wl_max(n, !n->maximized);
}
static void minimize(GtkWidget *w) {
  if (tg_win(w))
    wl_min(tg_win(w));
}
static void close_clicked(GtkWidget *w) {
  gtk_window_close(gtk_widget_get_root(w));
}
void tg_bar_buttons(GtkWidget *w) {
  Header *h = w->p;
  if (w->kind != K_HEADERBAR || h->buttons)
    return;
  h->buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
  static const char *const names[] = {"window-minimize-symbolic",
                                      "window-maximize-symbolic",
                                      "window-close-symbolic"};
  static const GCallback act[] = {G_CALLBACK(minimize), G_CALLBACK(toggle_max),
                                  G_CALLBACK(close_clicked)};
  for (int i = 0; i < 3; i++) {
    GtkWidget *b = gtk_button_new_from_icon_name(names[i]);
    gtk_widget_add_css_class(b, "titlebutton");
    b->focusable = 0;
    g_signal_connect(b, "clicked", act[i], NULL);
    tg_attach(h->buttons, b, NULL);
  }
  tg_attach(h->end, h->buttons, NULL);
}

void tg_bar_only_close(GtkWidget *w) {
  const Header *h = w->p;
  if (w->kind != K_HEADERBAR || !h->buttons)
    return;
  gtk_widget_set_visible(h->buttons->first, FALSE);
  gtk_widget_set_visible(h->buttons->first->next, FALSE);
}

static void header_measure(GtkWidget *w, int o, int f, int *min, int *nat) {
  const Header *h = w->p;
  int a[3] = {0}, b[3] = {0};
  (void)f;
  tg_measure(h->start, o, -1, &a[0], &b[0]);
  if (h->title)
    tg_measure(h->title, o, -1, &a[1], &b[1]);
  tg_measure(h->end, o, -1, &a[2], &b[2]);
  if (o) {
    *min = MAX(a[0], MAX(a[1], a[2]));
    *nat = MAX(b[0], MAX(b[1], b[2]));
  } else {
    *min = a[0] + a[1] + a[2] + 12;
    *nat = 2 * MAX(b[0], b[2]) + b[1] + 12;
  }
}

static void header_allocate(GtkWidget *w, int x, int y, int width, int height) {
  const Header *h = w->p;
  int a, s, e, t = 0, tm = 0;
  Win *n = tg_win(w);
  if (h->own && n &&
      g_strcmp0(n->title ? n->title : "", gtk_label_get_text(h->own))) {
    gtk_label_set_text(h->own, n->title);
    n->need_layout = FALSE;
  }
  tg_measure(h->start, 0, -1, &a, &s);
  tg_measure(h->end, 0, -1, &a, &e);
  if (h->title)
    tg_measure(h->title, 0, -1, &tm, &t);
  int room = MAX(0, width - s - e - 12);
  t = MIN(t, room);
  int tx = (width - t) / 2;
  tx = CLAMP(tx, s + 6, MAX(s + 6, width - e - 6 - t));
  tg_allocate(h->start, x, y, s, height);
  tg_allocate(h->end, x + width - e, y, e, height);
  if (h->title)
    tg_allocate(h->title, x + tx, y, t, height);
}

GtkWidget *gtk_paned_new(GtkOrientation o) {
  GtkWidget *w = tg_new(K_PANED, NULL);
  Paned *p = w->p = g_new0(Paned, 1);
  p->horiz = o == GTK_ORIENTATION_HORIZONTAL;
  p->pos = -1;
  return w;
}
void gtk_paned_set_start_child(GtkPaned *w, GtkWidget *c) {
  Paned *p = w->p;
  if (p->a)
    tg_detach(p->a);
  p->a = c;
  if (c)
    tg_attach(w, c, w->first);
}
void gtk_paned_set_end_child(GtkPaned *w, GtkWidget *c) {
  Paned *p = w->p;
  if (p->b)
    tg_detach(p->b);
  p->b = c;
  if (c)
    tg_attach(w, c, NULL);
}
void gtk_paned_set_position(GtkPaned *w, int v) {
  ((Paned *)w->p)->pos = v;
  tg_layout(w);
}
void gtk_paned_set_resize_start_child(GtkPaned *w, gboolean on) {
  ((Paned *)w->p)->resize_a = on;
}
void gtk_paned_set_shrink_start_child(GtkPaned *w, gboolean on) {
  (void)w, (void)on;
}
void gtk_paned_set_shrink_end_child(GtkPaned *w, gboolean on) {
  (void)w, (void)on;
}

enum { HANDLE = 5 };
static gboolean paned_both(const Paned *p) {
  return p->a && p->a->visible && p->b && p->b->visible;
}
static void paned_measure(GtkWidget *w, int o, int f, int *min, int *nat) {
  const Paned *p = w->p;
  int a = 0, b = 0, c = 0, d = 0;
  (void)f;
  if (p->a)
    tg_measure(p->a, o, -1, &a, &b);
  if (p->b)
    tg_measure(p->b, o, -1, &c, &d);
  if (o == (p->horiz ? 0 : 1)) {
    *min = a + c + (paned_both(p) ? HANDLE : 0);
    *nat = (p->pos >= 0 ? MAX(a, p->pos) : b) + d + HANDLE;
  } else
    *min = MAX(a, c), *nat = MAX(b, d);
}
static void paned_allocate(GtkWidget *w, int x, int y, int width, int height) {
  Paned *p = w->p;
  if (!paned_both(p)) {
    GtkWidget *c = p->a && p->a->visible ? p->a : p->b;
    if (c)
      tg_allocate(c, x, y, width, height);
    return;
  }
  int o = p->horiz ? 0 : 1, full = p->horiz ? width : height, a, an, b, bn;
  tg_measure(p->a, o, -1, &a, &an);
  tg_measure(p->b, o, -1, &b, &bn);
  int pos = p->pos < 0 ? (p->resize_a ? (full - HANDLE) / 2 : an) : p->pos;
  pos = MAX(a, MIN(pos, full - HANDLE - b));
  if (p->horiz) {
    tg_allocate(p->a, x, y, pos, height);
    tg_allocate(p->b, x + pos + HANDLE, y, width - pos - HANDLE, height);
  } else {
    tg_allocate(p->a, x, y, width, pos);
    tg_allocate(p->b, x, y + pos + HANDLE, width, height - pos - HANDLE);
  }
}
static int paned_at(GtkWidget *w) {
  const Paned *p = w->p;
  return !paned_both(p) ? -1000
         : p->horiz     ? p->a->x + p->a->w + p->a->me
                        : p->a->y + p->a->h + p->a->mb;
}

static void draw_text(GtkWidget *w, cairo_t *cr, const char *t, int x) {
  PangoLayout *l = pango_layout_new(tg_pango);
  int h;
  tg_font(l, tg_style(w));
  pango_layout_set_text(l, t, -1);
  pango_layout_get_pixel_size(l, NULL, &h);
  cairo_move_to(cr, x, (w->h - h) / 2);
  pango_cairo_show_layout(cr, l);
  g_object_unref(l);
}

static void draw_check(cairo_t *cr, double x, double y, double s) {
  cairo_set_line_width(cr, MAX(1.5, s / 7));
  cairo_move_to(cr, x + s * .22, y + s * .52);
  cairo_line_to(cr, x + s * .42, y + s * .72);
  cairo_line_to(cr, x + s * .8, y + s * .28);
  cairo_stroke(cr);
}

static void drop_text(GtkWidget *w) {
  Drop *d = w->p;
  char *s = NULL;
  gpointer i = d->m && d->sel != GTK_INVALID_LIST_POSITION
                   ? g_list_model_get_item(d->m, d->sel)
                   : NULL;
  if (i) {
    s = g_strdup(gtk_string_object_get_string(i));
    g_object_unref(i);
  }
  gtk_label_set_text(d->label, s ? s : "");
  g_free(s);
}

static void drop_items(GtkWidget *w) {
  drop_text(w);
  tg_layout(w);
}

GtkWidget *gtk_drop_down_new(GListModel *m, GtkExpression *e) {
  GtkWidget *w = tg_new(K_DROPDOWN, NULL);
  Drop *d = w->p = g_new0(Drop, 1);
  g_free(e);
  w->focusable = 1;
  d->m = m;
  d->sel = m && g_list_model_get_n_items(m) ? 0 : GTK_INVALID_LIST_POSITION;
  d->label = gtk_label_new("");
  gtk_label_set_xalign(d->label, 0);
  gtk_label_set_ellipsize(d->label, PANGO_ELLIPSIZE_END);
  tg_attach(w, d->label, NULL);
  if (m)
    g_signal_connect_object(m, "items-changed", G_CALLBACK(drop_items), w,
                            G_CONNECT_SWAPPED);
  drop_text(w);
  return w;
}
GtkWidget *gtk_drop_down_new_from_strings(const char *const *s) {
  return gtk_drop_down_new(G_LIST_MODEL(gtk_string_list_new(s)), NULL);
}
guint gtk_drop_down_get_selected(GtkDropDown *w) { return ((Drop *)w->p)->sel; }
void gtk_drop_down_set_selected(GtkDropDown *w, guint i) {
  Drop *d = w->p;
  if (i >= g_list_model_get_n_items(d->m))
    i = GTK_INVALID_LIST_POSITION;
  if (d->sel == i)
    return;
  d->sel = i;
  drop_text(w);
  g_object_notify(G_OBJECT(w), "selected");
}
void gtk_drop_down_set_enable_search(GtkDropDown *w, gboolean on) {
  ((Drop *)w->p)->search = on;
}
void gtk_drop_down_set_search_match_mode(GtkDropDown *w,
                                         GtkStringFilterMatchMode m) {
  (void)w, (void)m;
}
GtkExpression *gtk_property_expression_new(GType t, GtkExpression *e,
                                           const char *n) {
  (void)t, (void)e, (void)n;
  return NULL;
}

static void drop_setup(GtkListItemFactory *f, GtkListItem *i, gpointer d) {
  (void)f, (void)d;
  GtkWidget *l = gtk_label_new("");
  gtk_label_set_xalign(l, 0);
  gtk_list_item_set_child(i, l);
}
static void drop_bind(GtkListItemFactory *f, GtkListItem *i, gpointer d) {
  (void)f, (void)d;
  gtk_label_set_text(gtk_list_item_get_child(i),
                     gtk_string_object_get_string(gtk_list_item_get_item(i)));
}
static gboolean drop_match(gpointer item, gpointer e) {
  const char *t = gtk_editable_get_text(e);
  if (!*t)
    return TRUE;
  char *a = g_utf8_casefold(gtk_string_object_get_string(item), -1),
       *b = g_utf8_casefold(t, -1);
  gboolean r = strstr(a, b) != NULL;
  g_free(a);
  g_free(b);
  return r;
}
static void drop_picked(GtkWidget *list, guint pos, GtkWidget *w) {
  Drop *d = w->p;
  GListModel *m = g_object_get_data(G_OBJECT(list), "tg-model");
  gpointer it = g_list_model_get_item(m, pos);
  guint n = g_list_model_get_n_items(d->m), hit = GTK_INVALID_LIST_POSITION;
  if ((GListModel *)m == d->m)
    hit = pos;
  else
    for (guint i = 0; i < n && it && hit == GTK_INVALID_LIST_POSITION; i++) {
      gpointer x = g_list_model_get_item(d->m, i);
      if (x == it || (x && !strcmp(gtk_string_object_get_string(x),
                                   gtk_string_object_get_string(it))))
        hit = i;
      g_clear_object(&x);
    }
  g_clear_object(&it);
  gtk_popover_popdown(d->pop);
  gtk_drop_down_set_selected(w, hit);
}
static void drop_refilter(GtkWidget *e, GtkFilter *f) {
  (void)e;
  gtk_filter_changed(f, GTK_FILTER_CHANGE_DIFFERENT);
}
static void drop_enter(GtkWidget *e, GtkWidget *w) {
  (void)e;
  Drop *d = w->p;
  if (g_list_model_get_n_items(
          g_object_get_data(G_OBJECT(d->list), "tg-model")))
    drop_picked(d->list, 0, w);
}

static void drop_open(GtkWidget *w) {
  Drop *d = w->p;
  if (d->pop)
    gtk_widget_unparent(d->pop);
  d->pop = gtk_popover_menu_new_from_model(NULL);
  tg_adopt(d->pop, w);
  GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4),
            *sw = gtk_scrolled_window_new();
  GListModel *m = d->m;
  GtkFilter *f = NULL;
  if (d->search) {
    d->entry = gtk_search_entry_new();
    gtk_box_append(box, d->entry);
    f = gtk_custom_filter_new(drop_match, d->entry, NULL);
    m = G_LIST_MODEL(gtk_filter_list_model_new(g_object_ref(m), f));
    g_signal_connect(d->entry, "changed", G_CALLBACK(drop_refilter), f);
    g_signal_connect(d->entry, "activate", G_CALLBACK(drop_enter), w);
  }
  GtkListItemFactory *fac = gtk_signal_list_item_factory_new();
  g_signal_connect(fac, "setup", G_CALLBACK(drop_setup), NULL);
  g_signal_connect(fac, "bind", G_CALLBACK(drop_bind), NULL);
  GtkSingleSelection *sel = gtk_single_selection_new(g_object_ref(m));
  if (d->sel != GTK_INVALID_LIST_POSITION)
    gtk_single_selection_set_selected(sel, d->sel);
  d->list = gtk_list_view_new(GTK_SELECTION_MODEL(sel), fac);
  g_object_set_data(G_OBJECT(d->list), "tg-single", d->list);
  g_object_set_data_full(G_OBJECT(d->list), "tg-model",
                         m == d->m ? g_object_ref(m) : m, g_object_unref);
  g_signal_connect(d->list, "activate", G_CALLBACK(drop_picked), w);
  int n = (int)g_list_model_get_n_items(m), rowh = char_width(w) * 2 + 10;
  gtk_scrolled_window_set_policy(sw, GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
  gtk_scrolled_window_set_propagate_natural_height(sw, TRUE);
  gtk_scrolled_window_set_max_content_height(sw, MIN(12, MAX(1, n)) *
                                                     MAX(rowh, 24));
  gtk_scrolled_window_set_child(sw, d->list);
  sw->reqw = MAX(80, w->w - 10);
  sw->vexpand = 1;
  gtk_box_append(box, sw);
  tg_attach(d->pop, box, NULL);
  gtk_popover_popup(d->pop);
  tg_focus(d->pop->win, d->search ? d->entry : d->list, FALSE);
  if (d->sel != GTK_INVALID_LIST_POSITION)
    gtk_list_view_scroll_to(d->list, d->sel, GTK_LIST_SCROLL_FOCUS, NULL);
}

static void drop_measure(GtkWidget *w, int o, int f, int *min, int *nat) {
  Drop *d = w->p;
  (void)f;
  tg_measure(d->label, o, -1, min, nat);
  if (o)
    return;
  guint n = d->m ? g_list_model_get_n_items(d->m) : 0;
  glong best = 0;
  for (guint i = 0; i < n; i++) {
    gpointer x = g_list_model_get_item(d->m, i);
    best = MAX(best, g_utf8_strlen(gtk_string_object_get_string(x), -1));
    g_object_unref(x);
  }
  *nat = MAX(*nat, (int)MIN(best, 40) * char_width(w)) + 18;
  *min = MIN(*min, *nat) + 18;
  *nat = MAX(*nat, *min);
}

static void row_unwrap(GtkWidget *l, GtkWidget *c) {
  ListB *b = l->p;
  if (c->kind != K_LISTROW && c->parent && c->parent->kind == K_LISTROW)
    c = c->parent;
  if (b->sel == c)
    b->sel = NULL;
  if (b->cursor == c)
    b->cursor = NULL;
  tg_detach(c);
}
GtkWidget *gtk_list_box_new(void) {
  GtkWidget *w = tg_new(K_LISTBOX, NULL);
  ((ListB *)(w->p = g_new0(ListB, 1)))->mode = GTK_SELECTION_SINGLE;
  return w;
}
GtkWidget *gtk_list_box_row_new(void) {
  GtkWidget *w = tg_new(K_LISTROW, NULL);
  w->p = g_new0(RowP, 1);
  w->focusable = 1;
  return w;
}
static void row_filter(GtkWidget *l, GtkWidget *r) {
  ListB *b = l->p;
  tg_show_child(r, !b->f || b->f(r, b->data));
}
void gtk_list_box_insert(GtkListBox *l, GtkWidget *c, int pos) {
  if (c->kind != K_LISTROW) {
    GtkWidget *r = gtk_list_box_row_new();
    tg_attach(r, c, NULL);
    c = r;
  }
  GtkWidget *before = pos < 0 ? NULL : l->first;
  for (; before && pos > 0; pos--)
    before = before->next;
  tg_attach(l, c, before);
  if (((ListB *)l->p)->f)
    row_filter(l, c);
}
void gtk_list_box_append(GtkListBox *l, GtkWidget *c) {
  gtk_list_box_insert(l, c, -1);
}
void gtk_list_box_remove(GtkListBox *l, GtkWidget *c) { row_unwrap(l, c); }
void gtk_list_box_remove_all(GtkListBox *l) {
  while (l->first)
    row_unwrap(l, l->first);
}
GtkListBoxRow *gtk_list_box_get_row_at_index(GtkListBox *l, int i) {
  GtkWidget *c = l->first;
  for (; c && i > 0; i--)
    c = c->next;
  return i < 0 ? NULL : c;
}
GtkListBoxRow *gtk_list_box_get_row_at_y(GtkListBox *l, int y) {
  for (GtkWidget *c = l->first; c; c = c->next)
    if (c->visible && c->shown && y >= c->y && y < c->y + c->h)
      return c;
  return NULL;
}
GtkListBoxRow *gtk_list_box_get_selected_row(GtkListBox *l) {
  return ((ListB *)l->p)->sel;
}
void gtk_list_box_select_row(GtkListBox *l, GtkListBoxRow *r) {
  ListB *b = l->p;
  if (b->mode == GTK_SELECTION_NONE || b->sel == r ||
      (r && ((RowP *)r->p)->noselect))
    return;
  if (b->sel)
    tg_state(b->sel, S_SELECTED, FALSE);
  b->sel = r;
  if (r) {
    b->cursor = r;
    tg_state(r, S_SELECTED, TRUE);
  }
  g_signal_emit_by_name(l, "row-selected", r);
}
void gtk_list_box_unselect_all(GtkListBox *l) {
  gtk_list_box_select_row(l, NULL);
}
void gtk_list_box_set_selection_mode(GtkListBox *l, GtkSelectionMode m) {
  ListB *b = l->p;
  if (m == GTK_SELECTION_NONE)
    gtk_list_box_select_row(l, NULL);
  b->mode = (int)m;
}
void gtk_list_box_set_filter_func(GtkListBox *l, GtkListBoxFilterFunc f,
                                  gpointer data, GDestroyNotify d) {
  ListB *b = l->p;
  (void)d;
  b->f = f;
  b->data = data;
  gtk_list_box_invalidate_filter(l);
}
void gtk_list_box_invalidate_filter(GtkListBox *l) {
  for (GtkWidget *c = l->first; c; c = c->next)
    row_filter(l, c);
}
void gtk_list_box_row_set_child(GtkListBoxRow *r, GtkWidget *c) {
  if (r->first)
    tg_detach(r->first);
  if (c)
    tg_attach(r, c, NULL);
}
GtkWidget *gtk_list_box_row_get_child(GtkListBoxRow *r) { return r->first; }
int gtk_list_box_row_get_index(GtkListBoxRow *r) {
  int n = 0;
  if (!r->parent)
    return -1;
  for (GtkWidget *c = r->prev; c; c = c->prev)
    n++;
  return n;
}
void gtk_list_box_row_set_activatable(GtkListBoxRow *r, gboolean on) {
  RowP *p = r->p;
  p->noactivate = !on;
  r->focusable = !(p->noactivate && p->noselect);
}
void gtk_list_box_row_set_selectable(GtkListBoxRow *r, gboolean on) {
  RowP *p = r->p;
  p->noselect = !on;
  r->focusable = !(p->noactivate && p->noselect);
}

GtkWidget *gtk_flow_box_new(void) {
  GtkWidget *w = tg_new(K_FLOWBOX, NULL);
  Flow *f = w->p = g_new0(Flow, 1);
  f->mode = GTK_SELECTION_SINGLE;
  f->max = 7;
  f->single = TRUE;
  return w;
}
void gtk_flow_box_append(GtkFlowBox *w, GtkWidget *c) {
  Flow *f = w->p;
  if (c->kind != K_FLOWCHILD) {
    GtkWidget *r = tg_new(K_FLOWCHILD, NULL);
    r->focusable = 1;
    tg_attach(r, c, NULL);
    c = r;
  }
  tg_attach(w, c, NULL);
  if (f->f)
    tg_show_child(c, f->f(c, f->data));
}
void gtk_flow_box_remove(GtkFlowBox *w, GtkWidget *c) {
  if (c->kind != K_FLOWCHILD && c->parent)
    c = c->parent;
  if (((Flow *)w->p)->sel == c)
    ((Flow *)w->p)->sel = NULL;
  tg_detach(c);
}
GtkFlowBoxChild *gtk_flow_box_get_child_at_index(GtkFlowBox *w, int i) {
  return gtk_list_box_get_row_at_index(w, i);
}
int gtk_flow_box_child_get_index(GtkFlowBoxChild *c) {
  return gtk_list_box_row_get_index(c);
}
void gtk_flow_box_set_activate_on_single_click(GtkFlowBox *w, gboolean on) {
  ((Flow *)w->p)->single = on;
}
void gtk_flow_box_set_column_spacing(GtkFlowBox *w, guint s) {
  ((Flow *)w->p)->cs = (int)s;
  tg_layout(w);
}
void gtk_flow_box_set_row_spacing(GtkFlowBox *w, guint s) {
  ((Flow *)w->p)->rs = (int)s;
  tg_layout(w);
}
void gtk_flow_box_set_homogeneous(GtkFlowBox *w, gboolean on) {
  ((Flow *)w->p)->homog = on;
  tg_layout(w);
}
void gtk_flow_box_set_max_children_per_line(GtkFlowBox *w, guint n) {
  ((Flow *)w->p)->max = (int)n;
  tg_layout(w);
}
void gtk_flow_box_set_selection_mode(GtkFlowBox *w, GtkSelectionMode m) {
  ((Flow *)w->p)->mode = (int)m;
}
void gtk_flow_box_set_filter_func(GtkFlowBox *w, GtkFlowBoxFilterFunc f,
                                  gpointer data, GDestroyNotify d) {
  Flow *b = w->p;
  (void)d;
  b->f = f;
  b->data = data;
  gtk_flow_box_invalidate_filter(w);
}
void gtk_flow_box_invalidate_filter(GtkFlowBox *w) {
  Flow *f = w->p;
  for (GtkWidget *c = w->first; c; c = c->next)
    tg_show_child(c, !f->f || f->f(c, f->data));
}

static int flow_layout(GtkWidget *w, int width, gboolean place, int ox,
                       int oy) {
  Flow *f = w->p;
  int mn = 0, nt = 0, n = kids(w), a, b;
  for (GtkWidget *c = w->first; c; c = c->next)
    if (c->visible && c->shown) {
      tg_measure(c, 0, -1, &a, &b);
      mn = MAX(mn, a), nt = MAX(nt, b);
    }
  if (!n)
    return 0;
  int cols = MAX(1, (width + f->cs) / MAX(1, nt + f->cs));
  cols = MIN(cols, MAX(1, f->max));
  f->cols = cols;
  int used = MIN(cols, MAX(1, n)), cw = (width - f->cs * (cols - 1)) / cols,
      y = 0, i = 0;
  (void)used;
  cw = MAX(cw, mn);
  for (GtkWidget *c = w->first; c;) {
    int h = 0, k = 0;
    GtkWidget *r = c;
    for (; r && k < cols; r = r->next)
      if (r->visible && r->shown) {
        tg_measure(r, 1, cw, &a, &b);
        h = MAX(h, b);
        k++;
      }
    if (!k)
      break;
    k = 0;
    for (GtkWidget *q = c; q != r; q = q->next)
      if (q->visible && q->shown && place)
        tg_allocate(q, ox + k++ * (cw + f->cs), oy + y, cw, h);
    y += h + f->rs;
    i++;
    c = r;
  }
  return i ? y - f->rs : 0;
}

static void pick_child(GtkWidget *w, GtkWidget *c) {
  Flow *f = w->p;
  if (f->mode == GTK_SELECTION_NONE || f->sel == c)
    return;
  if (f->sel)
    tg_state(f->sel, S_SELECTED, FALSE);
  f->sel = c;
  if (c)
    tg_state(c, S_SELECTED, TRUE);
}

void tg_measure_kind(GtkWidget *w, int o, int f, int *min, int *nat) {
  GtkWidget *c = w->first;
  int a = 0, b = 0;
  if (GTK_WIDGET_GET_CLASS(w)->measure) {
    GTK_WIDGET_GET_CLASS(w)->measure(w, (GtkOrientation)o, f, min, nat, &a, &b);
    return;
  }
  switch (w->kind) {
  case K_BOX:
  case K_NOTEBOOK:
    box_measure(w, o, f, min, nat);
    return;
  case K_GRID:
    grid_measure(w, o, f, min, nat);
    return;
  case K_LABEL:
    label_measure(w, o, f, min, nat);
    return;
  case K_ENTRY:
  case K_TEXTVIEW:
    ed_measure(w, o, f, min, nat);
    return;
  case K_SCROLLED:
    scrolled_measure(w, o, f, min, nat);
    return;
  case K_HEADERBAR:
    header_measure(w, o, f, min, nat);
    return;
  case K_PANED:
    paned_measure(w, o, f, min, nat);
    return;
  case K_DROPDOWN:
    drop_measure(w, o, f, min, nat);
    return;
  case K_LISTVIEW:
  case K_GRIDVIEW:
  case K_COLUMNVIEW:
  case K_ROW:
  case K_CELL:
    ls_measure(w, o, f, min, nat);
    return;
  case K_IMAGE:
  case K_SPINNER: {
    const Image *i = w->p;
    *min = *nat = i->px > 0 ? i->px : 16;
    return;
  }
  case K_DRAWING:
    *min = *nat = o ? ((Drawing *)w->p)->ch : ((Drawing *)w->p)->cw;
    return;
  case K_PROGRESS:
    *min = *nat = o ? 8 : 60;
    return;
  case K_SCALE: {
    const Range *r = w->p;
    *min = (o == 0) == r->horiz ? 60 : 20;
    *nat = (o == 0) == r->horiz ? 100 : 20;
    return;
  }
  case K_SWITCH: {
    Style s = tg_style_sub(w, "switch", 0);
    *min = *nat = o ? s.minh : s.minw;
    return;
  }
  case K_SWITCHER: {
    for (; c; c = c->next) {
      tg_measure(c, o, -1, &a, &b);
      if (o)
        *min = MAX(*min, a), *nat = MAX(*nat, b);
      else
        *min += a, *nat += b;
    }
    return;
  }
  case K_CHECK:
    if (c)
      tg_measure(c, o, f >= 0 && o ? MAX(0, f - 22) : -1, &a, &b);
    *min = o ? MAX(16, a) : a + (c ? 22 : 16);
    *nat = o ? MAX(16, b) : b + (c ? 22 : 16);
    return;
  case K_STACK: {
    const Stack *s = w->p;
    for (; c; c = c->next)
      if (c->visible && (c == s->cur || (o ? s->vh : s->hh))) {
        tg_measure(c, o, f, &a, &b);
        *min = MAX(*min, a), *nat = MAX(*nat, b);
      }
    return;
  }
  case K_WINDOW:
    for (; c; c = c->next) {
      tg_measure(c, o, f, &a, &b);
      if (o)
        *min += a, *nat += b;
      else
        *min = MAX(*min, a), *nat = MAX(*nat, b);
    }
    return;
  case K_LISTBOX:
    for (; c; c = c->next) {
      if (!c->visible || !c->shown)
        continue;
      tg_measure(c, o, f, &a, &b);
      if (o)
        *min += b, *nat += b;
      else
        *min = MAX(*min, a), *nat = MAX(*nat, b);
    }
    return;
  case K_FLOWBOX:
    if (o) {
      if (f < 0)
        tg_measure_kind(w, 0, -1, &a, &f);
      *min = *nat = flow_layout(w, f, FALSE, 0, 0);
      return;
    }
    for (int n = 0; c; c = c->next)
      if (c->visible && c->shown) {
        tg_measure(c, 0, -1, &a, &b);
        n++;
        *min = MAX(*min, a),
        *nat = MAX(*nat,
                   b * MIN(n, ((Flow *)w->p)->max) +
                       ((Flow *)w->p)->cs * (MIN(n, ((Flow *)w->p)->max) - 1));
      }
    return;
  default:
    for (; c; c = c->next) {
      tg_measure(c, o, f, &a, &b);
      *min = MAX(*min, a), *nat = MAX(*nat, b);
    }
  }
}

void tg_allocate_kind(GtkWidget *w, int width, int height) {
  const Style *s = tg_style(w);
  int x = s->pad[3] + s->bw, y = s->pad[0] + s->bw;
  GtkWidget *c = w->first;
  width = MAX(0, width - x - s->pad[1] - s->bw);
  height = MAX(0, height - y - s->pad[2] - s->bw);
  if (GTK_WIDGET_GET_CLASS(w)->size_allocate) {
    GTK_WIDGET_GET_CLASS(w)->size_allocate(w, width, height, -1);
    return;
  }
  switch (w->kind) {
  case K_BOX:
  case K_NOTEBOOK:
    box_allocate(w, x, y, width, height);
    return;
  case K_GRID:
    grid_allocate(w, x, y, width, height);
    return;
  case K_SCROLLED:
    scrolled_allocate(w, x, y, width, height);
    return;
  case K_HEADERBAR:
    header_allocate(w, x, y, width, height);
    return;
  case K_PANED:
    paned_allocate(w, x, y, width, height);
    return;
  case K_ENTRY:
  case K_TEXTVIEW:
    ed_allocate(w, width, height);
    return;
  case K_LISTVIEW:
  case K_GRIDVIEW:
  case K_COLUMNVIEW:
  case K_ROW:
  case K_CELL:
    ls_allocate(w, w->w, w->h);
    return;
  case K_CHECK:
    if (c)
      tg_allocate(c, x + 22, y, width - 22, height);
    return;
  case K_DROPDOWN:
    tg_allocate(c, x, y, width - 18, height);
    return;
  case K_STACK:
    if (((Stack *)w->p)->cur)
      tg_allocate(((Stack *)w->p)->cur, x, y, width, height);
    return;
  case K_FLOWBOX:
    flow_layout(w, width, TRUE, x, y);
    return;
  case K_SWITCHER:
    for (; c; c = c->next) {
      int a, b;
      tg_measure(c, 0, -1, &a, &b);
      tg_allocate(c, x, y, b, height);
      x += b;
    }
    return;
  case K_WINDOW:
    for (; c; c = c->next) {
      int a = height, b = 0;
      if (c == w->win->titlebar)
        tg_measure(c, 1, width, &b, &a);
      tg_allocate(c, x, y, width, MIN(a, height));
      y += a;
      height -= a;
    }
    return;
  case K_LISTBOX:
    for (; c; c = c->next) {
      int a, b;
      if (!c->visible || !c->shown)
        continue;
      tg_measure(c, 1, width, &a, &b);
      tg_allocate(c, x, y, width, b);
      y += b;
    }
    return;
  default:
    for (; c; c = c->next)
      tg_allocate(c, x, y, width, height);
  }
}

void tg_paint_kind(GtkWidget *w, cairo_t *cr) {
  const Style *s = tg_style(w);
  switch (w->kind) {
  case K_LABEL:
    label_paint(w, cr);
    return;
  case K_ENTRY:
  case K_TEXTVIEW:
    ed_paint(w, cr);
    return;
  case K_LISTVIEW:
  case K_GRIDVIEW:
  case K_COLUMNVIEW:
    ls_paint(w, cr);
    return;
  case K_SCROLLED:
    scrolled_paint(w, cr);
    return;
  case K_DRAWING: {
    const Drawing *d = w->p;
    if (d->f) {
      cairo_save(cr);
      cairo_rectangle(cr, 0, 0, w->w, w->h);
      cairo_clip(cr);
      d->f(w, cr, w->w, w->h, d->data);
      cairo_restore(cr);
    }
    return;
  }
  case K_IMAGE: {
    const Image *i = w->p;
    int px = i->px > 0 ? i->px : 16;
    double old = tg_alpha;
    if (!tg_usable(w))
      tg_alpha *= .4;
    cairo_surface_t *cs = i->tex    ? i->tex->cs
                          : i->icon ? tg_icon(i->icon, px)
                                    : NULL;
    if (cs)
      tg_paint_surface(cr, cs, (w->w - px) / 2, (w->h - px) / 2, px, px);
    tg_alpha = old;
    return;
  }
  case K_SPINNER: {
    const Image *i = w->p;
    if (!i->spin)
      return;
    double r = MIN(w->w, w->h) / 2.0 - 2;
    for (int k = 0; k < 8; k++) {
      double a = (k + i->phase * 8 / 12.0) * G_PI / 4;
      tg_rgba(cr, &s->color, (k + 1) / 8.0);
      cairo_rectangle(cr, floor(w->w / 2.0 + r * cos(a)) - 1,
                      floor(w->h / 2.0 + r * sin(a)) - 1, 2, 2);
      cairo_fill(cr);
    }
    return;
  }
  case K_PROGRESS: {
    Style t = tg_style_sub(w, "trough", 0), p = tg_style_sub(w, "progress", 0);
    double f = ((Range *)w->p)->v;
    int h = MIN(8, w->h), y = (w->h - h) / 2;
    tg_box(cr, &t, 0, y, w->w, h);
    tg_box(cr, &p, 1, y + 1, (w->w - 2) * f, h - 2);
    return;
  }
  case K_SCALE: {
    const Range *r = w->p;
    Style t = tg_style_sub(w, "trough", 0), p = tg_style_sub(w, "progress", 0),
          k = tg_style_sub(w, "slider", 0);
    double f = r->max > r->min ? (r->v - r->min) / (r->max - r->min) : 0;
    k.radius = 99;
    if (r->horiz) {
      int y = w->h / 2 - 3;
      tg_box(cr, &t, 8, y, w->w - 16, 6);
      tg_box(cr, &p, 8, y + 1, (w->w - 16) * f, 4);
      if (r->hasmark && r->max > r->min) {
        tg_rgba(cr, &s->color, .5);
        cairo_rectangle(
            cr, floor(8 + (w->w - 16) * (r->mark - r->min) / (r->max - r->min)),
            y + 9, 1, 4);
        cairo_fill(cr);
      }
      tg_box(cr, &k, 1 + (w->w - 16) * f, w->h / 2 - 7, 14, 14);
    } else {
      int x = w->w / 2 - 3;
      tg_box(cr, &t, x, 8, 6, w->h - 16);
      tg_box(cr, &p, x + 1, 8 + (w->h - 16) * (1 - f), 4, (w->h - 16) * f);
      tg_box(cr, &k, w->w / 2 - 7, 1 + (w->h - 16) * (1 - f), 14, 14);
    }
    return;
  }
  case K_SWITCH: {
    int d = w->h - 6;
    Style k = tg_style_sub(w, "slider", 0);
    k.radius = 99;
    tg_box(cr, &k, ((Button *)w->p)->active ? w->w - d - 3 : 3, 3, d, d);
    return;
  }
  case K_CHECK: {
    const Button *b = w->p;
    Style k = tg_style_sub(w, "check", 0);
    int y = w->first ? w->first->y + (MIN(w->first->h, 20) - 14) / 2
                     : (w->h - 14) / 2;
    if (b->radio)
      k.radius = 7;
    tg_box(cr, &k, 1, y, 14, 14);
    if (b->active) {
      tg_rgba(cr, &k.color, 1);
      if (b->radio) {
        cairo_arc(cr, 8, y + 7, 3, 0, 2 * G_PI);
        cairo_fill(cr);
      } else
        draw_check(cr, 1, y, 14);
    }
    break;
  }
  case K_BUTTON: {
    const Button *b = w->p;
    if (b->menuitem && b->active) {
      tg_rgba(cr, &s->color, 1);
      draw_check(cr, 6, (w->h - 13) / 2, 13);
    }
    break;
  }
  case K_DROPDOWN: {
    double x = w->w - s->pad[1] - 10, y = w->h / 2 - 2;
    tg_rgba(cr, &s->color, .8);
    cairo_move_to(cr, x, y);
    cairo_line_to(cr, x + 8, y);
    cairo_line_to(cr, x + 4, y + 5);
    cairo_fill(cr);
    break;
  }
  case K_PANED: {
    int p = paned_at(w);
    if (p >= 0) {
      cairo_set_source_rgba(cr, .055, .06, .08, 1);
      if (((Paned *)w->p)->horiz)
        cairo_rectangle(cr, p + 2, 0, 1, w->h);
      else
        cairo_rectangle(cr, 0, p + 2, w->w, 1);
      cairo_fill(cr);
    }
    break;
  }
  case K_MENUBUTTON:
    if (!w->first)
      draw_text(w, cr, "\342\211\241", s->pad[3]);
    break;
  }
  for (GtkWidget *c = w->first; c; c = c->next)
    tg_paint(c, cr);
  if (w->kind == K_LISTBOX && gtk_widget_has_css_class(w, "boxed-list")) {
    cairo_set_source_rgba(cr, .055, .06, .08, 1);
    gboolean any = FALSE;
    for (GtkWidget *c = w->first; c; c = c->next) {
      if (!c->visible || !c->shown)
        continue;
      if (any)
        cairo_rectangle(cr, c->x, c->y, c->w, 1);
      any = TRUE;
    }
    cairo_fill(cr);
  }
}

static gboolean pressable(GtkWidget *w) {
  return w->kind == K_BUTTON || w->kind == K_TOGGLE || w->kind == K_CHECK ||
         w->kind == K_SWITCH || w->kind == K_MENUBUTTON ||
         w->kind == K_DROPDOWN;
}

gboolean tg_press_kind(GtkWidget *w, double x, double y, int button, int n,
                       guint mods) {
  if (w->kind == K_ENTRY || w->kind == K_TEXTVIEW)
    return ed_press(w, x, y, button, n, mods);
  if (w->kind >= K_LISTVIEW)
    return ls_press(w, x, y, button, n, mods);
  if (button != 1)
    return FALSE;
  if (pressable(w)) {
    tg_state(w, S_ACTIVE, TRUE);
    if (w->kind == K_DROPDOWN) {
      tg_state(w, S_ACTIVE, FALSE);
      drop_open(w);
      return FALSE;
    }
    if (w->kind == K_MENUBUTTON) {
      tg_state(w, S_ACTIVE, FALSE);
      gtk_menu_button_popup(w);
      return FALSE;
    }
    return TRUE;
  }
  if (w->kind == K_LABEL && ((Label *)w->p)->selectable) {
    Label *l = w->p;
    l->sel0 = l->sel1 = label_index(w, x, y);
    if (n >= 2)
      l->sel0 = 0, l->sel1 = (int)strlen(pango_layout_get_text(label_final(w)));
    tg_draw(w);
    return TRUE;
  }
  if (w->kind == K_LISTROW && w->parent) {
    ListB *b = w->parent->p;
    b->cursor = w;
    gtk_list_box_select_row(w->parent, w);
    return TRUE;
  }
  if (w->kind == K_FLOWCHILD && w->parent) {
    pick_child(w->parent, w);
    if (!((Flow *)w->parent->p)->single && n == 2) {
      tg_activate(w);
      return FALSE;
    }
    return TRUE;
  }
  if (w->kind == K_SCALE) {
    range_at(w, x, y);
    return TRUE;
  }
  if (w->kind == K_SCROLLED) {
    Scrolled *s = w->p;
    double by, bh;
    if (!tg_bar_hit(w, x, y) || !bar(w, &by, &bh))
      return FALSE;
    s->drag = 1;
    s->grab = y >= by && y < by + bh ? y - by : bh / 2;
    tg_drag_kind(w, x, y);
    return TRUE;
  }
  if (w->kind == K_PANED) {
    int p = paned_at(w);
    double v = ((Paned *)w->p)->horiz ? x : y;
    if (v < p - 2 || v > p + HANDLE + 2)
      return FALSE;
    ((Paned *)w->p)->drag = TRUE;
    return TRUE;
  }
  if (w->kind == K_HEADERBAR) {
    if (n == 2)
      toggle_max(w);
    else
      wl_move(tg_win(w));
    return FALSE;
  }
  return FALSE;
}

void tg_drag_kind(GtkWidget *w, double x, double y) {
  if (w->kind == K_ENTRY || w->kind == K_TEXTVIEW)
    ed_drag(w, x, y);
  else if (w->kind >= K_LISTVIEW)
    ls_press(w, x, y, 0, 0, 0);
  else if (w->kind == K_SCALE)
    range_at(w, x, y);
  else if (pressable(w))
    tg_state(w, S_ACTIVE, x >= 0 && y >= 0 && x < w->w && y < w->h);
  else if (w->kind == K_LABEL) {
    ((Label *)w->p)->sel1 = label_index(w, x, y);
    tg_draw(w);
  } else if (w->kind == K_SCROLLED) {
    Scrolled *s = w->p;
    double by, bh;
    if (s->drag && bar(w, &by, &bh) && w->h > bh)
      gtk_adjustment_set_value(s->v, (y - s->grab) / (w->h - bh) *
                                         (s->v->upper - s->v->page));
  } else if (w->kind == K_PANED) {
    Paned *p = w->p;
    int at = paned_at(w);
    double v = p->horiz ? x : y;
    if (p->drag) {
      p->pos = MAX(0, (int)v - HANDLE / 2);
      tg_layout(w);
      tg_draw(w);
    } else
      wl_cursor(v >= at - 2 && v <= at + HANDLE + 2
                    ? p->horiz ? "col-resize" : "row-resize"
                    : "default");
  }
}

void tg_release_kind(GtkWidget *w, double x, double y, int button,
                     gboolean in) {
  (void)button;
  if (pressable(w)) {
    tg_state(w, S_ACTIVE, FALSE);
    if (in)
      tg_activate(w);
  } else if (w->kind == K_LISTROW && in)
    tg_activate(w);
  else if (w->kind == K_FLOWCHILD && in && w->parent &&
           ((Flow *)w->parent->p)->single)
    tg_activate(w);
  else if (w->kind == K_SCROLLED) {
    ((Scrolled *)w->p)->drag = 0;
    tg_draw(w);
  } else if (w->kind == K_PANED)
    ((Paned *)w->p)->drag = FALSE;
  else if (w->kind >= K_LISTVIEW)
    ls_press(w, x, y, -1, in, 0);
}

gboolean tg_scroll_kind(GtkWidget *w, double dx, double dy) {
  if (w->kind == K_SCALE) {
    Range *r = w->p;
    gtk_range_set_value(w, r->v - (dy + dx > 0 ? 1 : -1) *
                                      MAX(r->step, (r->max - r->min) / 20));
    return TRUE;
  }
  if (w->kind != K_SCROLLED)
    return FALSE;
  Scrolled *s = w->p;
  double v = s->v->value, h = s->h->value;
  if (dy && s->v->upper > s->v->page)
    gtk_adjustment_set_value(s->v, v + dy);
  if (dx || (dy && s->vp == GTK_POLICY_NEVER))
    gtk_adjustment_set_value(s->h, h + (dx ? dx : dy));
  return s->v->value != v || s->h->value != h;
}

static GtkWidget *row_step(GtkWidget *r, int d) {
  do
    r = d > 0 ? r->next : r->prev;
  while (r && !(tg_usable(r) && r->focusable));
  return r;
}

gboolean tg_key_kind(GtkWidget *w, guint key, guint mods, const char *utf8) {
  guint all = mods & (GDK_CONTROL_MASK | GDK_ALT_MASK | GDK_SUPER_MASK);
  gboolean enter = key == XKB_KEY_Return || key == XKB_KEY_KP_Enter,
           space = key == XKB_KEY_space;
  Win *n = tg_win(w);
  if (w->kind == K_ENTRY || w->kind == K_TEXTVIEW)
    return ed_key(w, key, mods, utf8);
  if (w->kind >= K_LISTVIEW)
    return ls_key(w, key, mods, utf8);
  if (w->kind == K_LABEL && ((Label *)w->p)->selectable &&
      all == GDK_CONTROL_MASK && (key == XKB_KEY_c || key == XKB_KEY_C)) {
    const Label *l = w->p;
    int a = MIN(l->sel0, l->sel1), b = MAX(l->sel0, l->sel1);
    if (a != b)
      wl_clip_set(g_strndup(l->text + a, (gsize)(b - a)), NULL);
    return a != b;
  }
  if (all)
    return FALSE;
  if (pressable(w) && n && n->focus == w && (enter || space)) {
    if (w->kind == K_DROPDOWN)
      drop_open(w);
    else
      tg_activate(w);
    return TRUE;
  }
  if (w->kind == K_DROPDOWN && n && n->focus == w && key == XKB_KEY_Down) {
    drop_open(w);
    return TRUE;
  }
  if ((w->kind == K_LISTROW || w->kind == K_FLOWCHILD) && n && n->focus == w &&
      (enter || space)) {
    tg_activate(w);
    return TRUE;
  }
  if (w->kind == K_LISTBOX && n && n->focus && n->focus->parent == w) {
    int d = key == XKB_KEY_Down ? 1 : key == XKB_KEY_Up ? -1 : 0;
    GtkWidget *r = NULL;
    if (d)
      r = row_step(n->focus, d);
    else if (key == XKB_KEY_Home || key == XKB_KEY_End) {
      d = 0;
      for (r = key == XKB_KEY_Home ? w->first : w->last;
           r && !(tg_usable(r) && r->focusable);
           r = key == XKB_KEY_Home ? r->next : r->prev)
        ;
    } else
      return FALSE;
    if (!r) {
      gboolean stop = FALSE;
      g_signal_emit_by_name(w, "keynav-failed",
                            d > 0 ? GTK_DIR_DOWN : GTK_DIR_UP, &stop);
      return stop;
    }
    ((ListB *)w->p)->cursor = r;
    tg_focus(n, r, TRUE);
    gtk_list_box_select_row(w, r);
    return TRUE;
  }
  if (w->kind == K_FLOWBOX && n && n->focus && n->focus->parent == w) {
    int c = MAX(1, ((Flow *)w->p)->cols), d = key == XKB_KEY_Right  ? 1
                                              : key == XKB_KEY_Left ? -1
                                              : key == XKB_KEY_Down ? c
                                              : key == XKB_KEY_Up   ? -c
                                                                    : 0;
    GtkWidget *r = n->focus;
    if (!d)
      return FALSE;
    for (int i = 0; i < ABS(d) && r; i++)
      r = row_step(r, d);
    if (!r)
      return FALSE;
    tg_focus(n, r, TRUE);
    pick_child(w, r);
    return TRUE;
  }
  if (w->kind == K_SCALE && n && n->focus == w) {
    Range *r = w->p;
    double d = MAX(r->step, (r->max - r->min) / 100) *
               (key == XKB_KEY_Page_Up || key == XKB_KEY_Page_Down ? 10 : 1);
    if (key == XKB_KEY_Right || key == XKB_KEY_Page_Up ||
        (!r->horiz && key == XKB_KEY_Up))
      gtk_range_set_value(w, r->v + d);
    else if (key == XKB_KEY_Left || key == XKB_KEY_Page_Down ||
             (!r->horiz && key == XKB_KEY_Down))
      gtk_range_set_value(w, r->v - d);
    else
      return FALSE;
    return TRUE;
  }
  if (w->kind == K_SCROLLED) {
    Scrolled *s = w->p;
    double v = s->v->value;
    if (key == XKB_KEY_Page_Down)
      gtk_adjustment_set_value(s->v, v + s->v->page * .9);
    else if (key == XKB_KEY_Page_Up)
      gtk_adjustment_set_value(s->v, v - s->v->page * .9);
    return s->v->value != v;
  }
  return FALSE;
}

void tg_free_kind(GtkWidget *w) {
  switch (w->kind) {
  case K_LABEL: {
    Label *l = w->p;
    g_clear_object(&l->layout);
    g_clear_pointer(&l->attrs, pango_attr_list_unref);
    g_free(l->text);
    break;
  }
  case K_BUTTON:
  case K_TOGGLE:
  case K_CHECK:
  case K_SWITCH:
  case K_MENUBUTTON: {
    Button *b = w->p;
    group_leave(w);
    if (b->popover) {
      b->popover->win->transient = NULL;
      g_object_unref(b->popover);
    }
    g_free(b->action);
    if (b->target)
      g_variant_unref(b->target);
    break;
  }
  case K_SWITCHER:
    switchers = g_slist_remove(switchers, w);
    break;
  case K_IMAGE:
  case K_SPINNER: {
    Image *i = w->p;
    g_clear_handle_id(&i->tick, g_source_remove);
    g_clear_object(&i->tex);
    g_free(i->icon);
    break;
  }
  case K_DRAWING:
    if (((Drawing *)w->p)->d)
      ((Drawing *)w->p)->d(((Drawing *)w->p)->data);
    break;
  case K_ENTRY:
  case K_TEXTVIEW:
    ed_free(w);
    break;
  case K_LISTVIEW:
  case K_GRIDVIEW:
  case K_COLUMNVIEW:
  case K_ROW:
  case K_CELL:
    ls_free(w);
    break;
  case K_SCROLLED: {
    Scrolled *s = w->p;
    s->h->w = s->v->w = NULL;
    g_object_unref(s->h);
    g_object_unref(s->v);
    break;
  }
  case K_STACKPAGE:
    g_free(((Page *)w->p)->name);
    g_free(((Page *)w->p)->title);
    break;
  case K_DROPDOWN: {
    Drop *d = w->p;
    if (d->pop) {
      d->pop->win->transient = NULL;
      g_object_unref(d->pop);
    }
    g_clear_object(&d->m);
    break;
  }
  case K_POPOVER:
    if (((Pop *)w->p)->m)
      g_object_unref(((Pop *)w->p)->m);
    break;
  }
  g_free(w->p);
  w->p = NULL;
}

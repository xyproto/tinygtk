#include "internal.h"
#include <stdlib.h>
#include <unistd.h>

typedef struct {
  char *name;
  char **classes;
  int state;
  char comb;
} Part;
typedef struct {
  char *k, *v;
} Decl;
typedef struct {
  Part *parts;
  int n;
  Decl *d;
  int nd;
  gconstpointer owner;
} Rule;

static GArray *rules;
static GHashTable *colors;
static char *fontname;
static double fontsize = 10;
gboolean tg_small;
int tg_iconpx = 16;
double tg_alpha = 1;

static const char theme[] =
    "@define-color theme_fg_color #c2c8f1; @define-color theme_text_color "
    "#ffffff; @define-color theme_bg_color #1b1d27;"
    "@define-color theme_base_color #171821; @define-color "
    "theme_selected_bg_color #12a198; @define-color theme_selected_fg_color "
    "#ffffff;"
    "@define-color insensitive_fg_color #767ca5; @define-color borders "
    "#0e0f14; @define-color error_color #f7768e;"
    "@define-color warning_color #ffb347; @define-color success_color #1a9e96;"
    "window { background: @theme_bg_color; color: @theme_fg_color; }"
    "popover { background: #1f222e; color: @theme_fg_color; border-color: "
    "#3a4060; border-width: 1px; padding: 4px; border-radius: 4px; }"
    "popover.tooltip { background: #0e0f14; color: @theme_text_color; "
    "border-color: #3a4060; border-width: 1px; padding: 5px 8px; "
    "border-radius: 3px; }"
    "headerbar { background: #13141c; border-color: @borders; padding: 5px "
    "6px; min-height: 34px; }"
    "button { background: #1f212c; border-color: @borders; border-width: 1px; "
    "border-radius: 4px; padding: 5px 10px; min-height: 16px; min-width: 16px; "
    "}"
    "button.image { padding: 5px 7px; }"
    "button:hover { background: #292c3b; } button:active { background: "
    "#14161e; } button:checked { background: #12a198; color: #ffffff; }"
    "button:disabled { color: @insensitive_fg_color; background: #191b25; }"
    "button.flat { background: transparent; border-color: transparent; } "
    "button.flat:hover { background: #292c3b; }"
    "button.suggested-action { background: #12a198; color: #ffffff; } "
    "button.suggested-action:hover { background: #17b8ae; }"
    "button.suggested-action:active { background: #0d7d76; } "
    "button.suggested-action:disabled { background: #16403f; color: "
    "@insensitive_fg_color; }"
    "button.destructive-action { background: #b3263a; color: #ffffff; } "
    "button.destructive-action:hover { background: #cc3349; }"
    "button.titlebutton { padding: 5px 7px; border-color: transparent; "
    "background: transparent; } button.titlebutton:hover { background: "
    "#292c3b; }"
    "button.menuitem { background: transparent; border-color: transparent; "
    "padding: 4px 8px; border-radius: 3px; }"
    "button.menuitem:hover { background: #12a198; color: #ffffff; } "
    "button.menuitem:focus { background: #12a198; color: #ffffff; }"
    "button.menuitem:checked { background: transparent; color: "
    "@theme_fg_color; } button.menuitem:disabled { background: transparent; }"
    "button.tab { background: transparent; border-color: transparent; "
    "border-radius: 0; padding: 6px 14px; color: @insensitive_fg_color; }"
    "button.tab:checked { background: #242736; color: #ffffff; } "
    "button.tab:hover { background: #242736; }"
    "check { background: #12131a; border-color: #3a4060; border-width: 1px; "
    "border-radius: 3px; min-width: 14px; min-height: 14px; }"
    "check:checked { background: #12a198; border-color: #0d7d76; color: "
    "#ffffff; } check:hover { border-color: #12a198; }"
    "switch { background: #12131a; border-color: #3a4060; border-width: 1px; "
    "border-radius: 99px; min-width: 40px; min-height: 20px; }"
    "switch:checked { background: #12a198; } switch slider { background: "
    "#767ca5; } switch:checked slider { background: #ffffff; }"
    "entry { background: #12131a; color: #ffffff; border-color: #0e0f14; "
    "border-width: 1px; border-radius: 4px; padding: 5px 8px; min-height: "
    "16px; }"
    "entry:focus { border-color: #12a198; }"
    "textview { background: #0f1016; color: #ffffff; }"
    "separator { background: #3a4060; min-height: 1px; min-width: 1px; }"
    "list { background: @theme_base_color; } list.navigation-sidebar { "
    "background: @theme_bg_color; }"
    "row { padding: 2px 4px; } row:hover { background: #1e202b; } row:selected "
    "{ background: #12a198; color: #ffffff; }"
    "list.navigation-sidebar > row { padding: 6px 8px; } "
    "list.navigation-sidebar > row:selected { background: #0f1016; color: "
    "@theme_fg_color; }"
    "list.boxed-list { background: @theme_base_color; border-color: @borders; "
    "border-width: 1px; border-radius: 6px; }"
    "listview { background: @theme_base_color; color: #ffffff; } gridview { "
    "background: @theme_base_color; } columnview { background: "
    "@theme_base_color; color: #ffffff; }"
    "columnview header { background: @theme_bg_color; color: "
    "@insensitive_fg_color; } columnview > row { padding: 0; } columnview cell "
    "{ padding: 5px 6px; }"
    "flowboxchild { border-radius: 4px; padding: 3px; } flowboxchild:hover { "
    "background: #1e202b; } flowboxchild:selected { background: #12a198; "
    "color: #ffffff; }"
    "trough { background: #12131a; border-color: @borders; border-width: 1px; "
    "border-radius: 99px; min-height: 6px; } progress { background: #12a198; "
    "border-radius: 99px; }"
    "scale { min-height: 20px; } slider { background: #c2c8f1; } scrollbar { "
    "background: #4a5078; } scrollbar:hover { background: #767ca5; }"
    ".card { background: @theme_base_color; border-color: @borders; "
    "border-width: 1px; border-radius: 6px; }"
    ".dim-label { opacity: 0.55; } .heading { font-weight: bold; } .caption { "
    "font-size: 0.85em; } .caption-heading { font-size: 0.85em; font-weight: "
    "bold; }"
    ".title-1 { font-size: 1.8em; font-weight: bold; } .title-2 { font-size: "
    "1.4em; font-weight: bold; } .title-3 { font-size: 1.25em; font-weight: "
    "bold; }"
    ".title-4 { font-size: 1.15em; font-weight: bold; } .monospace { "
    "font-family: monospace; }"
    "label.error { color: @error_color; } label.warning { color: "
    "@warning_color; } label.success { color: @success_color; } label.accent { "
    "color: #12a198; }"
    "window.tiny button { padding: 2px 5px; } window.tiny button.image { "
    "padding: 2px 4px; } window.tiny entry { padding: 2px 4px; } window.tiny "
    "headerbar { padding: 1px 2px; min-height: 20px; }"
    "window.tiny columnview cell { padding: 1px 4px; } window.tiny row { "
    "padding: 1px 3px; }"
    "window.tiny list.navigation-sidebar > row { padding: 2px 3px; } "
    "window.tiny .title-1 { font-size: 1.3em; } window.tiny .title-2 { "
    "font-size: 1.2em; }"
    "window.tiny button.titlebutton { padding: 2px 3px; } window.tiny switch { "
    "min-width: 28px; min-height: 14px; } window.tiny button.menuitem { "
    "padding: 1px 4px; }";

static void skip(const char **p) {
  for (;;) {
    while (g_ascii_isspace(**p))
      (*p)++;
    if ((*p)[0] != '/' || (*p)[1] != '*')
      return;
    const char *e = strstr(*p + 2, "*/");
    *p = e ? e + 2 : *p + strlen(*p);
  }
}

static int state_of(const char *s) {
  static const struct {
    const char *n;
    int b;
  } t[] = {{"hover", S_HOVER},         {"active", S_ACTIVE},
           {"checked", S_CHECKED},     {"selected", S_SELECTED},
           {"focus", S_FOCUS},         {"focus-within", S_FOCUS},
           {"focus-visible", S_FOCUS}, {"disabled", S_DISABLED},
           {"first-child", S_FIRST},   {"last-child", S_LAST},
           {"backdrop", S_BACKDROP}};
  for (size_t i = 0; i < G_N_ELEMENTS(t); i++)
    if (!strcmp(s, t[i].n))
      return t[i].b;
  return 1 << 14;
}

static void parse_selector(const char *s, Decl *d, int nd,
                           gconstpointer owner) {
  GArray *parts = g_array_new(FALSE, TRUE, sizeof(Part));
  char comb = 0;
  skip(&s);
  while (*s) {
    if (*s == '>') {
      comb = '>';
      s++;
      skip(&s);
      continue;
    }
    Part pt = {.comb = comb};
    GPtrArray *cl = g_ptr_array_new();
    while (*s && !g_ascii_isspace(*s) && *s != '>') {
      char t = *s == '.' || *s == ':' || *s == '*' || *s == '#' ? *s++ : 0;
      size_t n = strcspn(s, ".:#> \t\n*");
      char *id = g_strndup(s, n);
      s += n;
      if (t == '.')
        g_ptr_array_add(cl, (gpointer)g_intern_string(id));
      else if (t == '#') {
        char *name = g_strconcat("#", id, NULL);
        g_ptr_array_add(cl, (gpointer)g_intern_string(name));
        g_free(name);
      } else if (t == ':')
        pt.state |= state_of(id);
      else if (*id)
        pt.name = g_strdup(id);
      g_free(id);
    }
    g_ptr_array_add(cl, NULL);
    pt.classes = (char **)g_ptr_array_free(cl, FALSE);
    g_array_append_val(parts, pt);
    comb = ' ';
    skip(&s);
  }
  int n = (int)parts->len;
  Rule r = {.n = n,
            .parts = (Part *)g_array_free(parts, FALSE),
            .d = d,
            .nd = nd,
            .owner = owner};
  if (r.n)
    g_array_append_val(rules, r);
}

void tg_css_drop(gconstpointer owner) {
  for (guint i = rules ? rules->len : 0; i-- > 0;)
    if (g_array_index(rules, Rule, i).owner == owner)
      g_array_remove_index(rules, i);
}

void tg_css_add(const char *p, gconstpointer owner) {
  if (!rules) {
    rules = g_array_new(FALSE, FALSE, sizeof(Rule));
    colors = g_hash_table_new(g_str_hash, g_str_equal);
  }
  for (skip(&p); *p; skip(&p)) {
    if (*p == '@') {
      const char *e = strchr(p, ';');
      if (!e)
        break;
      char *line = g_strndup(p, (gsize)(e - p)), *a, *b;
      if (g_str_has_prefix(line, "@define-color ") &&
          (b = strchr(a = g_strchug(line + 14), ' '))) {
        *b = 0;
        g_hash_table_insert(colors, g_strdup(a), g_strdup(g_strstrip(b + 1)));
      }
      g_free(line);
      p = e + 1;
      continue;
    }
    const char *o = strchr(p, '{'), *e = o ? strchr(o, '}') : NULL;
    if (!e)
      break;
    char *sel = g_strndup(p, (gsize)(o - p)),
         *body = g_strndup(o + 1, (gsize)(e - o - 1));
    char **ds = g_strsplit(body, ";", -1), **ss = g_strsplit(sel, ",", -1);
    GArray *da = g_array_new(FALSE, FALSE, sizeof(Decl));
    for (char **q = ds; *q; q++) {
      char *c = strchr(*q, ':');
      if (!c)
        continue;
      *c = 0;
      Decl d = {g_strdup(g_strstrip(*q)), g_strdup(g_strstrip(c + 1))};
      g_array_append_val(da, d);
    }
    int nd = (int)da->len;
    Decl *dl = (Decl *)g_array_free(da, FALSE);
    for (char **q = ss; *q; q++)
      parse_selector(*q, dl, nd, owner);
    g_strfreev(ds);
    g_strfreev(ss);
    g_free(sel);
    g_free(body);
    p = e + 1;
  }
  for (Win *w = tg_wins; w; w = w->next) {
    tg_restyle(w->w);
    tg_layout(w->w);
    tg_draw(w->w);
  }
}

gboolean gdk_rgba_parse(GdkRGBA *c, const char *s) {
  unsigned r, g, b;
  double a = 1, fr, fg, fb;
  if (strchr(s, '%') && g_str_has_prefix(s, "rgb")) {
    double v[4] = {0, 0, 0, 1};
    int n = 0;
    for (const char *p = strchr(s, '('); p && n < 4; p = strchr(p, ','), n++) {
      char *e;
      v[n] = g_ascii_strtod(p + 1, &e);
      if (*e == '%')
        v[n] /= 100;
      else if (n < 3)
        v[n] /= 255;
      p = e;
    }
    *c = (GdkRGBA){(float)v[0], (float)v[1], (float)v[2], (float)v[3]};
    return n >= 3;
  }
  if (*s == '#' && strlen(s) >= 7 &&
      sscanf(s + 1, "%2x%2x%2x", &r, &g, &b) == 3)
    ;
  else if (*s == '#' && sscanf(s + 1, "%1x%1x%1x", &r, &g, &b) == 3)
    r *= 17, g *= 17, b *= 17;
  else if (sscanf(s, "rgba(%lf , %lf , %lf , %lf)", &fr, &fg, &fb, &a) == 4 ||
           sscanf(s, "rgb(%lf , %lf , %lf)", &fr, &fg, &fb) == 3)
    r = (unsigned)fr, g = (unsigned)fg, b = (unsigned)fb;
  else if (!strcmp(s, "white"))
    r = g = b = 255;
  else if (!strcmp(s, "black"))
    r = g = b = 0;
  else if (!strcmp(s, "red"))
    r = 255, g = b = 0;
  else if (!strcmp(s, "transparent") || !strcmp(s, "none"))
    r = g = b = 0, a = 0;
  else
    return FALSE;
  *c =
      (GdkRGBA){(float)r / 255.f, (float)g / 255.f, (float)b / 255.f, (float)a};
  return TRUE;
}

static GdkRGBA color_of(const char *s, const GdkRGBA *cur) {
  GdkRGBA c = {0};
  const char *v;
  if (*s == '@' && (v = g_hash_table_lookup(colors, s + 1)))
    return color_of(v, cur);
  if (!g_ascii_strcasecmp(s, "currentcolor"))
    return *cur;
  if (g_str_has_prefix(s, "alpha(") || g_str_has_prefix(s, "shade(")) {
    const char *k = strrchr(s, ',');
    if (!k)
      return c;
    char *in = g_strstrip(g_strndup(s + 6, (gsize)(k - s - 6)));
    c = color_of(in, cur);
    g_free(in);
    float f = (float)g_ascii_strtod(k + 1, NULL);
    if (*s == 'a')
      c.alpha *= f;
    else
      c.red = MIN(1, c.red * f), c.green = MIN(1, c.green * f),
      c.blue = MIN(1, c.blue * f);
    return c;
  }
  gdk_rgba_parse(&c, s);
  return c;
}

static void apply(Style *s, const Decl *d, double base, const GdkRGBA *parent) {
  const char *k = d->k, *v = d->v;
  if (!strcmp(k, "color"))
    s->color = color_of(v, parent);
  else if (!strcmp(k, "background") || !strcmp(k, "background-color"))
    s->bg = color_of(v, &s->color);
  else if (!strcmp(k, "border-color"))
    s->border = color_of(v, &s->color);
  else if (!strcmp(k, "border-width"))
    s->bw = atoi(v);
  else if ((!strcmp(k, "border") || !strcmp(k, "outline")) &&
           !strcmp(v, "none"))
    s->bw = 0;
  else if (!strcmp(k, "border-radius"))
    s->radius = atoi(v);
  else if (!strcmp(k, "opacity"))
    s->opacity = g_ascii_strtod(v, NULL);
  else if (!strcmp(k, "min-width"))
    s->minw = atoi(v);
  else if (!strcmp(k, "min-height"))
    s->minh = atoi(v);
  else if (!strcmp(k, "font-weight"))
    s->weight = !strcmp(v, "bold") ? 700 : !strcmp(v, "normal") ? 400 : atoi(v);
  else if (!strcmp(k, "font-family"))
    s->mono = strstr(v, "mono") != NULL;
  else if (!strcmp(k, "font-size")) {
    char *e;
    double n = g_ascii_strtod(v, &e);
    s->size = g_str_has_prefix(e, "em")   ? base * n
              : *e == '%'                 ? base * n / 100
              : g_str_has_prefix(e, "px") ? n * 0.75
                                          : n;
  } else if (!strcmp(k, "padding")) {
    int n[4] = {0},
        c = sscanf(v, "%dpx %dpx %dpx %dpx", &n[0], &n[1], &n[2], &n[3]);
    if (c < 1)
      c = 1, n[0] = atoi(v);
    s->pad[0] = n[0];
    s->pad[1] = c > 1 ? n[1] : n[0];
    s->pad[2] = c > 2 ? n[2] : n[0];
    s->pad[3] = c > 3 ? n[3] : s->pad[1];
  }
}

static const char *node_name(GtkWidget *w) {
  if (w->kind == K_WIDGET)
    return G_OBJECT_TYPE(w) == tg_types[K_WIDGET] ? "separator" : "widget";
  static const char *const n[K_LAST] = {[K_WINDOW] = "window",
                                        [K_BOX] = "box",
                                        [K_GRID] = "grid",
                                        [K_LABEL] = "label",
                                        [K_BUTTON] = "button",
                                        [K_TOGGLE] = "button",
                                        [K_CHECK] = "checkbutton",
                                        [K_SWITCH] = "switch",
                                        [K_MENUBUTTON] = "button",
                                        [K_SPINNER] = "spinner",
                                        [K_IMAGE] = "image",
                                        [K_ENTRY] = "entry",
                                        [K_TEXTVIEW] = "textview",
                                        [K_STACK] = "stack",
                                        [K_SWITCHER] = "stackswitcher",
                                        [K_SCROLLED] = "scrolledwindow",
                                        [K_HEADERBAR] = "headerbar",
                                        [K_DRAWING] = "drawingarea",
                                        [K_PROGRESS] = "progressbar",
                                        [K_SCALE] = "scale",
                                        [K_PANED] = "paned",
                                        [K_NOTEBOOK] = "notebook",
                                        [K_POPOVER] = "popover",
                                        [K_DROPDOWN] = "button",
                                        [K_LISTBOX] = "list",
                                        [K_LISTROW] = "row",
                                        [K_FLOWBOX] = "flowbox",
                                        [K_FLOWCHILD] = "flowboxchild",
                                        [K_OVERLAY] = "overlay",
                                        [K_LISTVIEW] = "listview",
                                        [K_GRIDVIEW] = "gridview",
                                        [K_COLUMNVIEW] = "columnview",
                                        [K_ROW] = "row",
                                        [K_CELL] = "cell"};
  return n[w->kind] ? n[w->kind] : "widget";
}

static gboolean match_part(const Part *p, GtkWidget *w, const char *sub,
                           int state) {
  if (p->name && strcmp(p->name, sub ? sub : node_name(w)))
    return FALSE;
  if ((p->state & state) != p->state)
    return FALSE;
  for (char **c = p->classes; *c; c++) {
    gboolean ok = FALSE;
    for (guint i = 0; !sub && w->classes && i < w->classes->len && !ok; i++)
      ok = w->classes->pdata[i] == (gpointer)*c;
    if (!ok)
      return FALSE;
  }
  return TRUE;
}

static int full_state(GtkWidget *w) {
  int s = w->state;
  if (!w->sensitive)
    s |= S_DISABLED;
  if (!w->prev)
    s |= S_FIRST;
  if (!w->next)
    s |= S_LAST;
  return s;
}

static gboolean match(const Rule *r, GtkWidget *w, const char *sub, int state) {
  int i = r->n - 1;
  if (!match_part(&r->parts[i], w, sub, state))
    return FALSE;
  char comb = r->parts[i].comb;
  GtkWidget *a = sub ? w : w->parent;
  for (i--; i >= 0; i--) {
    for (; a; a = a->parent) {
      if (match_part(&r->parts[i], a, NULL, full_state(a)))
        break;
      if (comb == '>')
        return FALSE;
    }
    if (!a)
      return FALSE;
    comb = r->parts[i].comb;
    a = a->parent;
  }
  return TRUE;
}

static void compute(Style *s, GtkWidget *w, const char *sub, int state,
                    const Style *ps) {
  *s = (Style){.opacity = 1,
               .size = ps ? ps->size : fontsize,
               .weight = ps ? ps->weight : 400,
               .mono = ps ? ps->mono : 0};
  s->color = ps ? ps->color : (GdkRGBA){0.76f, 0.78f, 0.94f, 1};
  GdkRGBA pc = s->color;
  double base = s->size;
  for (guint i = 0; i < rules->len; i++) {
    const Rule *r = &g_array_index(rules, Rule, i);
    if (match(r, w, sub, state))
      for (int j = 0; j < r->nd; j++)
        apply(s, &r->d[j], base, &pc);
  }
}

static void load_settings(void) {
  static gboolean done;
  if (done)
    return;
  done = TRUE;
  tg_css_add("", NULL);
  int aw = 0, ah = 0;
  wl_area(&aw, &ah);
  tg_small = aw > 0 && MAX(aw, ah) < 512;
  char *user = g_build_filename(g_get_user_config_dir(), "gtk-4.0",
                                "settings.ini", NULL);
  const char *files[] = {"/etc/gtk-4.0/settings.ini", user};
  for (int i = 0; i < 2; i++) {
    GKeyFile *k = g_key_file_new();
    if (g_key_file_load_from_file(k, files[i], 0, NULL)) {
      char *f = g_key_file_get_string(k, "Settings", "gtk-font-name", NULL);
      if (f) {
        PangoFontDescription *d = pango_font_description_from_string(f);
        if (pango_font_description_get_size(d) > 0)
          fontsize = pango_font_description_get_size(d) / (double)PANGO_SCALE;
        g_free(fontname);
        fontname = g_strdup(pango_font_description_get_family(d));
        pango_font_description_free(d);
        g_free(f);
      }
    }
    g_key_file_free(k);
  }
  g_free(user);
  if (tg_small)
    fontsize = MIN(fontsize, 7.5);
  GArray *app = rules;
  rules = g_array_new(FALSE, FALSE, sizeof(Rule));
  tg_css_add(theme, NULL);
  g_array_append_vals(rules, app->data, app->len);
  g_array_free(app, TRUE);
}

Style *tg_style(GtkWidget *w) {
  if (w->style)
    return w->style;
  load_settings();
  Style *ps = w->parent ? tg_style(w->parent) : NULL;
  w->style = g_new(Style, 1);
  compute(w->style, w, NULL, full_state(w), ps);
  return w->style;
}

Style tg_style_sub(GtkWidget *w, const char *name, int state) {
  Style s;
  compute(&s, w, name, full_state(w) | state, tg_style(w));
  return s;
}

void tg_restyle(GtkWidget *w) {
  g_clear_pointer(&w->style, g_free);
  for (GtkWidget *c = w->first; c; c = c->next)
    tg_restyle(c);
}

void tg_font(PangoLayout *l, const Style *s) {
  PangoFontDescription *d = pango_font_description_new();
  pango_font_description_set_family(
      d, s->mono || !fontname
             ? (fontname && strstr(fontname, "Mono") ? fontname : "monospace")
             : fontname);
  pango_font_description_set_size(d, (int)(s->size * PANGO_SCALE));
  pango_font_description_set_weight(d, (PangoWeight)s->weight);
  pango_layout_set_font_description(l, d);
  pango_font_description_free(d);
}

void tg_rgba(cairo_t *cr, const GdkRGBA *c, double mul) {
  cairo_set_source_rgba(cr, c->red, c->green, c->blue,
                        c->alpha * mul * tg_alpha);
}

void gdk_cairo_set_source_rgba(cairo_t *cr, const GdkRGBA *c) {
  tg_rgba(cr, c, 1);
}

void tg_round(cairo_t *cr, double x, double y, double w, double h, double r) {
  r = MIN(r, MIN(w, h) / 2);
  if (r <= 0) {
    cairo_rectangle(cr, x, y, w, h);
    return;
  }
  cairo_new_sub_path(cr);
  cairo_arc(cr, x + w - r, y + r, r, -G_PI_2, 0);
  cairo_arc(cr, x + w - r, y + h - r, r, 0, G_PI_2);
  cairo_arc(cr, x + r, y + h - r, r, G_PI_2, G_PI);
  cairo_arc(cr, x + r, y + r, r, G_PI, 3 * G_PI_2);
  cairo_close_path(cr);
}

void tg_box(cairo_t *cr, const Style *s, double x, double y, double w,
            double h) {
  if (w <= 0 || h <= 0)
    return;
  if (s->bg.alpha > 0) {
    tg_round(cr, x, y, w, h, s->radius);
    tg_rgba(cr, &s->bg, 1);
    cairo_fill(cr);
  }
  if (s->bw && s->border.alpha > 0) {
    tg_round(cr, x + s->bw / 2.0, y + s->bw / 2.0, w - s->bw, h - s->bw,
             s->radius);
    tg_rgba(cr, &s->border, 1);
    cairo_set_line_width(cr, s->bw);
    cairo_stroke(cr);
  }
}

typedef struct {
  char *dir;
  int size;
} IconDir;
static GArray *icondirs;
static GHashTable *icons;

static void add_theme(const char *name, GHashTable *seen,
                      const char *const *bases) {
  if (!g_hash_table_add(seen, g_strdup(name)))
    return;
  char **inherit = NULL;
  for (int b = 0; bases[b]; b++) {
    char *root = g_build_filename(bases[b], name, NULL),
         *idx = g_build_filename(root, "index.theme", NULL);
    GKeyFile *k = g_key_file_new();
    g_key_file_set_list_separator(k, ',');
    if (g_key_file_load_from_file(k, idx, 0, NULL)) {
      char **dirs = g_key_file_get_string_list(k, "Icon Theme", "Directories",
                                               NULL, NULL);
      for (char **d = dirs; d && *d; d++) {
        IconDir i = {g_build_filename(root, *d, NULL),
                     g_key_file_get_integer(k, *d, "Size", NULL)};
        int sc = g_key_file_get_integer(k, *d, "Scale", NULL);
        if (sc <= 1 && access(i.dir, X_OK) == 0)
          g_array_append_val(icondirs, i);
        else
          g_free(i.dir);
      }
      g_strfreev(dirs);
      if (!inherit)
        inherit =
            g_key_file_get_string_list(k, "Icon Theme", "Inherits", NULL, NULL);
    }
    g_key_file_free(k);
    g_free(idx);
    g_free(root);
  }
  for (char **i = inherit; i && *i; i++)
    add_theme(*i, seen, bases);
  g_strfreev(inherit);
}

static void load_icons(void) {
  if (icondirs)
    return;
  icondirs = g_array_new(FALSE, FALSE, sizeof(IconDir));
  icons = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
  char *user = g_build_filename(g_get_user_data_dir(), "icons", NULL);
  const char *bases[] = {user, "/usr/share/icons", NULL};
  GHashTable *seen =
      g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
  char *name = NULL;
  GKeyFile *k = g_key_file_new();
  if (g_key_file_load_from_file(k, "/etc/gtk-4.0/settings.ini", 0, NULL))
    name = g_key_file_get_string(k, "Settings", "gtk-icon-theme-name", NULL);
  g_key_file_free(k);
  add_theme(name ? name : "tinyhat", seen, bases);
  add_theme("hicolor", seen, bases);
  g_free(name);
  g_free(user);
  g_hash_table_destroy(seen);
}

static char *find_icon(const char *name, int px) {
  char *best = NULL;
  int bd = G_MAXINT;
  load_icons();
  for (guint i = 0; i < icondirs->len; i++) {
    IconDir *d = &g_array_index(icondirs, IconDir, i);
    int dist = d->size == px  ? 0
               : d->size > px ? d->size - px
                              : (px - d->size) * (px % MAX(1, d->size) ? 3 : 1);
    if (dist >= bd)
      continue;
    char *p = g_strdup_printf("%s/%s.png", d->dir, name);
    if (access(p, R_OK)) {
      g_free(p);
      continue;
    }
    g_free(best);
    best = p;
    bd = dist;
  }
  if (!best) {
    char *p = g_strdup_printf("/usr/share/pixmaps/%s.png", name);
    if (!access(p, R_OK))
      return p;
    g_free(p);
  }
  return best;
}

static char *resolve_icon(const char *name, int px) {
  char *p = find_icon(name, px);
  if (!p && g_str_has_suffix(name, "-symbolic")) {
    char *s = g_strndup(name, strlen(name) - 9);
    p = find_icon(s, px);
    g_free(s);
  }
  if (!p) {
    p = g_strdup_printf("/usr/share/tinygtk/icons/%d/%s.png",
                        px <= 16 ? 16 : 32, name);
    if (access(p, R_OK))
      g_clear_pointer(&p, g_free);
  }
  return p;
}

gboolean tg_icon_exists(const char *name) {
  char *p = resolve_icon(name, 16);
  g_free(p);
  return p != NULL;
}

cairo_surface_t *tg_icon(const char *name, int px) {
  load_icons();
  char *key = g_strdup_printf("%s:%d", name, px);
  gpointer v;
  if (g_hash_table_lookup_extended(icons, key, NULL, &v)) {
    g_free(key);
    return v;
  }
  char *p = *name == '/' ? g_strdup(name) : resolve_icon(name, px);
  cairo_surface_t *s = NULL;
  if (p) {
    s = cairo_image_surface_create_from_png(p);
    if (cairo_surface_status(s) != CAIRO_STATUS_SUCCESS) {
      cairo_surface_destroy(s);
      s = NULL;
    }
    g_free(p);
  }
  g_hash_table_insert(icons, key, s);
  return s;
}

char *tg_gicon_name(GIcon *i) {
  if (G_IS_THEMED_ICON(i)) {
    const char *const *n = g_themed_icon_get_names(G_THEMED_ICON(i));
    for (int k = 0; n && n[k]; k++)
      if (tg_icon_exists(n[k]))
        return g_strdup(n[k]);
    return n && n[0] ? g_strdup(n[0]) : NULL;
  }
  if (G_IS_FILE_ICON(i))
    return g_file_get_path(g_file_icon_get_file(G_FILE_ICON(i)));
  return NULL;
}

void tg_paint_surface(cairo_t *cr, cairo_surface_t *s, double x, double y,
                      double w, double h) {
  int iw = cairo_image_surface_get_width(s),
      ih = cairo_image_surface_get_height(s);
  if (iw <= 0 || ih <= 0 || w <= 0 || h <= 0)
    return;
  double k = MIN(w / iw, h / ih);
  cairo_save(cr);
  cairo_translate(cr, floor(x + (w - iw * k) / 2), floor(y + (h - ih * k) / 2));
  cairo_scale(cr, k, k);
  cairo_set_source_surface(cr, s, 0, 0);
  cairo_pattern_set_filter(cairo_get_source(cr),
                           k >= 1 && fabs(k - round(k)) < .01
                               ? CAIRO_FILTER_NEAREST
                               : CAIRO_FILTER_GOOD);
  if (tg_alpha < 1)
    cairo_paint_with_alpha(cr, tg_alpha);
  else
    cairo_paint(cr);
  cairo_restore(cr);
}

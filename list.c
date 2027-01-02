#include "internal.h"
#include <stdlib.h>
#include <xkbcommon/xkbcommon.h>

static const GTypeInfo *info(gsize size, GClassInitFunc init) {
  static GTypeInfo t;
  t = (GTypeInfo){.class_size = sizeof(GObjectClass),
                  .instance_size = (guint16)size,
                  .class_init = init};
  return &t;
}

#define PARENT_FIN(o)                                                          \
  ((GObjectClass *)g_type_class_peek(G_TYPE_OBJECT))->finalize(o)

static void so_fin(GObject *o) {
  g_free(((GtkStringObject *)o)->s);
  PARENT_FIN(o);
}
static void so_get(GObject *o, guint id, GValue *v, GParamSpec *p) {
  (void)id, (void)p;
  g_value_set_string(v, ((GtkStringObject *)o)->s);
}
static void so_init(gpointer c, gpointer d) {
  (void)d;
  G_OBJECT_CLASS(c)->finalize = so_fin;
  G_OBJECT_CLASS(c)->get_property = so_get;
  g_object_class_install_property(
      c, 1,
      g_param_spec_string("string", NULL, NULL, NULL,
                          G_PARAM_READABLE | G_PARAM_STATIC_STRINGS));
}
GType gtk_string_object_get_type(void) {
  static GType t;
  if (!t)
    t = g_type_register_static(G_TYPE_OBJECT, "GtkStringObject",
                               info(sizeof(GtkStringObject), so_init), 0);
  return t;
}
const char *gtk_string_object_get_string(GtkStringObject *o) {
  return o ? o->s : NULL;
}

enum {
  M_STRINGS,
  M_FILTER,
  M_SORT,
  M_DIR,
  M_SLICE,
  M_TREE,
  M_SINGLE,
  M_MULTI,
  M_NONE
};
typedef struct {
  GObject base;
  int kind;
  GPtrArray *a;
  GListModel *src;
  gulong hsrc, hrule;
  GObject *rule;
  guint idle;
  guint sel;
  guint8 *bits;
  guint nbits;
  gboolean autosel, unsel;
  GFile *dir;
  char *attrs;
  GCancellable *cancel;
  GError *err;
  GFileMonitor *mon;
  gboolean loading, autoexp;
  guint off, size;
  GtkTreeListModelCreateModelFunc create;
  gpointer cdata;
  GDestroyNotify cfree;
} Model;
static void tree_forget(Model *m);

static void model_iface(gpointer i, gpointer d);
enum { MP_0, MP_SELECTED, MP_ITEM, MP_ERROR, MP_LOADING, MP_LAST };
static GParamSpec *mprops[MP_LAST];
static guint sel_changed;
static gpointer model_item(GListModel *l, guint i);
static guint model_n(GListModel *l);

static void model_get(GObject *o, guint id, GValue *v, GParamSpec *p) {
  Model *m = (Model *)o;
  (void)p;
  if (id == MP_SELECTED)
    g_value_set_uint(v, m->sel);
  else if (id == MP_ITEM)
    g_value_take_object(v, m->sel != GTK_INVALID_LIST_POSITION
                               ? model_item((GListModel *)m, m->sel)
                               : NULL);
  else if (id == MP_ERROR)
    g_value_set_boxed(v, m->err);
  else if (id == MP_LOADING)
    g_value_set_boolean(v, m->loading);
}
static void model_set(GObject *o, guint id, const GValue *v, GParamSpec *p) {
  (void)p;
  if (id == MP_SELECTED)
    gtk_single_selection_set_selected((GtkSingleSelection *)o,
                                      g_value_get_uint(v));
}
static void model_fin(GObject *o) {
  Model *m = (Model *)o;
  if (m->kind == M_TREE)
    tree_forget(m);
  g_clear_handle_id(&m->idle, g_source_remove);
  if (m->src && m->hsrc)
    g_signal_handler_disconnect(m->src, m->hsrc);
  if (m->rule && m->hrule)
    g_signal_handler_disconnect(m->rule, m->hrule);
  if (m->cancel)
    g_cancellable_cancel(m->cancel);
  g_clear_object(&m->cancel);
  g_clear_object(&m->src);
  g_clear_object(&m->rule);
  g_clear_object(&m->dir);
  g_clear_object(&m->mon);
  g_clear_error(&m->err);
  g_clear_pointer(&m->a, g_ptr_array_unref);
  g_free(m->bits);
  g_free(m->attrs);
  PARENT_FIN(o);
}
static void model_init(gpointer c, gpointer d) {
  GObjectClass *k = c;
  (void)d;
  k->finalize = model_fin;
  k->get_property = model_get;
  k->set_property = model_set;
  mprops[MP_SELECTED] = g_param_spec_uint(
      "selected", NULL, NULL, 0, G_MAXUINT, 0,
      G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY | G_PARAM_STATIC_STRINGS);
  mprops[MP_ITEM] =
      g_param_spec_object("selected-item", NULL, NULL, G_TYPE_OBJECT,
                          G_PARAM_READABLE | G_PARAM_STATIC_STRINGS);
  mprops[MP_ERROR] =
      g_param_spec_boxed("error", NULL, NULL, G_TYPE_ERROR,
                         G_PARAM_READABLE | G_PARAM_STATIC_STRINGS);
  mprops[MP_LOADING] = g_param_spec_boolean(
      "loading", NULL, NULL, FALSE, G_PARAM_READABLE | G_PARAM_STATIC_STRINGS);
  g_object_class_install_properties(k, MP_LAST, mprops);
  sel_changed = g_signal_new("selection-changed", G_TYPE_FROM_CLASS(c),
                             G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
                             G_TYPE_NONE, 2, G_TYPE_UINT, G_TYPE_UINT);
}
static Model *model(int kind) {
  static GType t;
  if (!t) {
    t = g_type_register_static(G_TYPE_OBJECT, "GtkModel",
                               info(sizeof(Model), model_init), 0);
    g_type_add_interface_static(t, G_TYPE_LIST_MODEL,
                                &(GInterfaceInfo){model_iface, NULL, NULL});
  }
  Model *m = g_object_new(t, NULL);
  m->kind = kind;
  m->sel = GTK_INVALID_LIST_POSITION;
  if (kind < M_SINGLE)
    m->a = g_ptr_array_new_with_free_func(g_object_unref);
  return m;
}
#define M(x) ((Model *)(x))

static GType model_type(GListModel *l) {
  (void)l;
  return G_TYPE_OBJECT;
}
static guint model_n(GListModel *l) {
  Model *m = M(l);
  return m->a ? m->a->len : m->src ? g_list_model_get_n_items(m->src) : 0;
}
static gpointer model_item(GListModel *l, guint i) {
  Model *m = M(l);
  if (m->a)
    return i < m->a->len ? g_object_ref(m->a->pdata[i]) : NULL;
  return m->src ? g_list_model_get_item(m->src, i) : NULL;
}
static void model_iface(gpointer i, gpointer d) {
  GListModelInterface *f = i;
  (void)d;
  f->get_item_type = model_type;
  f->get_n_items = model_n;
  f->get_item = model_item;
}

static GtkStringObject *strobj(const char *s) {
  GtkStringObject *o = g_object_new(gtk_string_object_get_type(), NULL);
  o->s = g_strdup(s);
  return o;
}
GtkStringList *gtk_string_list_new(const char *const *s) {
  Model *m = model(M_STRINGS);
  for (; s && *s; s++)
    g_ptr_array_add(m->a, strobj(*s));
  return (GtkStringList *)m;
}
void gtk_string_list_append(GtkStringList *l, const char *s) {
  g_ptr_array_add(M(l)->a, strobj(s));
  g_list_model_items_changed(G_LIST_MODEL(l), M(l)->a->len - 1, 0, 1);
}
void gtk_string_list_splice(GtkStringList *l, guint pos, guint del,
                            const char *const *add) {
  guint n = 0;
  if (del)
    g_ptr_array_remove_range(M(l)->a, pos, del);
  for (; add && add[n]; n++)
    g_ptr_array_insert(M(l)->a, (int)(pos + n), strobj(add[n]));
  g_list_model_items_changed(G_LIST_MODEL(l), pos, del, n);
}
const char *gtk_string_list_get_string(GtkStringList *l, guint i) {
  return i < M(l)->a->len ? ((GtkStringObject *)M(l)->a->pdata[i])->s : NULL;
}

struct _GtkFilter {
  GObject base;
  GtkCustomFilterFunc f;
  gpointer data;
  GDestroyNotify d;
  char *name;
  GPtrArray *globs;
};
static void filter_fin(GObject *o) {
  GtkFilter *f = (GtkFilter *)o;
  if (f->d)
    f->d(f->data);
  g_free(f->name);
  if (f->globs)
    g_ptr_array_unref(f->globs);
  PARENT_FIN(o);
}
static void rule_class(gpointer c, gpointer d) {
  G_OBJECT_CLASS(c)->finalize = (void (*)(GObject *))d;
  g_signal_new("changed", G_TYPE_FROM_CLASS(c), G_SIGNAL_RUN_LAST, 0, NULL,
               NULL, NULL, G_TYPE_NONE, 0);
}
static GType rule_type(const char *name, gsize size, void (*fin)(GObject *)) {
  return g_type_register_static(G_TYPE_OBJECT, name,
                                &(GTypeInfo){.class_size = sizeof(GObjectClass),
                                             .instance_size = (guint16)size,
                                             .class_init = rule_class,
                                             .class_data = (void *)fin},
                                0);
}
GType gtk_file_filter_get_type(void) {
  static GType t;
  if (!t)
    t = rule_type("GtkFileFilter", sizeof(GtkFilter), filter_fin);
  return t;
}
GtkCustomFilter *gtk_custom_filter_new(GtkCustomFilterFunc f, gpointer data,
                                       GDestroyNotify d) {
  GtkFilter *x = g_object_new(gtk_file_filter_get_type(), NULL);
  x->f = f, x->data = data, x->d = d;
  return x;
}
void gtk_filter_changed(GtkFilter *f, GtkFilterChange c) {
  (void)c;
  g_signal_emit_by_name(f, "changed");
}
GtkFileFilter *gtk_file_filter_new(void) {
  GtkFilter *f = gtk_custom_filter_new(NULL, NULL, NULL);
  f->globs = g_ptr_array_new_with_free_func(g_free);
  return f;
}
void gtk_file_filter_set_name(GtkFileFilter *f, const char *n) {
  g_free(f->name);
  f->name = g_strdup(n);
}
void gtk_file_filter_add_pattern(GtkFileFilter *f, const char *p) {
  g_ptr_array_add(f->globs, g_strdup(p));
}
void gtk_file_filter_add_mime_type(GtkFileFilter *f, const char *type) {
  const char *s = strchr(type, '/');
  if (s && s[1] != '*')
    gtk_file_filter_add_suffix(f, s + 1);
}
void gtk_file_filter_add_suffix(GtkFileFilter *f, const char *s) {
  g_ptr_array_add(f->globs, g_strdup_printf("*.%s", s));
}
char *tg_filter_arg(GtkFileFilter *f) {
  GString *s = g_string_new("--file-filter=");
  g_string_append_printf(s, "%s |", f->name ? f->name : "Files");
  for (guint i = 0; i < f->globs->len; i++)
    g_string_append_printf(s, " %s", (char *)f->globs->pdata[i]);
  return g_string_free(s, FALSE);
}

struct _GtkSorter {
  GObject base;
  GCompareDataFunc f;
  gpointer data;
  GDestroyNotify d;
  GSList *subs;
  GtkColumnViewColumn *col;
  gboolean desc, view;
};
struct _GtkColumnViewColumn {
  GObject base;
  char *title;
  GtkListItemFactory *f;
  GtkSorter *sorter;
  int fixed, w, nat;
  gboolean expand, resizable;
  GtkWidget *view;
};
static void sorter_fin(GObject *o) {
  GtkSorter *s = (GtkSorter *)o;
  if (s->d)
    s->d(s->data);
  g_slist_free_full(s->subs, g_object_unref);
  PARENT_FIN(o);
}
static GtkSorter *sorter(void) {
  static GType t;
  if (!t)
    t = rule_type("GtkSorter", sizeof(GtkSorter), sorter_fin);
  return g_object_new(t, NULL);
}
GtkCustomSorter *gtk_custom_sorter_new(GCompareDataFunc f, gpointer data,
                                       GDestroyNotify d) {
  GtkSorter *s = sorter();
  s->f = f, s->data = data, s->d = d;
  return s;
}
GtkMultiSorter *gtk_multi_sorter_new(void) { return sorter(); }
static void sub_changed(GtkSorter *m) { g_signal_emit_by_name(m, "changed"); }
void gtk_multi_sorter_append(GtkMultiSorter *m, GtkSorter *s) {
  m->subs = g_slist_append(m->subs, s);
  g_signal_connect_object(s, "changed", G_CALLBACK(sub_changed), m,
                          G_CONNECT_SWAPPED);
}
static int sort_cmp(const GtkSorter *s, gconstpointer a, gconstpointer b) {
  if (s->view) {
    int r = s->col && s->col->sorter ? sort_cmp(s->col->sorter, a, b) : 0;
    return s->desc ? -r : r;
  }
  if (s->f)
    return s->f(a, b, s->data);
  for (GSList *l = s->subs; l; l = l->next) {
    int r = sort_cmp(l->data, a, b);
    if (r)
      return r;
  }
  return 0;
}
static int sort_ptr(gconstpointer a, gconstpointer b, gpointer s) {
  return sort_cmp(s, *(gconstpointer *)a, *(gconstpointer *)b);
}

static void model_rebuild(Model *m) {
  guint old = m->a->len, n = m->src ? g_list_model_get_n_items(m->src) : 0;
  GPtrArray *a = g_ptr_array_new_full(n, g_object_unref);
  guint from = 0;
  if (m->kind == M_SLICE) {
    from = MIN(m->off, n);
    n = from + MIN(m->size, n - from);
  }
  for (guint i = from; i < n; i++) {
    gpointer x = g_list_model_get_item(m->src, i);
    const GtkFilter *f = (GtkFilter *)m->rule;
    if (m->kind == M_FILTER && f && f->f && !f->f(x, f->data))
      g_object_unref(x);
    else
      g_ptr_array_add(a, x);
  }
  if (m->kind == M_SORT && m->rule && a->len)
    g_ptr_array_sort_with_data(a, sort_ptr, m->rule);
  guint pre = 0, post = 0;
  while (pre < old && pre < a->len && m->a->pdata[pre] == a->pdata[pre])
    pre++;
  while (post < old - pre && post < a->len - pre &&
         m->a->pdata[old - 1 - post] == a->pdata[a->len - 1 - post])
    post++;
  GPtrArray *prev = m->a;
  m->a = a;
  if (old - pre - post || a->len - pre - post)
    g_list_model_items_changed(G_LIST_MODEL(m), pre, old - pre - post,
                               a->len - pre - post);
  g_ptr_array_unref(prev);
}
static void src_changed(GListModel *l, guint p, guint r, guint a, Model *m) {
  (void)l, (void)p, (void)r, (void)a;
  model_rebuild(m);
}
static void rule_changed(GObject *o, Model *m) {
  (void)o;
  model_rebuild(m);
}
static void set_src(Model *m, GListModel *s) {
  if (m->src) {
    g_signal_handler_disconnect(m->src, m->hsrc);
    g_object_unref(m->src);
  }
  m->src = s;
  m->hsrc =
      s ? g_signal_connect(s, "items-changed", G_CALLBACK(src_changed), m) : 0;
  model_rebuild(m);
}
static Model *derived(int kind, GListModel *s, GObject *rule) {
  Model *m = model(kind);
  m->rule = rule;
  if (rule)
    m->hrule = g_signal_connect(rule, "changed", G_CALLBACK(rule_changed), m);
  set_src(m, s);
  return m;
}
GtkFilterListModel *gtk_filter_list_model_new(GListModel *s, GtkFilter *f) {
  return (GtkFilterListModel *)derived(M_FILTER, s, (GObject *)f);
}
void gtk_filter_list_model_set_model(GtkFilterListModel *l, GListModel *s) {
  if (M(l)->src != s)
    set_src(M(l), s ? g_object_ref(s) : NULL);
}
GtkSortListModel *gtk_sort_list_model_new(GListModel *s, GtkSorter *r) {
  return (GtkSortListModel *)derived(M_SORT, s, (GObject *)r);
}

GtkSliceListModel *gtk_slice_list_model_new(GListModel *s, guint offset,
                                            guint size) {
  Model *m = model(M_SLICE);
  m->off = offset;
  m->size = size;
  set_src(m, s);
  return (GtkSliceListModel *)m;
}
guint gtk_slice_list_model_get_offset(GtkSliceListModel *m) {
  return M(m)->off;
}
void gtk_slice_list_model_set_offset(GtkSliceListModel *m, guint offset) {
  M(m)->off = offset;
  model_rebuild(M(m));
}
void gtk_slice_list_model_set_size(GtkSliceListModel *m, guint size) {
  M(m)->size = size;
  model_rebuild(M(m));
}

struct _GtkTreeListRow {
  GObject base;
  Model *tree;
  GtkTreeListRow *parent;
  gpointer item;
  GListModel *kids;
  guint depth;
  gboolean asked, open;
};
static void row_fin(GObject *o) {
  GtkTreeListRow *r = (GtkTreeListRow *)o;
  g_clear_object(&r->parent);
  g_clear_object(&r->item);
  g_clear_object(&r->kids);
  PARENT_FIN(o);
}
static void tree_fill(Model *m, guint at, GListModel *l, GtkTreeListRow *up) {
  static GType t;
  if (!t)
    t = rule_type("GtkTreeListRow", sizeof(GtkTreeListRow), row_fin);
  guint n = g_list_model_get_n_items(l);
  for (guint i = 0; i < n; i++) {
    GtkTreeListRow *r = g_object_new(t, NULL);
    r->tree = m;
    r->parent = up ? g_object_ref(up) : NULL;
    r->depth = up ? up->depth + 1 : 0;
    r->item = g_list_model_get_item(l, i);
    g_ptr_array_insert(m->a, (int)(at + i), r);
  }
  if (n)
    g_list_model_items_changed(G_LIST_MODEL(m), at, 0, n);
  for (guint i = n; i-- > 0 && m->autoexp;)
    gtk_tree_list_row_set_expanded(m->a->pdata[at + i], TRUE);
}
static void tree_forget(Model *m) {
  for (guint i = 0; i < m->a->len; i++)
    ((GtkTreeListRow *)m->a->pdata[i])->tree = NULL;
  if (m->cfree)
    m->cfree(m->cdata);
}
GtkTreeListModel *gtk_tree_list_model_new(GListModel *root, gboolean pass,
                                          gboolean autoexpand,
                                          GtkTreeListModelCreateModelFunc f,
                                          gpointer data, GDestroyNotify d) {
  Model *m = model(M_TREE);
  (void)pass;
  m->src = root;
  m->autoexp = autoexpand;
  m->create = f, m->cdata = data, m->cfree = d;
  tree_fill(m, 0, root, NULL);
  return (GtkTreeListModel *)m;
}
GListModel *gtk_tree_list_model_get_model(GtkTreeListModel *m) {
  return M(m)->src;
}
guint gtk_tree_list_row_get_depth(GtkTreeListRow *r) { return r->depth; }
guint gtk_tree_list_row_get_position(GtkTreeListRow *r) {
  guint at;
  return r->tree && g_ptr_array_find(r->tree->a, r, &at)
             ? at
             : GTK_INVALID_LIST_POSITION;
}
gpointer gtk_tree_list_row_get_item(GtkTreeListRow *r) {
  return r->item ? g_object_ref(r->item) : NULL;
}
GtkTreeListRow *gtk_tree_list_row_get_parent(GtkTreeListRow *r) {
  return r->parent ? g_object_ref(r->parent) : NULL;
}
gboolean gtk_tree_list_row_is_expandable(GtkTreeListRow *r) {
  if (!r->asked && r->tree) {
    r->asked = TRUE;
    r->kids = r->tree->create(r->item, r->tree->cdata);
  }
  return r->kids != NULL;
}
gboolean gtk_tree_list_row_get_expanded(GtkTreeListRow *r) { return r->open; }
void gtk_tree_list_row_set_expanded(GtkTreeListRow *r, gboolean on) {
  Model *m = r->tree;
  guint at = gtk_tree_list_row_get_position(r), n = 0;
  if (at == GTK_INVALID_LIST_POSITION || r->open == (on != 0) ||
      !gtk_tree_list_row_is_expandable(r))
    return;
  r->open = on != 0;
  if (on)
    tree_fill(m, at + 1, r->kids, r);
  else {
    for (; at + 1 + n < m->a->len; n++) {
      GtkTreeListRow *c = m->a->pdata[at + 1 + n];
      if (c->depth <= r->depth)
        break;
      c->tree = NULL;
    }
    if (n) {
      g_ptr_array_remove_range(m->a, at + 1, n);
      g_list_model_items_changed(G_LIST_MODEL(m), at + 1, n, 0);
    }
  }
  g_signal_emit_by_name(r, "changed");
}

static int dir_find(Model *m, GFile *f) {
  char *n = g_file_get_basename(f);
  int r = -1;
  for (guint i = 0; i < m->a->len && r < 0; i++)
    if (!g_strcmp0(g_file_info_get_name(m->a->pdata[i]), n))
      r = (int)i;
  g_free(n);
  return r;
}
static void dir_put(Model *m, GFile *f, GFileInfo *i) {
  int at = dir_find(m, f);
  g_file_info_set_attribute_object(i, "standard::file", G_OBJECT(f));
  if (at >= 0) {
    g_object_unref(m->a->pdata[at]);
    m->a->pdata[at] = i;
    g_list_model_items_changed(G_LIST_MODEL(m), (guint)at, 1, 1);
  } else {
    g_ptr_array_add(m->a, i);
    g_list_model_items_changed(G_LIST_MODEL(m), m->a->len - 1, 0, 1);
  }
}
static void dir_info(GObject *f, GAsyncResult *r, gpointer d) {
  GFileInfo *i = g_file_query_info_finish(G_FILE(f), r, NULL);
  GCancellable *c = g_object_get_data(G_OBJECT(r), "c");
  (void)c;
  Model *m = d;
  if (i && m->dir && g_file_has_parent(G_FILE(f), m->dir))
    dir_put(m, G_FILE(f), i);
  else
    g_clear_object(&i);
  g_object_unref(m);
}
static void dir_drop(Model *m, GFile *f) {
  int at = dir_find(m, f);
  if (at >= 0) {
    g_ptr_array_remove_index(m->a, (guint)at);
    g_list_model_items_changed(G_LIST_MODEL(m), (guint)at, 1, 0);
  }
}
static void dir_event(GFileMonitor *mon, GFile *f, GFile *o,
                      GFileMonitorEvent e, Model *m) {
  (void)mon;
  if (e == G_FILE_MONITOR_EVENT_DELETED || e == G_FILE_MONITOR_EVENT_MOVED_OUT)
    dir_drop(m, f);
  else if (e == G_FILE_MONITOR_EVENT_RENAMED) {
    dir_drop(m, f);
    if (o)
      g_file_query_info_async(o, m->attrs, 0, G_PRIORITY_DEFAULT, m->cancel,
                              dir_info, g_object_ref(m));
  } else if (e == G_FILE_MONITOR_EVENT_CREATED ||
             e == G_FILE_MONITOR_EVENT_MOVED_IN ||
             e == G_FILE_MONITOR_EVENT_CHANGES_DONE_HINT ||
             e == G_FILE_MONITOR_EVENT_ATTRIBUTE_CHANGED)
    g_file_query_info_async(f, m->attrs, 0, G_PRIORITY_DEFAULT, m->cancel,
                            dir_info, g_object_ref(m));
}
typedef struct {
  Model *m;
  GCancellable *c;
} Job;
static void dir_done(Job *j, GError *e) {
  if (j->c == j->m->cancel) {
    j->m->loading = FALSE;
    if (e) {
      g_clear_error(&j->m->err);
      j->m->err = g_error_copy(e);
      g_object_notify_by_pspec(G_OBJECT(j->m), mprops[MP_ERROR]);
    }
    g_object_notify_by_pspec(G_OBJECT(j->m), mprops[MP_LOADING]);
  }
  g_clear_error(&e);
  g_object_unref(j->m);
  g_object_unref(j->c);
  g_free(j);
}
static void dir_next(GObject *en, GAsyncResult *r, gpointer d) {
  Job *j = d;
  GError *e = NULL;
  GList *l = g_file_enumerator_next_files_finish(G_FILE_ENUMERATOR(en), r, &e);
  if (!l || j->c != j->m->cancel) {
    g_list_free_full(l, g_object_unref);
    g_object_unref(en);
    dir_done(j, e);
    return;
  }
  guint at = j->m->a->len, n = 0;
  for (GList *i = l; i; i = i->next, n++) {
    GFile *f = g_file_enumerator_get_child(G_FILE_ENUMERATOR(en), i->data);
    g_file_info_set_attribute_object(i->data, "standard::file", G_OBJECT(f));
    g_object_unref(f);
    g_ptr_array_add(j->m->a, i->data);
  }
  g_list_free(l);
  g_list_model_items_changed(G_LIST_MODEL(j->m), at, 0, n);
  g_file_enumerator_next_files_async(G_FILE_ENUMERATOR(en), 200,
                                     G_PRIORITY_DEFAULT, j->c, dir_next, j);
}
static void dir_open(GObject *f, GAsyncResult *r, gpointer d) {
  GError *e = NULL;
  Job *j = d;
  GFileEnumerator *en = g_file_enumerate_children_finish(G_FILE(f), r, &e);
  if (!en || j->c != j->m->cancel) {
    g_clear_object(&en);
    dir_done(j, e);
    return;
  }
  g_file_enumerator_next_files_async(en, 200, G_PRIORITY_DEFAULT, j->c,
                                     dir_next, j);
}
GtkDirectoryList *gtk_directory_list_new(const char *attrs, GFile *f) {
  Model *m = model(M_DIR);
  m->attrs = g_strdup(attrs);
  gtk_directory_list_set_file((GtkDirectoryList *)m, f);
  if (f)
    g_object_unref(f);
  return (GtkDirectoryList *)m;
}
const GError *gtk_directory_list_get_error(GtkDirectoryList *d) {
  return M(d)->err;
}
void gtk_directory_list_set_file(GtkDirectoryList *l, GFile *f) {
  Model *m = M(l);
  if (m->dir == f || (f && m->dir && g_file_equal(f, m->dir)))
    return;
  if (m->cancel) {
    g_cancellable_cancel(m->cancel);
    g_clear_object(&m->cancel);
  }
  g_clear_object(&m->mon);
  g_clear_error(&m->err);
  g_set_object(&m->dir, f);
  guint n = m->a->len;
  if (n) {
    g_ptr_array_set_size(m->a, 0);
    g_list_model_items_changed(G_LIST_MODEL(m), 0, n, 0);
  }
  if (!f)
    return;
  m->cancel = g_cancellable_new();
  m->loading = TRUE;
  m->mon = g_file_monitor_directory(f, G_FILE_MONITOR_WATCH_MOVES, NULL, NULL);
  if (m->mon)
    g_signal_connect(m->mon, "changed", G_CALLBACK(dir_event), m);
  Job *j = g_new(Job, 1);
  *j = (Job){g_object_ref(m), g_object_ref(m->cancel)};
  g_file_enumerate_children_async(f, m->attrs, 0, G_PRIORITY_DEFAULT, m->cancel,
                                  dir_open, j);
}

struct _GtkBitset {
  guint n;
  guint8 *b;
};
static GtkBitset *bits_new(guint n) {
  GtkBitset *b = g_new(GtkBitset, 1);
  b->n = n;
  b->b = g_malloc0(n);
  return b;
}
GtkBitset *gtk_bitset_new_empty(void) { return bits_new(0); }
gboolean gtk_bitset_add(GtkBitset *b, guint v) {
  if (v >= b->n) {
    b->b = g_realloc(b->b, v + 1);
    memset(b->b + b->n, 0, v + 1 - b->n);
    b->n = v + 1;
  }
  gboolean was = b->b[v];
  b->b[v] = 1;
  return !was;
}
gboolean gtk_bitset_remove(GtkBitset *b, guint v) {
  gboolean was = v < b->n && b->b[v];
  if (was)
    b->b[v] = 0;
  return was;
}
void gtk_bitset_remove_all(GtkBitset *b) {
  if (b->n)
    memset(b->b, 0, b->n);
}
guint gtk_bitset_get_minimum(const GtkBitset *b) {
  for (guint i = 0; i < b->n; i++)
    if (b->b[i])
      return i;
  return G_MAXUINT;
}
gboolean gtk_bitset_is_empty(const GtkBitset *b) {
  return gtk_bitset_get_minimum(b) == G_MAXUINT;
}
GtkBitset *gtk_bitset_new_range(guint s, guint n) {
  GtkBitset *b = bits_new(s + n);
  memset(b->b + s, 1, n);
  return b;
}
guint64 gtk_bitset_get_size(const GtkBitset *b) {
  guint64 n = 0;
  for (guint i = 0; i < b->n; i++)
    n += b->b[i];
  return n;
}
void gtk_bitset_subtract(GtkBitset *b, const GtkBitset *o) {
  for (guint i = 0; i < b->n && i < o->n; i++)
    if (o->b[i])
      b->b[i] = 0;
}
void gtk_bitset_unref(GtkBitset *b) {
  g_free(b->b);
  g_free(b);
}
static gboolean bits_from(GtkBitsetIter *i, guint at, guint *v) {
  for (; at < i->set->n; at++)
    if (i->set->b[at]) {
      i->pos = at;
      *v = at;
      return TRUE;
    }
  return FALSE;
}
gboolean gtk_bitset_iter_init_first(GtkBitsetIter *i, const GtkBitset *b,
                                    guint *v) {
  i->set = (GtkBitset *)b;
  i->pos = 0;
  return bits_from(i, 0, v);
}
gboolean gtk_bitset_iter_next(GtkBitsetIter *i, guint *v) {
  return bits_from(i, i->pos + 1, v);
}

static void emit_sel(Model *m, guint a, guint n) {
  if (n)
    g_signal_emit(m, sel_changed, 0, a, n);
}
static void bits_fit(Model *m, guint n) {
  if (n > m->nbits) {
    m->bits = g_realloc(m->bits, n);
    memset(m->bits + m->nbits, 0, n - m->nbits);
  }
  m->nbits = n;
}
static void sel_src(GListModel *l, guint p, guint r, guint a, Model *m) {
  guint n = g_list_model_get_n_items(l), old = m->sel;
  gboolean notify = FALSE, lost = FALSE;
  if (m->kind == M_MULTI) {
    for (guint i = p; i < p + r && i < m->nbits; i++)
      lost |= m->bits[i];
    guint was = m->nbits;
    if (a > r)
      bits_fit(m, was + a - r);
    memmove(m->bits + p + a, m->bits + p + r, was - p - r);
    if (m->bits)
      memset(m->bits + p, 0, a);
    m->nbits = n;
  } else if (m->kind == M_SINGLE) {
    if (m->sel != GTK_INVALID_LIST_POSITION && m->sel >= p) {
      if (m->sel >= p + r)
        m->sel = m->sel - r + a;
      else {
        guint f = GTK_INVALID_LIST_POSITION;
        for (guint i = p; i < p + a && f == GTK_INVALID_LIST_POSITION; i++) {
          gpointer x = g_list_model_get_item(l, i);
          if (x == m->rule)
            f = i;
          g_object_unref(x);
        }
        notify = f == GTK_INVALID_LIST_POSITION;
        m->sel = f != GTK_INVALID_LIST_POSITION ? f
                 : m->autosel && n              ? MIN(p, n - 1)
                                                : GTK_INVALID_LIST_POSITION;
      }
    } else if (m->sel == GTK_INVALID_LIST_POSITION && m->autosel && n) {
      m->sel = 0;
      notify = TRUE;
    }
    gpointer x = m->sel != GTK_INVALID_LIST_POSITION
                     ? g_list_model_get_item(l, m->sel)
                     : NULL;
    g_set_object(&m->rule, x);
    g_clear_object(&x);
  }
  g_list_model_items_changed(G_LIST_MODEL(m), p, r, a);
  if (lost)
    g_signal_emit(m, sel_changed, 0, 0u, n);
  if (old != m->sel)
    g_object_notify_by_pspec(G_OBJECT(m), mprops[MP_SELECTED]);
  if (notify)
    g_object_notify_by_pspec(G_OBJECT(m), mprops[MP_ITEM]);
}
static Model *selection(int kind, GListModel *s) {
  Model *m = model(kind);
  m->src = s;
  m->autosel = kind == M_SINGLE;
  if (s) {
    m->hsrc = g_signal_connect(s, "items-changed", G_CALLBACK(sel_src), m);
    guint n = g_list_model_get_n_items(s);
    bits_fit(m, n);
    if (n && kind == M_SINGLE)
      gtk_single_selection_set_selected((GtkSingleSelection *)m, 0);
  }
  return m;
}
GtkSingleSelection *gtk_single_selection_new(GListModel *s) {
  return (GtkSingleSelection *)selection(M_SINGLE, s);
}
GtkMultiSelection *gtk_multi_selection_new(GListModel *s) {
  return (GtkMultiSelection *)selection(M_MULTI, s);
}
GListModel *gtk_single_selection_get_model(GtkSingleSelection *s) {
  return M(s)->src;
}
guint gtk_single_selection_get_selected(GtkSingleSelection *s) {
  return M(s)->sel;
}
gpointer gtk_single_selection_get_selected_item(GtkSingleSelection *s) {
  return M(s)->rule;
}
void gtk_single_selection_set_selected(GtkSingleSelection *s, guint pos) {
  Model *m = M(s);
  guint n = model_n((GListModel *)m), old = m->sel;
  if (pos >= n)
    pos = GTK_INVALID_LIST_POSITION;
  if (pos == GTK_INVALID_LIST_POSITION && m->autosel && n)
    return;
  if (pos == old)
    return;
  m->sel = pos;
  gpointer x = pos != GTK_INVALID_LIST_POSITION
                   ? g_list_model_get_item(m->src, pos)
                   : NULL;
  g_set_object(&m->rule, x);
  g_clear_object(&x);
  guint a = MIN(old, pos),
        b = old == GTK_INVALID_LIST_POSITION || pos == GTK_INVALID_LIST_POSITION
                ? a
                : MAX(old, pos);
  emit_sel(m, a, b - a + 1);
  g_object_notify_by_pspec(G_OBJECT(m), mprops[MP_SELECTED]);
  g_object_notify_by_pspec(G_OBJECT(m), mprops[MP_ITEM]);
}
void gtk_single_selection_set_autoselect(GtkSingleSelection *s, gboolean on) {
  M(s)->autosel = on;
}
void gtk_single_selection_set_can_unselect(GtkSingleSelection *s, gboolean on) {
  M(s)->unsel = on;
}
gboolean gtk_selection_model_is_selected(GtkSelectionModel *s, guint pos) {
  Model *m = M(s);
  return m->kind == M_SINGLE
             ? m->sel == pos
             : m->kind == M_MULTI && pos < m->nbits && m->bits[pos];
}
GtkBitset *gtk_selection_model_get_selection(GtkSelectionModel *s) {
  guint n = model_n((GListModel *)s);
  GtkBitset *b = bits_new(n);
  for (guint i = 0; i < n; i++)
    b->b[i] = gtk_selection_model_is_selected(s, i);
  return b;
}
gboolean gtk_selection_model_set_selection(GtkSelectionModel *s, GtkBitset *sel,
                                           GtkBitset *mask) {
  Model *m = M(s);
  guint n = model_n((GListModel *)s);
  if (m->kind == M_SINGLE) {
    for (guint i = 0; i < n && i < mask->n; i++)
      if (mask->b[i] && i < sel->n && sel->b[i]) {
        gtk_single_selection_set_selected((GtkSingleSelection *)s, i);
        return TRUE;
      }
    if (m->sel < mask->n && mask->b[m->sel])
      gtk_single_selection_set_selected((GtkSingleSelection *)s,
                                        GTK_INVALID_LIST_POSITION);
    return TRUE;
  }
  if (m->kind != M_MULTI)
    return FALSE;
  guint lo = n, hi = 0;
  for (guint i = 0; i < n && i < mask->n; i++) {
    guint8 on = i < sel->n && sel->b[i];
    if (mask->b[i] && m->bits[i] != on) {
      m->bits[i] = on;
      lo = MIN(lo, i);
      hi = i;
    }
  }
  if (lo <= hi && lo < n)
    emit_sel(m, lo, hi - lo + 1);
  return TRUE;
}
static void sel_range(GtkSelectionModel *s, guint a, guint b, gboolean on,
                      gboolean only) {
  guint n = model_n((GListModel *)s);
  GtkBitset *sel =
      on ? gtk_bitset_new_range(MIN(a, b), MAX(a, b) - MIN(a, b) + 1)
         : bits_new(0);
  GtkBitset *mask =
      only ? gtk_bitset_new_range(0, n)
           : gtk_bitset_new_range(MIN(a, b), MAX(a, b) - MIN(a, b) + 1);
  gtk_selection_model_set_selection(s, sel, mask);
  gtk_bitset_unref(sel);
  gtk_bitset_unref(mask);
}
gboolean gtk_selection_model_select_all(GtkSelectionModel *s) {
  guint n = model_n((GListModel *)s);
  if (n && M(s)->kind == M_MULTI)
    sel_range(s, 0, n - 1, TRUE, FALSE);
  return TRUE;
}
gboolean gtk_selection_model_unselect_all(GtkSelectionModel *s) {
  guint n = model_n((GListModel *)s);
  if (n)
    sel_range(s, 0, n - 1, FALSE, FALSE);
  return TRUE;
}
gboolean gtk_selection_model_select_item(GtkSelectionModel *s, guint p,
                                         gboolean only) {
  sel_range(s, p, p, TRUE, only);
  return TRUE;
}
gboolean gtk_selection_model_unselect_item(GtkSelectionModel *s, guint p) {
  sel_range(s, p, p, FALSE, FALSE);
  return TRUE;
}

static void li_fin(GObject *o) {
  g_clear_object(&((GtkListItem *)o)->item);
  PARENT_FIN(o);
}
static void li_init(gpointer c, gpointer d) {
  (void)d;
  G_OBJECT_CLASS(c)->finalize = li_fin;
}
static GType li_type(void) {
  static GType t;
  if (!t)
    t = g_type_register_static(G_TYPE_OBJECT, "GtkListItem",
                               info(sizeof(GtkListItem), li_init), 0);
  return t;
}
GtkWidget *gtk_list_item_get_child(GtkListItem *i) { return i->child; }
gpointer gtk_list_item_get_item(GtkListItem *i) { return i->item; }
guint gtk_list_item_get_position(GtkListItem *i) {
  return i->bound ? i->pos : GTK_INVALID_LIST_POSITION;
}

GtkListItemFactory *gtk_signal_list_item_factory_new(void) {
  static GType t;
  if (!t) {
    t = g_type_register_static(G_TYPE_OBJECT, "GtkSignalListItemFactory",
                               info(sizeof(GObject), NULL), 0);
    static const char *const n[] = {"setup", "bind", "unbind", "teardown"};
    for (int i = 0; i < 4; i++)
      g_signal_new(n[i], t, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL, G_TYPE_NONE,
                   1, G_TYPE_OBJECT);
  }
  return g_object_new(t, NULL);
}

typedef struct {
  GtkSelectionModel *sel;
  gulong h1, h2;
  GtkListItemFactory *f;
  GPtrArray *cols;
  GtkSorter *sorter;
  int rowh, colw, ncols, maxcols, hh, natw, minw;
  guint cur, anchor, want;
  int wantflags, drag, dragx, over;
  gboolean seps, haswant, late, placing;
  guint lateidx;
} View;

typedef struct {
  GtkListItem **it;
  int n;
  guint pos;
} RowV;

void gtk_list_item_set_activatable(GtkListItem *i, gboolean on) {
  (void)i, (void)on;
}
void gtk_list_item_set_focusable(GtkListItem *i, gboolean on) {
  (void)i, (void)on;
}
void gtk_list_item_set_selectable(GtkListItem *i, gboolean on) {
  i->nosel = !on;
}
void gtk_list_item_set_child(GtkListItem *i, GtkWidget *c) {
  GtkWidget *host = g_object_get_data(G_OBJECT(i), "tg-host");
  if (i->child)
    tg_detach(i->child);
  i->child = c;
  if (c && host)
    tg_attach(host, c, NULL);
}

static GtkWidget *view_of(GtkWidget *w) {
  while (w && (w->kind < K_LISTVIEW || w->kind > K_COLUMNVIEW))
    w = w->parent;
  return w;
}

static void unbind(GtkWidget *r) {
  RowV *v = r->p;
  GtkWidget *vw = view_of(r);
  View *l = vw ? vw->p : NULL;
  for (int i = 0; i < v->n; i++)
    if (v->it[i]->bound) {
      GtkListItemFactory *f =
          l ? (l->cols ? ((GtkColumnViewColumn *)l->cols->pdata[i])->f : l->f)
            : NULL;
      if (f)
        g_signal_emit_by_name(f, "unbind", v->it[i]);
      v->it[i]->bound = FALSE;
      g_clear_object(&v->it[i]->item);
    }
  v->pos = GTK_INVALID_LIST_POSITION;
}

static void bind_row(GtkWidget *w, GtkWidget *r, guint pos) {
  View *l = w->p;
  RowV *v = r->p;
  if (v->pos == pos)
    return;
  unbind(r);
  gpointer x = g_list_model_get_item(G_LIST_MODEL(l->sel), pos);
  if (!x)
    return;
  v->pos = pos;
  for (int i = 0; i < v->n; i++) {
    v->it[i]->item = g_object_ref(x);
    v->it[i]->pos = pos;
    v->it[i]->bound = TRUE;
    g_signal_emit_by_name(
        l->cols ? ((GtkColumnViewColumn *)l->cols->pdata[i])->f : l->f, "bind",
        v->it[i]);
  }
  g_object_unref(x);
  tg_state(r, S_SELECTED, gtk_selection_model_is_selected(l->sel, pos));
  tg_draw(r);
}

static GtkWidget *new_row(GtkWidget *w) {
  View *l = w->p;
  GtkWidget *r = tg_new(K_ROW, NULL);
  RowV *v = r->p = g_new0(RowV, 1);
  v->pos = GTK_INVALID_LIST_POSITION;
  v->n = l->cols ? (int)l->cols->len : 1;
  v->it = g_new0(GtkListItem *, (gsize)v->n + 1);
  tg_attach(w, r, NULL);
  for (int i = 0; i < v->n; i++) {
    GtkListItem *it = v->it[i] = g_object_new(li_type(), NULL);
    GtkWidget *host = r;
    if (l->cols) {
      host = tg_new(K_CELL, NULL);
      tg_attach(r, host, NULL);
    }
    g_object_set_data(G_OBJECT(it), "tg-host", host);
    g_signal_emit_by_name(
        l->cols ? ((GtkColumnViewColumn *)l->cols->pdata[i])->f : l->f, "setup",
        it);
  }
  return r;
}

static guint count(View *l) {
  return l->sel ? g_list_model_get_n_items(G_LIST_MODEL(l->sel)) : 0;
}

static void probe(GtkWidget *w) {
  View *l = w->p;
  if (!count(l))
    return;
  GtkWidget *r = w->first ? w->first : new_row(w);
  if (((RowV *)r->p)->pos == GTK_INVALID_LIST_POSITION)
    bind_row(w, r, 0);
  r->visible = 1;
  int a, b;
  if (!l->cols) {
    tg_measure(r, 0, -1, &a, &b);
    l->minw = MAX(l->minw, a);
    l->natw = MAX(l->natw, b);
  }
  if (!l->rowh) {
    tg_measure(r, 1,
               l->cols                 ? -1
               : w->kind == K_GRIDVIEW ? l->natw
               : w->w > 0              ? w->w
                                       : -1,
               &a, &b);
    l->rowh = MAX(8, b);
  }
}

static void columns(GtkWidget *w, int width) {
  View *l = w->p;
  int sum = 0, ex = 0;
  static PangoLayout *p;
  if (!p)
    p = pango_layout_new(tg_pango);
  tg_font(p, tg_style(w));
  for (guint i = 0; i < l->cols->len; i++) {
    GtkColumnViewColumn *c = l->cols->pdata[i];
    if (!c->nat) {
      int a, b;
      pango_layout_set_text(p, c->title ? c->title : "", -1);
      pango_layout_get_pixel_size(p, &a, &b);
      c->nat = a + 24;
      l->hh = MAX(l->hh, b + 8);
    }
    for (GtkWidget *r = w->first; r && c->fixed <= 0; r = r->next) {
      int a, b, k = (int)i;
      GtkWidget *cell = r->first;
      while (cell && k--)
        cell = cell->next;
      if (cell && ((RowV *)r->p)->pos != GTK_INVALID_LIST_POSITION) {
        tg_measure(cell, 0, -1, &a, &b);
        c->nat = MAX(c->nat, b);
      }
    }
    c->w = c->fixed > 0 ? c->fixed : c->nat;
    sum += c->w;
    ex += c->expand;
  }
  int left = width - sum;
  for (guint i = 0; i < l->cols->len && ex && left; i++) {
    GtkColumnViewColumn *c = l->cols->pdata[i];
    if (c->expand) {
      int d = left / ex--;
      int n = MAX(80, c->w + d);
      left -= n - c->w;
      c->w = n;
    }
  }
  for (int i = (int)l->cols->len - 1; i >= 0 && left < 0; i--) {
    GtkColumnViewColumn *c = l->cols->pdata[i];
    int d = MIN(-left, MAX(0, c->w - 48));
    c->w -= d;
    left += d;
  }
}

static void place(GtkWidget *w) {
  View *l = w->p;
  guint n = count(l);
  if (l->placing)
    return;
  l->placing = TRUE;
  if (n && !l->rowh)
    probe(w);
  int h = MAX(1, l->rowh), top = 0, page = w->h, cols = MAX(1, l->ncols);
  if (w->parent && w->parent->kind == K_SCROLLED) {
    const Scrolled *s = w->parent->p;
    top = (int)s->v->value;
    page = (int)s->v->page;
  } else if (w->parent) {
    for (GtkWidget *i = w; i->parent; i = i->parent)
      if (i->parent->kind == K_SCROLLED) {
        page = w->h;
        break;
      }
  }
  guint a = (guint)MAX(0, top / h) * (guint)cols,
        b = (guint)((top + page) / h + 1) * (guint)cols;
  b = MIN(b, n);
  a = MIN(a, b);
  gboolean *have = g_new0(gboolean, b - a + 1);
  GSList *spare = NULL;
  for (GtkWidget *r = w->first; r; r = r->next) {
    RowV *v = r->p;
    if (v->pos != GTK_INVALID_LIST_POSITION && v->pos >= a && v->pos < b &&
        !have[v->pos - a])
      have[v->pos - a] = TRUE;
    else
      spare = g_slist_prepend(spare, r);
  }
  for (guint i = a; i < b; i++) {
    if (have[i - a])
      continue;
    GtkWidget *r = spare ? spare->data : new_row(w);
    if (spare)
      spare = g_slist_delete_link(spare, spare);
    bind_row(w, r, i);
  }
  for (GSList *i = spare; i; i = i->next) {
    unbind(i->data);
    ((GtkWidget *)i->data)->w = 0;
    ((GtkWidget *)i->data)->shown = 0;
  }
  g_slist_free(spare);
  g_free(have);
  int need = 0;
  for (GtkWidget *r = w->first; r; r = r->next) {
    const RowV *v = r->p;
    if (v->pos == GTK_INVALID_LIST_POSITION)
      continue;
    r->shown = 1;
    int m, nt, cw = l->colw > 0 ? l->colw : w->w;
    tg_measure(r, 1, cw, &m, &nt);
    need = MAX(need, nt);
    tg_allocate(r, (int)(v->pos % (guint)cols) * cw,
                l->hh + (int)(v->pos / (guint)cols) * h, cw, h);
  }
  l->placing = FALSE;
  if (need > l->rowh) {
    l->rowh = need;
    w->mvalid = 0;
    tg_layout(w);
  }
}

gboolean ls_scrolled(GtkWidget *w) {
  if (w->kind < K_LISTVIEW || w->kind > K_COLUMNVIEW)
    return FALSE;
  Win *n = tg_win(w);
  gboolean before = n && n->need_layout;
  int h = ((View *)w->p)->rowh;
  place(w);
  if (n && h == ((View *)w->p)->rowh)
    n->need_layout = before;
  return TRUE;
}

static void sel_moved(GtkSelectionModel *s, guint p, guint n, GtkWidget *w) {
  for (GtkWidget *r = w->first; r; r = r->next) {
    const RowV *v = r->p;
    if (v->pos != GTK_INVALID_LIST_POSITION && v->pos - p < n)
      tg_state(r, S_SELECTED, gtk_selection_model_is_selected(s, v->pos));
  }
  if (M(s)->kind == M_SINGLE && M(s)->sel != GTK_INVALID_LIST_POSITION)
    ((View *)w->p)->cur = M(s)->sel;
}

static void items_moved(GListModel *m, guint p, guint r, guint a,
                        GtkWidget *w) {
  View *l = w->p;
  guint n = g_list_model_get_n_items(m);
  for (GtkWidget *i = w->first; i; i = i->next) {
    RowV *v = i->p;
    if (v->pos == GTK_INVALID_LIST_POSITION || v->pos < p)
      continue;
    if (r == a && v->pos >= p + r)
      continue;
    unbind(i);
  }
  if (l->cur >= p + r && r != a)
    l->cur += a - r;
  else if (l->cur >= p && l->cur < p + r)
    l->cur = MIN(l->cur, n ? n - 1 : 0);
  if (l->cur >= n)
    l->cur = n ? n - 1 : 0;
  l->anchor = l->cur;
  tg_layout(w);
  tg_draw(w);
}

static void view_model(GtkWidget *w, GtkSelectionModel *m) {
  View *l = w->p;
  if (l->sel) {
    g_signal_handler_disconnect(l->sel, l->h1);
    g_signal_handler_disconnect(l->sel, l->h2);
    g_object_unref(l->sel);
  }
  for (GtkWidget *r = w->first; r; r = r->next)
    unbind(r);
  l->sel = m;
  if (m) {
    l->h1 = g_signal_connect(m, "items-changed", G_CALLBACK(items_moved), w);
    l->h2 = g_signal_connect(m, "selection-changed", G_CALLBACK(sel_moved), w);
    if (M(m)->kind == M_SINGLE && M(m)->sel != GTK_INVALID_LIST_POSITION)
      l->cur = M(m)->sel;
  }
  tg_layout(w);
  tg_draw(w);
}

static GtkWidget *view(int kind, GtkSelectionModel *m, GtkListItemFactory *f) {
  GtkWidget *w = tg_new(kind, NULL);
  View *l = w->p = g_new0(View, 1);
  w->focusable = 1;
  l->f = f;
  l->ncols = 1;
  l->maxcols = 7;
  l->drag = -1;
  if (kind == K_COLUMNVIEW) {
    l->cols = g_ptr_array_new_with_free_func(g_object_unref);
    l->sorter = sorter();
    l->sorter->view = TRUE;
  }
  view_model(w, m);
  return w;
}
GtkWidget *gtk_list_view_new(GtkSelectionModel *m, GtkListItemFactory *f) {
  return view(K_LISTVIEW, m, f);
}
GtkSelectionModel *gtk_list_view_get_model(GtkListView *w) {
  return ((View *)w->p)->sel;
}
void gtk_list_view_set_model(GtkListView *w, GtkSelectionModel *m) {
  if (((View *)w->p)->sel != m)
    view_model(w, m ? g_object_ref(m) : NULL);
}
void gtk_list_view_set_factory(GtkListView *w, GtkListItemFactory *f) {
  while (w->first)
    tg_detach(w->first);
  g_set_object(&((View *)w->p)->f, f);
  tg_layout(w);
}
GtkWidget *gtk_grid_view_new(GtkSelectionModel *m, GtkListItemFactory *f) {
  return view(K_GRIDVIEW, m, f);
}
void gtk_grid_view_set_max_columns(GtkGridView *w, guint n) {
  ((View *)w->p)->maxcols = (int)n;
  tg_layout(w);
}
GtkWidget *gtk_column_view_new(GtkSelectionModel *m) {
  return view(K_COLUMNVIEW, m, NULL);
}
void gtk_column_view_set_model(GtkColumnView *w, GtkSelectionModel *m) {
  if (((View *)w->p)->sel != m)
    view_model(w, m ? g_object_ref(m) : NULL);
}
GtkSorter *gtk_column_view_get_sorter(GtkColumnView *w) {
  return ((View *)w->p)->sorter;
}
void gtk_column_view_set_show_column_separators(GtkColumnView *w, gboolean on) {
  ((View *)w->p)->seps = on;
}
void gtk_column_view_append_column(GtkColumnView *w, GtkColumnViewColumn *c) {
  while (w->first)
    tg_detach(w->first);
  c->view = w;
  g_ptr_array_add(((View *)w->p)->cols, g_object_ref(c));
  tg_layout(w);
}
void gtk_column_view_sort_by_column(GtkColumnView *w, GtkColumnViewColumn *c,
                                    GtkSortType t) {
  View *l = w->p;
  l->sorter->col = c;
  l->sorter->desc = t == GTK_SORT_DESCENDING;
  g_signal_emit_by_name(l->sorter, "changed");
  tg_draw(w);
}
static void col_fin(GObject *o) {
  GtkColumnViewColumn *c = (GtkColumnViewColumn *)o;
  g_free(c->title);
  g_clear_object(&c->f);
  g_clear_object(&c->sorter);
  PARENT_FIN(o);
}
static void col_init(gpointer c, gpointer d) {
  (void)d;
  G_OBJECT_CLASS(c)->finalize = col_fin;
}
GtkColumnViewColumn *gtk_column_view_column_new(const char *t,
                                                GtkListItemFactory *f) {
  static GType ty;
  if (!ty)
    ty = g_type_register_static(G_TYPE_OBJECT, "GtkColumnViewColumn",
                                info(sizeof(GtkColumnViewColumn), col_init), 0);
  GtkColumnViewColumn *c = g_object_new(ty, NULL);
  c->title = g_strdup(t);
  c->f = f;
  return c;
}
void gtk_column_view_column_set_expand(GtkColumnViewColumn *c, gboolean on) {
  c->expand = on;
}
void gtk_column_view_column_set_fixed_width(GtkColumnViewColumn *c, int w) {
  c->fixed = w;
  if (c->view)
    tg_layout(c->view);
}
void gtk_column_view_column_set_resizable(GtkColumnViewColumn *c, gboolean on) {
  c->resizable = on;
}
void gtk_column_view_column_set_sorter(GtkColumnViewColumn *c, GtkSorter *s) {
  g_set_object(&c->sorter, s);
}

void ls_measure(GtkWidget *w, int o, int f, int *min, int *nat) {
  if (w->kind == K_ROW || w->kind == K_CELL) {
    int a, b, i = 0;
    GtkWidget *vw = view_of(w);
    const View *l = vw ? vw->p : NULL;
    for (GtkWidget *c = w->first; c; c = c->next, i++) {
      gboolean cell = w->kind == K_ROW && l && l->cols;
      tg_measure(c, o,
                 cell ? (o && i < (int)l->cols->len
                             ? ((GtkColumnViewColumn *)l->cols->pdata[i])->w
                             : -1)
                      : f,
                 &a, &b);
      if (cell && !o)
        *min += a, *nat += b;
      else
        *min = MAX(*min, a), *nat = MAX(*nat, b);
    }
    return;
  }
  View *l = w->p;
  probe(w);
  if (l->cols && !l->hh)
    columns(w, 0);
  if (!o) {
    *min = w->kind == K_LISTVIEW   ? l->minw
           : w->kind == K_GRIDVIEW ? l->natw
                                   : 120;
    *nat = MAX(*min, w->kind == K_COLUMNVIEW ? 300 : l->natw);
    return;
  }
  int cols = w->kind == K_GRIDVIEW && f > 0
                 ? CLAMP(f / MAX(1, l->natw), 1, MAX(1, l->maxcols))
                 : 1;
  *min = l->hh + l->rowh;
  *nat = l->hh + (int)((count(l) + (guint)cols - 1) / (guint)cols) * l->rowh;
  *min = MIN(*min, *nat);
}

void ls_allocate(GtkWidget *w, int width, int height) {
  (void)height;
  if (w->kind == K_CELL || w->kind == K_ROW) {
    const Style *s = tg_style(w);
    GtkWidget *vw = view_of(w);
    const View *l = vw ? vw->p : NULL;
    int x = s->pad[3], y = s->pad[0], i = 0, iw = width - x - s->pad[1],
        ih = w->h - y - s->pad[2];
    for (GtkWidget *c = w->first; c; c = c->next, i++) {
      if (w->kind == K_ROW && l && l->cols) {
        int cw = i < (int)l->cols->len
                     ? ((GtkColumnViewColumn *)l->cols->pdata[i])->w
                     : 0;
        tg_allocate(c, x, y, cw, ih);
        x += cw;
      } else
        tg_allocate(c, x, y, iw, ih);
    }
    return;
  }
  View *l = w->p;
  if (w->kind == K_GRIDVIEW) {
    l->ncols = CLAMP(width / MAX(1, l->natw), 1, MAX(1, l->maxcols));
    l->colw = width / l->ncols;
  } else if (l->cols)
    columns(w, width - 8);
  place(w);
  if (l->haswant) {
    l->haswant = FALSE;
    gtk_list_view_scroll_to(w, l->want, (GtkListScrollFlags)l->wantflags, NULL);
  }
}

static int head_y(GtkWidget *w) {
  return w->parent && w->parent->kind == K_SCROLLED
             ? (int)((Scrolled *)w->parent->p)->v->value
             : 0;
}
gboolean ls_header_hit(GtkWidget *w, double y) {
  int t = head_y(w);
  return y >= t && y < t + ((View *)w->p)->hh;
}

void ls_paint(GtkWidget *w, cairo_t *cr) {
  View *l = w->p;
  Win *n = tg_win(w);
  for (GtkWidget *r = w->first; r; r = r->next) {
    tg_paint(r, cr);
    if (n && n->focus == w && n->focus_visible &&
        ((RowV *)r->p)->pos == l->cur && r->shown) {
      cairo_set_source_rgba(cr, .1, .8, .75, .8);
      cairo_set_line_width(cr, 1);
      cairo_rectangle(cr, r->x + .5, r->y + .5, r->w - 1, r->h - 1);
      cairo_stroke(cr);
    }
  }
  if (!l->cols)
    return;
  Style s = tg_style_sub(w, "header", 0);
  int y = head_y(w), x = 0;
  cairo_rectangle(cr, 0, y, w->w, l->hh);
  tg_rgba(cr, &s.bg, 1);
  cairo_fill(cr);
  PangoLayout *p = pango_layout_new(tg_pango);
  tg_font(p, &s);
  pango_layout_set_ellipsize(p, PANGO_ELLIPSIZE_END);
  for (guint i = 0; i < l->cols->len; i++) {
    const GtkColumnViewColumn *c = l->cols->pdata[i];
    int tw, th;
    pango_layout_set_text(p, c->title ? c->title : "", -1);
    pango_layout_set_width(p, MAX(1, c->w - 12) * PANGO_SCALE);
    pango_layout_get_pixel_size(p, &tw, &th);
    tg_rgba(cr, &s.color, (int)i == l->over ? 1.4 : 1);
    cairo_move_to(cr, x + 6, y + (l->hh - th) / 2);
    pango_cairo_show_layout(cr, p);
    if (l->sorter->col == c) {
      double ax = x + 6 + tw + 4,
             ay = y + l->hh / 2.0 + (l->sorter->desc ? -2 : 2),
             d = l->sorter->desc ? 4 : -4;
      cairo_set_line_width(cr, 1.5);
      cairo_move_to(cr, ax, ay);
      cairo_line_to(cr, ax + 4, ay + d);
      cairo_line_to(cr, ax + 8, ay);
      cairo_stroke(cr);
    }
    x += c->w;
    cairo_set_source_rgba(cr, .055, .06, .08, 1);
    cairo_rectangle(cr, x - 1, y, 1, l->seps ? w->h : l->hh);
    cairo_fill(cr);
  }
  cairo_rectangle(cr, 0, y + l->hh - 1, w->w, 1);
  cairo_fill(cr);
  g_object_unref(p);
}

static void activate(GtkWidget *w, guint pos) {
  if (pos < count(w->p))
    g_signal_emit_by_name(w, "activate", pos);
}

void gtk_list_view_scroll_to(GtkListView *w, guint pos, GtkListScrollFlags f,
                             GtkScrollInfo *i) {
  View *l = w->p;
  (void)i;
  guint n = count(l);
  if (pos >= n && n)
    return;
  if (f & GTK_LIST_SCROLL_FOCUS)
    l->cur = l->anchor = pos;
  if (f & GTK_LIST_SCROLL_SELECT && n)
    gtk_selection_model_select_item(l->sel, pos, TRUE);
  Win *win = tg_win(w);
  if (!win || win->need_layout || !w->h || !l->rowh) {
    l->haswant = TRUE;
    l->want = pos;
    l->wantflags = (int)f & GTK_LIST_SCROLL_FOCUS;
    tg_layout(w);
    return;
  }
  int row = (int)(pos / (guint)MAX(1, l->ncols)) * l->rowh;
  tg_scroll_to(w, 0, row, 1, l->hh + l->rowh);
  tg_draw(w);
}

static void go(GtkWidget *w, guint pos, guint mods) {
  View *l = w->p;
  if (mods & GDK_SHIFT_MASK && M(l->sel)->kind == M_MULTI)
    sel_range(l->sel, l->anchor, pos, TRUE, !(mods & GDK_CONTROL_MASK));
  else {
    l->anchor = pos;
    if (!(mods & GDK_CONTROL_MASK))
      gtk_selection_model_select_item(l->sel, pos, TRUE);
  }
  l->cur = pos;
  guint keep = l->anchor;
  gtk_list_view_scroll_to(w, pos, GTK_LIST_SCROLL_FOCUS, NULL);
  l->anchor = keep;
}

static int col_edge(View *l, double x, int *left) {
  int e = 0;
  for (guint i = 0; i < l->cols->len; i++) {
    const GtkColumnViewColumn *c = l->cols->pdata[i];
    if (left)
      *left = e;
    e += c->w;
    if (c->resizable && fabs(x - e) < 5)
      return (int)i;
  }
  return -1;
}

gboolean ls_press(GtkWidget *w, double x, double y, int button, int n,
                  guint mods) {
  GtkWidget *vw = view_of(w);
  if (!vw || w->kind == K_CELL)
    return FALSE;
  View *l = vw->p;
  if (w->kind == K_ROW) {
    guint pos = ((RowV *)w->p)->pos;
    if (button == 0 || pos == GTK_INVALID_LIST_POSITION)
      return FALSE;
    if (button == -1) {
      if (g_object_get_data(G_OBJECT(vw), "tg-single")) {
        if (n)
          activate(vw, pos);
      } else if (l->late && pos == l->lateidx && n)
        gtk_selection_model_select_item(l->sel, pos, TRUE);
      l->late = FALSE;
      return TRUE;
    }
    if (button != 1)
      return FALSE;
    if (((RowV *)w->p)->it[0]->nosel)
      return TRUE;
    l->late = FALSE;
    if (n == 2) {
      activate(vw, pos);
      return FALSE;
    }
    if (M(l->sel)->kind == M_MULTI && mods & GDK_CONTROL_MASK) {
      if (gtk_selection_model_is_selected(l->sel, pos))
        gtk_selection_model_unselect_item(l->sel, pos);
      else
        gtk_selection_model_select_item(l->sel, pos, FALSE);
      l->cur = l->anchor = pos;
    } else if (M(l->sel)->kind == M_MULTI && mods & GDK_SHIFT_MASK) {
      sel_range(l->sel, l->anchor, pos, TRUE, TRUE);
      l->cur = pos;
    } else {
      if (M(l->sel)->kind == M_MULTI &&
          gtk_selection_model_is_selected(l->sel, pos)) {
        l->late = TRUE;
        l->lateidx = pos;
      } else
        gtk_selection_model_select_item(l->sel, pos, TRUE);
      l->cur = l->anchor = pos;
    }
    tg_draw(vw);
    return TRUE;
  }
  if (button == 0) {
    if (!l->cols)
      return FALSE;
    if (l->drag >= 0) {
      GtkColumnViewColumn *c = l->cols->pdata[l->drag];
      c->fixed = MAX(32, (int)x - l->dragx);
      tg_layout(vw);
      tg_draw(vw);
    } else
      wl_cursor(ls_header_hit(vw, y) && col_edge(l, x, NULL) >= 0 ? "col-resize"
                                                                  : "default");
    return TRUE;
  }
  if (button == -1) {
    l->drag = -1;
    return TRUE;
  }
  if (button != 1)
    return FALSE;
  if (l->cols && ls_header_hit(vw, y)) {
    int left = 0;
    l->drag = col_edge(l, x, &left);
    if (l->drag >= 0) {
      l->dragx = left;
      return TRUE;
    }
    int e = 0;
    for (guint i = 0; i < l->cols->len; i++) {
      GtkColumnViewColumn *c = l->cols->pdata[i];
      e += c->w;
      if (x < e) {
        if (c->sorter)
          gtk_column_view_sort_by_column(vw, c,
                                         l->sorter->col == c && !l->sorter->desc
                                             ? GTK_SORT_DESCENDING
                                             : GTK_SORT_ASCENDING);
        break;
      }
    }
    return TRUE;
  }
  if (M(l->sel)->kind == M_MULTI &&
      !(mods & (GDK_CONTROL_MASK | GDK_SHIFT_MASK)))
    gtk_selection_model_unselect_all(l->sel);
  return TRUE;
}

gboolean ls_key(GtkWidget *w, guint key, guint mods, const char *utf8) {
  View *l = w->p;
  (void)utf8;
  if (w->kind > K_COLUMNVIEW || !l->sel)
    return FALSE;
  guint n = count(l), c = MIN(l->cur, n ? n - 1 : 0),
        k = (guint)MAX(1, l->ncols),
        all = mods & (GDK_ALT_MASK | GDK_SUPER_MASK);
  if (!n || all)
    return FALSE;
  guint page =
      (guint)MAX(1, ((w->parent && w->parent->kind == K_SCROLLED ? w->parent->h
                                                                 : w->h) -
                     l->hh) /
                            MAX(1, l->rowh) -
                        1) *
      k;
  gboolean fresh = M(l->sel)->kind == M_SINGLE
                       ? M(l->sel)->sel == GTK_INVALID_LIST_POSITION
                       : FALSE;
  switch (key) {
  case XKB_KEY_Up:
  case XKB_KEY_KP_Up:
    if (c < k)
      return FALSE;
    c -= k;
    break;
  case XKB_KEY_Down:
  case XKB_KEY_KP_Down:
    if (fresh)
      c = 0;
    else if (c + k < n)
      c += k;
    else if (c / k < (n - 1) / k)
      c = n - 1;
    else
      return FALSE;
    break;
  case XKB_KEY_Left:
    if (w->kind != K_GRIDVIEW || !c)
      return FALSE;
    c--;
    break;
  case XKB_KEY_Right:
    if (w->kind != K_GRIDVIEW || c + 1 >= n)
      return FALSE;
    c++;
    break;
  case XKB_KEY_Home:
  case XKB_KEY_KP_Home:
    c = 0;
    break;
  case XKB_KEY_End:
  case XKB_KEY_KP_End:
    c = n - 1;
    break;
  case XKB_KEY_Page_Up:
    c = c > page ? c - page : 0;
    break;
  case XKB_KEY_Page_Down:
    c = MIN(n - 1, c + page);
    break;
  case XKB_KEY_Return:
  case XKB_KEY_KP_Enter:
    if (mods & GDK_CONTROL_MASK)
      return FALSE;
    activate(w, c);
    return TRUE;
  case XKB_KEY_space:
    if (mods & GDK_CONTROL_MASK && gtk_selection_model_is_selected(l->sel, c))
      gtk_selection_model_unselect_item(l->sel, c);
    else
      gtk_selection_model_select_item(l->sel, c, !(mods & GDK_CONTROL_MASK));
    return TRUE;
  case XKB_KEY_a:
  case XKB_KEY_A:
    if (!(mods & GDK_CONTROL_MASK) || M(l->sel)->kind != M_MULTI)
      return FALSE;
    gtk_selection_model_select_all(l->sel);
    return TRUE;
  default:
    return FALSE;
  }
  Win *win = tg_win(w);
  if (win)
    win->focus_visible = TRUE;
  go(w, c, mods);
  return TRUE;
}

void ls_focus(GtkWidget *w, gboolean in) {
  (void)in;
  if (w->kind >= K_LISTVIEW)
    tg_draw(w);
}

void ls_free(GtkWidget *w) {
  if (w->kind == K_CELL)
    return;
  if (w->kind == K_ROW) {
    RowV *v = w->p;
    for (int i = 0; i < v->n; i++) {
      v->it[i]->child = NULL;
      v->it[i]->bound = FALSE;
      g_object_unref(v->it[i]);
    }
    g_free(v->it);
    return;
  }
  View *l = w->p;
  if (l->sel) {
    g_signal_handler_disconnect(l->sel, l->h1);
    g_signal_handler_disconnect(l->sel, l->h2);
    g_object_unref(l->sel);
  }
  g_clear_object(&l->f);
  if (l->cols)
    for (guint i = 0; i < l->cols->len; i++)
      ((GtkColumnViewColumn *)l->cols->pdata[i])->view = NULL;
  g_clear_pointer(&l->cols, g_ptr_array_unref);
  if (l->sorter)
    l->sorter->col = NULL;
  g_clear_object(&l->sorter);
}

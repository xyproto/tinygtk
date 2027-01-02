#include "internal.h"
#include <gobject/gvaluecollector.h>
#include <jpeglib.h>
#include <setjmp.h>
#include <stdio.h>

char *tg_filter_arg(GtkFileFilter *f);

#define PARENT_FIN(o)                                                          \
  ((GObjectClass *)g_type_class_peek(G_TYPE_OBJECT))->finalize(o)
static void fin_class(gpointer c, gpointer d) {
  if (d)
    G_OBJECT_CLASS(c)->finalize = (void (*)(GObject *))d;
}
static GType reg(const char *n, gsize size, void (*fin)(GObject *)) {
  return g_type_register_static(G_TYPE_OBJECT, n,
                                &(GTypeInfo){.class_size = sizeof(GObjectClass),
                                             .instance_size = (guint16)size,
                                             .class_init = fin_class,
                                             .class_data = (void *)fin},
                                0);
}

GQuark gtk_dialog_error_quark(void) {
  return g_quark_from_static_string("gtk-dialog-error-quark");
}

static void tex_fin(GObject *o) {
  g_clear_pointer(&((GdkTexture *)o)->cs, cairo_surface_destroy);
  PARENT_FIN(o);
}
GType gdk_texture_get_type(void) {
  static GType t;
  if (!t)
    t = reg("GdkTexture", sizeof(GdkTexture), tex_fin);
  return t;
}
static GdkTexture *tex(cairo_surface_t *cs) {
  GdkTexture *x = g_object_new(GDK_TYPE_TEXTURE, NULL);
  x->cs = cs;
  x->w = cairo_image_surface_get_width(cs);
  x->h = cairo_image_surface_get_height(cs);
  return x;
}

typedef struct {
  const guchar *p;
  gsize n;
} Bytes;
static cairo_status_t feed(void *d, unsigned char *out, unsigned int n) {
  Bytes *b = d;
  if (b->n < n)
    return CAIRO_STATUS_READ_ERROR;
  memcpy(out, b->p, n);
  b->p += n;
  b->n -= n;
  return CAIRO_STATUS_SUCCESS;
}

typedef struct {
  struct jpeg_error_mgr m;
  jmp_buf j;
} JErr;
static void jfail(j_common_ptr c) { longjmp(((JErr *)c->err)->j, 1); }
static void jquiet(j_common_ptr c, int l) { (void)c, (void)l; }
static cairo_surface_t *jpeg(const guchar *p, gsize n) {
  struct jpeg_decompress_struct c;
  JErr e;
  cairo_surface_t *volatile s = NULL;
  guchar *volatile row = NULL;
  c.err = jpeg_std_error(&e.m);
  e.m.error_exit = jfail;
  e.m.emit_message = jquiet;
  if (setjmp(e.j)) {
    jpeg_destroy_decompress(&c);
    if (s)
      cairo_surface_destroy(s);
    g_free(row);
    return NULL;
  }
  jpeg_create_decompress(&c);
  jpeg_mem_src(&c, p, (unsigned long)n);
  jpeg_read_header(&c, TRUE);
  c.out_color_space = JCS_RGB;
  jpeg_start_decompress(&c);
  if (c.output_width > 16384 || c.output_height > 16384)
    longjmp(e.j, 1);
  s = cairo_image_surface_create(CAIRO_FORMAT_RGB24, (int)c.output_width,
                                 (int)c.output_height);
  row = g_malloc(c.output_width * 3);
  guchar *px = cairo_image_surface_get_data(s);
  int st = cairo_image_surface_get_stride(s);
  while (c.output_scanline < c.output_height) {
    guint32 *o = (guint32 *)(void *)(px + (gsize)c.output_scanline * (gsize)st);
    guchar *r = row;
    jpeg_read_scanlines(&c, &r, 1);
    for (guint i = 0; i < c.output_width; i++)
      o[i] = 0xff000000u | (guint32)r[i * 3] << 16 |
             (guint32)r[i * 3 + 1] << 8 | r[i * 3 + 2];
  }
  cairo_surface_mark_dirty(s);
  jpeg_finish_decompress(&c);
  jpeg_destroy_decompress(&c);
  g_free(row);
  return s;
}

static GdkTexture *decode(const guchar *p, gsize n, GError **e) {
  cairo_surface_t *s = NULL;
  if (n > 8 && !memcmp(p, "\211PNG", 4)) {
    Bytes b = {p, n};
    s = cairo_image_surface_create_from_png_stream(feed, &b);
    if (cairo_surface_status(s)) {
      cairo_surface_destroy(s);
      s = NULL;
    }
  } else if (n > 3 && p[0] == 0xff && p[1] == 0xd8)
    s = jpeg(p, n);
  if (!s)
    g_set_error(e, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
                "This picture could not be read");
  return s ? tex(s) : NULL;
}

GdkTexture *gdk_texture_new_from_bytes(GBytes *b, GError **e) {
  gsize n;
  const guchar *p = g_bytes_get_data(b, &n);
  return decode(p, n, e);
}
GdkTexture *gdk_texture_new_from_file(GFile *f, GError **e) {
  char *d;
  gsize n;
  if (!g_file_load_contents(f, NULL, &d, &n, NULL, e))
    return NULL;
  GdkTexture *t = decode((guchar *)d, n, e);
  g_free(d);
  return t;
}
GdkTexture *gdk_texture_new_from_filename(const char *p, GError **e) {
  GFile *f = g_file_new_for_path(p);
  GdkTexture *t = gdk_texture_new_from_file(f, e);
  g_object_unref(f);
  return t;
}
GdkTexture *gdk_memory_texture_new(int w, int h, GdkMemoryFormat f, GBytes *b,
                                   gsize stride) {
  cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
  const guchar *in = g_bytes_get_data(b, NULL);
  guchar *out = cairo_image_surface_get_data(s);
  int st = cairo_image_surface_get_stride(s);
  for (int y = 0; y < h; y++) {
    const guchar *i = in + (gsize)y * stride;
    guint32 *o = (guint32 *)(void *)(out + (gsize)y * (gsize)st);
    if (f == GDK_MEMORY_B8G8R8A8_PREMULTIPLIED)
      memcpy(o, i, (gsize)w * 4);
    else
      for (int x = 0; x < w; x++, i += 4) {
        guint a = i[3], k = f == GDK_MEMORY_R8G8B8A8 ? a : 255;
        o[x] = a << 24 | (i[0] * k / 255) << 16 | (i[1] * k / 255) << 8 |
               i[2] * k / 255;
      }
  }
  cairo_surface_mark_dirty(s);
  return tex(s);
}
int gdk_texture_get_width(GdkTexture *t) { return t->w; }
int gdk_texture_get_height(GdkTexture *t) { return t->h; }
void gdk_texture_download(GdkTexture *t, guchar *d, gsize stride) {
  cairo_surface_t *s = cairo_image_surface_create_for_data(
      d, CAIRO_FORMAT_ARGB32, t->w, t->h, (int)stride);
  cairo_t *cr = cairo_create(s);
  cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE);
  cairo_set_source_surface(cr, t->cs, 0, 0);
  cairo_paint(cr);
  cairo_destroy(cr);
  cairo_surface_flush(s);
  cairo_surface_destroy(s);
}
gboolean gdk_texture_save_to_png(GdkTexture *t, const char *p) {
  return cairo_surface_write_to_png(t->cs, p) == CAIRO_STATUS_SUCCESS;
}

static GdkFileList *fl_copy(GdkFileList *l) {
  GdkFileList *n = g_new(GdkFileList, 1);
  n->l = g_slist_copy_deep(l->l, (GCopyFunc)(void *)g_object_ref, NULL);
  return n;
}
static void fl_free(GdkFileList *l) {
  g_slist_free_full(l->l, g_object_unref);
  g_free(l);
}
G_DEFINE_BOXED_TYPE(GdkFileList, gdk_file_list, fl_copy, fl_free)
GdkFileList *gdk_file_list_new_from_list(GSList *f) {
  return fl_copy(&(GdkFileList){f});
}
GSList *gdk_file_list_get_files(GdkFileList *l) { return g_slist_copy(l->l); }

GdkContentProvider *gdk_content_provider_new_typed(GType type, ...) {
  static GType t;
  if (!t)
    t = reg("GdkContentProvider", sizeof(GdkContentProvider), NULL);
  GdkContentProvider *p = g_object_new(t, NULL);
  va_list ap;
  char *err = NULL;
  va_start(ap, type);
  G_VALUE_COLLECT_INIT(&p->v, type, ap, 0, &err);
  va_end(ap);
  g_free(err);
  return p;
}

struct _GdkClipboard {
  GObject base;
};
struct _GdkDisplay {
  GObject base;
};
struct _GdkMonitor {
  GObject base;
};
struct _GtkIconTheme {
  GObject base;
};
struct _GtkCssProvider {
  GObject base;
  char *css;
  gboolean added;
};
static gpointer single(const char *n, gsize size, gpointer *slot) {
  if (!*slot)
    *slot = g_object_new(reg(n, size, NULL), NULL);
  return *slot;
}
static gpointer the_clip, the_disp, the_icons;
GdkDisplay *gdk_display_get_default(void) {
  return wl_up() ? single("GdkDisplay", sizeof(GdkDisplay), &the_disp) : NULL;
}
GdkDisplay *gtk_widget_get_display(GtkWidget *w) {
  (void)w;
  return gdk_display_get_default();
}
GdkClipboard *gtk_widget_get_clipboard(GtkWidget *w) {
  (void)w;
  return single("GdkClipboard", sizeof(GdkClipboard), &the_clip);
}
GdkClipboard *gdk_display_get_clipboard(GdkDisplay *d) {
  (void)d;
  return gtk_widget_get_clipboard(NULL);
}
GdkClipboard *gdk_display_get_primary_clipboard(GdkDisplay *d) {
  return gdk_display_get_clipboard(d);
}
GListModel *gdk_display_get_monitors(GdkDisplay *d) {
  static GListStore *s;
  (void)d;
  if (!s) {
    GType t = reg("GdkMonitor", sizeof(GdkMonitor), NULL);
    s = g_list_store_new(t);
    GObject *m = g_object_new(t, NULL);
    g_list_store_append(s, m);
    g_object_unref(m);
  }
  return G_LIST_MODEL(s);
}
void gdk_monitor_get_geometry(GdkMonitor *m, GdkRectangle *r) {
  (void)m;
  *r = (GdkRectangle){0, 0, 1024, 768};
  wl_area(&r->width, &r->height);
}
GAppLaunchContext *gdk_display_get_app_launch_context(GdkDisplay *d) {
  (void)d;
  return g_app_launch_context_new();
}
guint32 gdk_keyval_to_unicode(guint k) {
  extern uint32_t xkb_keysym_to_utf32(uint32_t);
  return xkb_keysym_to_utf32(k);
}

void gdk_clipboard_set_text(GdkClipboard *c, const char *t) {
  (void)c;
  wl_clip_set(g_strdup(t), NULL);
}
void gdk_clipboard_set(GdkClipboard *c, GType type, ...) {
  va_list ap;
  (void)c;
  va_start(ap, type);
  if (type == GDK_TYPE_FILE_LIST) {
    GdkFileList *l = va_arg(ap, GdkFileList *);
    wl_clip_set(NULL,
                g_slist_copy_deep(l->l, (GCopyFunc)(void *)g_object_ref, NULL));
  } else if (type == G_TYPE_STRING)
    wl_clip_set(g_strdup(va_arg(ap, const char *)), NULL);
  else if (type == G_TYPE_FILE)
    wl_clip_set(NULL, g_slist_prepend(NULL, g_object_ref(va_arg(ap, GFile *))));
  va_end(ap);
}
static void value_free(gpointer v) {
  g_value_unset(v);
  g_free(v);
}
static void clip_got(char *t, gpointer d) {
  GTask *task = d;
  GValue *v = g_new0(GValue, 1);
  if (GPOINTER_TO_SIZE(g_task_get_task_data(task)) == GDK_TYPE_FILE_LIST) {
    GSList *l = NULL;
    char **u = g_uri_list_extract_uris(t ? t : "");
    for (char **i = u; *i; i++)
      l = g_slist_append(l, g_file_new_for_uri(*i));
    g_strfreev(u);
    g_value_init(v, GDK_TYPE_FILE_LIST);
    g_value_take_boxed(v, gdk_file_list_new_from_list(l));
    g_slist_free_full(l, g_object_unref);
  } else {
    g_value_init(v, G_TYPE_STRING);
    g_value_set_string(v, t);
  }
  g_object_set_data_full(G_OBJECT(task), "v", v, value_free);
  g_task_return_pointer(task, v, NULL);
  g_object_unref(task);
}
void gdk_clipboard_read_value_async(GdkClipboard *c, GType type, int prio,
                                    GCancellable *cancel,
                                    GAsyncReadyCallback cb, gpointer d) {
  GTask *t = g_task_new(c, cancel, cb, d);
  (void)prio;
  g_task_set_task_data(t, GSIZE_TO_POINTER(type), NULL);
  if (!wl_clip_get(type == GDK_TYPE_FILE_LIST, clip_got, t)) {
    g_task_return_new_error(t, G_IO_ERROR, G_IO_ERROR_NOT_FOUND,
                            "The clipboard is empty");
    g_object_unref(t);
  }
}
const GValue *gdk_clipboard_read_value_finish(GdkClipboard *c, GAsyncResult *r,
                                              GError **e) {
  (void)c;
  return g_task_propagate_pointer(G_TASK(r), e);
}

static void css_fin(GObject *o) {
  g_free(((GtkCssProvider *)o)->css);
  PARENT_FIN(o);
}
GtkCssProvider *gtk_css_provider_new(void) {
  static GType t;
  if (!t) {
    t = reg("GtkCssProvider", sizeof(GtkCssProvider), css_fin);
    g_signal_new("parsing-error", t, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
                 G_TYPE_NONE, 2, G_TYPE_POINTER, G_TYPE_ERROR);
  }
  return g_object_new(t, NULL);
}
void gtk_css_provider_load_from_string(GtkCssProvider *p, const char *css) {
  g_free(p->css);
  p->css = g_strdup(css);
  if (p->added) {
    tg_css_drop(p);
    tg_css_add(p->css, p);
  }
}
char *gtk_css_section_to_string(const GtkCssSection *s) {
  (void)s;
  return g_strdup("");
}
void gtk_style_context_add_provider_for_display(GdkDisplay *d,
                                                GtkStyleProvider *p,
                                                guint prio) {
  (void)d, (void)prio;
  p->added = TRUE;
  tg_css_add(p->css ? p->css : "", p);
}
GtkIconTheme *gtk_icon_theme_get_for_display(GdkDisplay *d) {
  (void)d;
  return single("GtkIconTheme", sizeof(GtkIconTheme), &the_icons);
}
gboolean gtk_icon_theme_has_icon(GtkIconTheme *t, const char *n) {
  (void)t;
  return tg_icon_exists(n);
}

struct _GtkAlertDialog {
  GObject base;
  char *msg, *detail, **buttons;
  int cancel, def;
};
static void al_fin(GObject *o) {
  GtkAlertDialog *d = (GtkAlertDialog *)o;
  g_free(d->msg);
  g_free(d->detail);
  g_strfreev(d->buttons);
  PARENT_FIN(o);
}
GtkAlertDialog *gtk_alert_dialog_new(const char *fmt, ...) {
  static GType t;
  if (!t)
    t = reg("GtkAlertDialog", sizeof(GtkAlertDialog), al_fin);
  GtkAlertDialog *d = g_object_new(t, NULL);
  va_list ap;
  va_start(ap, fmt);
  d->msg = g_strdup_vprintf(fmt, ap);
  va_end(ap);
  d->cancel = d->def = -1;
  return d;
}
void gtk_alert_dialog_set_buttons(GtkAlertDialog *d, const char *const *l) {
  g_strfreev(d->buttons);
  d->buttons = g_strdupv((char **)l);
}
void gtk_alert_dialog_set_cancel_button(GtkAlertDialog *d, int b) {
  d->cancel = b;
}
void gtk_alert_dialog_set_default_button(GtkAlertDialog *d, int b) {
  d->def = b;
}
void gtk_alert_dialog_set_detail(GtkAlertDialog *d, const char *t) {
  g_free(d->detail);
  d->detail = g_strdup(t);
}

static void al_finish(GtkWidget *w, int n) {
  GTask *t = g_object_steal_data(G_OBJECT(w), "tg-task");
  if (!t)
    return;
  gtk_window_destroy(w);
  if (n < 0)
    g_task_return_new_error(t, GTK_DIALOG_ERROR, GTK_DIALOG_ERROR_DISMISSED,
                            "Dismissed");
  else
    g_task_return_int(t, n);
  g_object_unref(t);
}
static void al_click(GtkWidget *b, GtkWidget *w) {
  al_finish(w, GPOINTER_TO_INT(g_object_get_data(G_OBJECT(b), "n")));
}
static gboolean al_close(GtkWidget *w, gpointer d) {
  al_finish(w, GPOINTER_TO_INT(d));
  return TRUE;
}
static gboolean al_key(GtkEventController *c, guint key, guint code, guint mods,
                       GtkWidget *w) {
  (void)c, (void)code, (void)mods;
  if (key != GDK_KEY_Escape)
    return FALSE;
  gtk_window_close(w);
  return TRUE;
}

void gtk_alert_dialog_choose(GtkAlertDialog *d, GtkWindow *parent,
                             GCancellable *c, GAsyncReadyCallback cb,
                             gpointer data) {
  static const char *const ok[] = {"_Close", NULL};
  const char *const *names =
      d->buttons && *d->buttons ? (const char *const *)d->buttons : ok;
  GtkWidget *w = gtk_window_new(),
            *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10),
            *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6), *def = NULL;
  int m = tg_small ? 6 : 16, n = 0;
  gtk_window_set_title(w, " ");
  gtk_window_set_modal(w, TRUE);
  gtk_window_set_resizable(w, FALSE);
  gtk_window_set_transient_for(w, parent);
  box->mt = box->mb = box->ms = box->me = m;
  for (int i = 0; i < 2; i++) {
    const char *t = i ? d->detail : d->msg;
    if (!t || !*t)
      continue;
    GtkWidget *l = gtk_label_new(t);
    gtk_label_set_wrap(l, TRUE);
    gtk_label_set_wrap_mode(l, PANGO_WRAP_WORD_CHAR);
    gtk_label_set_max_width_chars(l, 50);
    gtk_label_set_xalign(l, 0);
    if (!i && d->detail)
      gtk_widget_add_css_class(l, "title-4");
    gtk_box_append(box, l);
  }
  row->halign = GTK_ALIGN_END;
  row->mt = 6;
  for (; names[n]; n++) {
    GtkWidget *b = gtk_button_new_with_mnemonic(names[n]);
    g_object_set_data(G_OBJECT(b), "n", GINT_TO_POINTER(n));
    g_signal_connect(b, "clicked", G_CALLBACK(al_click), w);
    gtk_box_append(row, b);
    if (n == d->def) {
      gtk_widget_add_css_class(b, "suggested-action");
      def = b;
    }
  }
  int cancel = d->cancel >= 0 ? d->cancel : names == ok || n == 1 ? 0 : -1;
  gtk_box_append(box, row);
  gtk_window_set_child(w, box);
  g_object_set_data(G_OBJECT(w), "tg-task", g_task_new(d, c, cb, data));
  g_signal_connect(w, "close-request", G_CALLBACK(al_close),
                   GINT_TO_POINTER(cancel));
  GtkEventController *k = gtk_event_controller_key_new();
  g_signal_connect(k, "key-pressed", G_CALLBACK(al_key), w);
  gtk_widget_add_controller(w, k);
  if (def || n == 1) {
    gtk_window_set_default_widget(w, def ? def : row->first);
    tg_focus(w->win, def ? def : row->first, FALSE);
  }
  gtk_window_present(w);
}
int gtk_alert_dialog_choose_finish(GtkAlertDialog *d, GAsyncResult *r,
                                   GError **e) {
  GError *x = NULL;
  gssize n = g_task_propagate_int(G_TASK(r), &x);
  if (x) {
    g_propagate_error(e, x);
    return d->cancel;
  }
  return (int)n;
}
void gtk_alert_dialog_show(GtkAlertDialog *d, GtkWindow *p) {
  gtk_alert_dialog_choose(d, p, NULL, NULL, NULL);
}

struct _GtkFileDialog {
  GObject base;
  char *title, *accept, *name;
  GFile *folder;
  GListModel *filters;
  GtkFileFilter *def;
};
static void fd_fin(GObject *o) {
  GtkFileDialog *d = (GtkFileDialog *)o;
  g_free(d->title);
  g_free(d->accept);
  g_free(d->name);
  g_clear_object(&d->folder);
  g_clear_object(&d->filters);
  g_clear_object(&d->def);
  PARENT_FIN(o);
}
GtkFileDialog *gtk_file_dialog_new(void) {
  static GType t;
  if (!t)
    t = reg("GtkFileDialog", sizeof(GtkFileDialog), fd_fin);
  return g_object_new(t, NULL);
}
void gtk_file_dialog_set_title(GtkFileDialog *d, const char *t) {
  g_free(d->title);
  d->title = g_strdup(t);
}
void gtk_file_dialog_set_accept_label(GtkFileDialog *d, const char *t) {
  g_free(d->accept);
  d->accept = g_strdup(t);
}
void gtk_file_dialog_set_initial_folder(GtkFileDialog *d, GFile *f) {
  g_set_object(&d->folder, f);
}
void gtk_file_dialog_set_initial_name(GtkFileDialog *d, const char *n) {
  g_free(d->name);
  d->name = g_strdup(n);
}
void gtk_file_dialog_set_initial_file(GtkFileDialog *d, GFile *f) {
  GFile *dir = f ? g_file_get_parent(f) : NULL;
  char *name = f ? g_file_get_basename(f) : NULL;
  g_set_object(&d->folder, dir);
  gtk_file_dialog_set_initial_name(d, name);
  g_clear_object(&dir);
  g_free(name);
}
void gtk_file_dialog_set_filters(GtkFileDialog *d, GListModel *m) {
  g_set_object(&d->filters, m);
}
void gtk_file_dialog_set_default_filter(GtkFileDialog *d, GtkFileFilter *f) {
  g_set_object(&d->def, f);
}

static void fd_done(GObject *p, GAsyncResult *r, gpointer d) {
  GTask *t = d;
  char *out = NULL;
  GtkWidget *w = g_object_get_data(G_OBJECT(t), "win");
  gboolean ok = g_subprocess_communicate_utf8_finish(G_SUBPROCESS(p), r, &out,
                                                     NULL, NULL);
  if (w)
    w->win->modal = FALSE;
  if (ok && out)
    g_strchomp(out);
  if (ok && out && *out && g_subprocess_get_if_exited(G_SUBPROCESS(p)) &&
      !g_subprocess_get_exit_status(G_SUBPROCESS(p)))
    g_task_return_pointer(t, g_file_new_for_path(out), g_object_unref);
  else
    g_task_return_new_error(t, GTK_DIALOG_ERROR, GTK_DIALOG_ERROR_DISMISSED,
                            "Dismissed");
  g_free(out);
  g_object_unref(t);
}
static void fd_run(GtkFileDialog *d, const char *mode, GCancellable *c,
                   GAsyncReadyCallback cb, gpointer data) {
  GPtrArray *a = g_ptr_array_new_with_free_func(g_free);
  GTask *t = g_task_new(d, c, cb, data);
  GError *e = NULL;
  g_ptr_array_add(a, g_strdup("tinyhat-files"));
  g_ptr_array_add(a, g_strdup("--file-selection"));
  if (mode)
    g_ptr_array_add(a, g_strdup(mode));
  if (mode && !strcmp(mode, "--save"))
    g_ptr_array_add(a, g_strdup("--confirm-overwrite"));
  if (d->title)
    g_ptr_array_add(a, g_strdup_printf("--title=%s", d->title));
  char *dir = d->folder ? g_file_get_path(d->folder) : NULL;
  if (dir || d->name)
    g_ptr_array_add(a, g_strdup_printf("--filename=%s%s%s", dir ? dir : "",
                                       dir ? "/" : "", d->name ? d->name : ""));
  g_free(dir);
  if (d->def)
    g_ptr_array_add(a, tg_filter_arg(d->def));
  for (guint i = 0; d->filters && i < g_list_model_get_n_items(d->filters);
       i++) {
    gpointer f = g_list_model_get_item(d->filters, i);
    if (f != (gpointer)d->def)
      g_ptr_array_add(a, tg_filter_arg(f));
    g_object_unref(f);
  }
  g_ptr_array_add(a, NULL);
  GSubprocess *p = g_subprocess_newv((const char *const *)a->pdata,
                                     G_SUBPROCESS_FLAGS_STDOUT_PIPE, &e);
  g_ptr_array_unref(a);
  if (!p) {
    g_task_return_error(t, e);
    g_object_unref(t);
    return;
  }
  g_subprocess_communicate_utf8_async(p, NULL, c, fd_done, t);
  g_object_unref(p);
}
void gtk_file_dialog_open(GtkFileDialog *d, GtkWindow *p, GCancellable *c,
                          GAsyncReadyCallback cb, gpointer data) {
  (void)p;
  fd_run(d, NULL, c, cb, data);
}
void gtk_file_dialog_save(GtkFileDialog *d, GtkWindow *p, GCancellable *c,
                          GAsyncReadyCallback cb, gpointer data) {
  (void)p;
  fd_run(d, "--save", c, cb, data);
}
void gtk_file_dialog_select_folder(GtkFileDialog *d, GtkWindow *p,
                                   GCancellable *c, GAsyncReadyCallback cb,
                                   gpointer data) {
  (void)p;
  fd_run(d, "--directory", c, cb, data);
}
GFile *gtk_file_dialog_open_finish(GtkFileDialog *d, GAsyncResult *r,
                                   GError **e) {
  (void)d;
  return g_task_propagate_pointer(G_TASK(r), e);
}
GFile *gtk_file_dialog_save_finish(GtkFileDialog *d, GAsyncResult *r,
                                   GError **e) {
  (void)d;
  return g_task_propagate_pointer(G_TASK(r), e);
}
GFile *gtk_file_dialog_select_folder_finish(GtkFileDialog *d, GAsyncResult *r,
                                            GError **e) {
  (void)d;
  return g_task_propagate_pointer(G_TASK(r), e);
}

struct _GtkFileLauncher {
  GObject base;
  GFile *f;
};
static void fl_fin(GObject *o) {
  g_clear_object(&((GtkFileLauncher *)o)->f);
  PARENT_FIN(o);
}
GtkFileLauncher *gtk_file_launcher_new(GFile *f) {
  static GType t;
  if (!t)
    t = reg("GtkFileLauncher", sizeof(GtkFileLauncher), fl_fin);
  GtkFileLauncher *l = g_object_new(t, NULL);
  l->f = f ? g_object_ref(f) : NULL;
  return l;
}
static void launched(GObject *s, GAsyncResult *r, gpointer d) {
  GTask *t = d;
  GError *e = NULL;
  (void)s;
  if (g_app_info_launch_default_for_uri_finish(r, &e))
    g_task_return_boolean(t, TRUE);
  else
    g_task_return_error(t, e);
  g_object_unref(t);
}
void gtk_file_launcher_launch(GtkFileLauncher *l, GtkWindow *p, GCancellable *c,
                              GAsyncReadyCallback cb, gpointer data) {
  (void)p;
  GTask *t = g_task_new(l, c, cb, data);
  char *u = g_file_get_uri(l->f);
  g_app_info_launch_default_for_uri_async(u, NULL, c, launched, t);
  g_free(u);
}
gboolean gtk_file_launcher_launch_finish(GtkFileLauncher *l, GAsyncResult *r,
                                         GError **e) {
  (void)l;
  return g_task_propagate_boolean(G_TASK(r), e);
}

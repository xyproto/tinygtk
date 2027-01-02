#pragma once

#include <cairo.h>
#include <gio/gio.h>
#include <glib-object.h>
#include <glib.h>
#include <math.h>
#include <pango/pangocairo.h>
#include <stdbool.h>

G_BEGIN_DECLS

#define GTK_MAJOR_VERSION 4
#define GTK_MINOR_VERSION 24
#define GTK_MICRO_VERSION 0
#define GTK_CHECK_VERSION(a, b, c) (4 > (a) || (4 == (a) && 24 >= (b)))
#define TINYGTK 1

typedef struct _GtkWidget GtkWidget, GtkWindow, GtkApplicationWindow, GtkBox,
    GtkGrid, GtkLabel, GtkButton, GtkToggleButton, GtkCheckButton,
    GtkMenuButton, GtkSwitch, GtkSpinner, GtkImage, GtkEntry, GtkSearchEntry,
    GtkPasswordEntry, GtkEditable, GtkTextView, GtkStack, GtkStackPage,
    GtkStackSwitcher, GtkScrolledWindow, GtkHeaderBar, GtkDrawingArea,
    GtkProgressBar, GtkScale, GtkRange, GtkPaned, GtkNotebook, GtkPopover,
    GtkPopoverMenu, GtkDropDown, GtkListBox, GtkListBoxRow, GtkFlowBox,
    GtkFlowBoxChild, GtkListView, GtkGridView, GtkColumnView, GtkActionable,
    GtkRoot, GtkNative,
    GtkOverlay, GtkOrientable, GtkScrollable, GtkTreeExpander;
typedef struct _GtkApplication GtkApplication;
typedef struct _GtkEventController GtkEventController, GtkEventControllerKey,
    GtkEventControllerFocus, GtkEventControllerMotion, GtkGesture,
    GtkGestureSingle, GtkGestureClick, GtkDropTarget, GtkDragSource,
    GtkShortcutController, GtkEventControllerScroll, GtkGestureZoom;
typedef struct _GtkShortcut GtkShortcut;
typedef struct _GtkShortcutTrigger GtkShortcutTrigger;
typedef struct _GtkShortcutAction GtkShortcutAction;
typedef struct _GtkAdjustment GtkAdjustment;
typedef struct _GtkTextBuffer GtkTextBuffer;
typedef struct _GtkTextMark GtkTextMark;
typedef struct {
  GtkTextBuffer *buffer;
  int pos;
} GtkTextIter;
typedef struct _GtkCssProvider GtkCssProvider, GtkStyleProvider;
typedef struct _GtkIconTheme GtkIconTheme;
typedef struct _GtkAlertDialog GtkAlertDialog;
typedef struct _GtkFileDialog GtkFileDialog;
typedef struct _GtkFileLauncher GtkFileLauncher;
typedef struct _GtkFilter GtkFilter, GtkFileFilter, GtkCustomFilter;
typedef struct _GtkSorter GtkSorter, GtkCustomSorter, GtkMultiSorter;
typedef struct _GtkStringList GtkStringList;
typedef struct _GtkStringObject GtkStringObject;
typedef struct _GtkFilterListModel GtkFilterListModel;
typedef struct _GtkSortListModel GtkSortListModel;
typedef struct _GtkSliceListModel GtkSliceListModel;
typedef struct _GtkTreeListModel GtkTreeListModel;
typedef struct _GtkTreeListRow GtkTreeListRow;
typedef struct _GtkTooltip GtkTooltip;
typedef struct _GtkCssSection GtkCssSection;
typedef GObject GtkSettings;
typedef GListModel *(*GtkTreeListModelCreateModelFunc)(gpointer item,
                                                       gpointer data);
typedef struct _GtkDirectoryList GtkDirectoryList;
typedef struct _GtkSelectionModel GtkSelectionModel, GtkSingleSelection,
    GtkMultiSelection, GtkNoSelection;
typedef struct _GtkListItemFactory GtkListItemFactory, GtkSignalListItemFactory;
typedef struct _GtkListItem GtkListItem;
typedef struct _GtkColumnViewColumn GtkColumnViewColumn;
typedef struct _GtkBitset GtkBitset;
typedef struct {
  GtkBitset *set;
  guint pos;
} GtkBitsetIter;
typedef struct _GtkExpression GtkExpression;
typedef struct _GtkScrollInfo GtkScrollInfo;

typedef struct _GdkDisplay GdkDisplay;
typedef struct _GdkMonitor GdkMonitor;
typedef struct _GdkSurface GdkSurface, GdkFrameClock;
typedef struct _GdkEvent GdkEvent;
typedef struct _GdkEventSequence GdkEventSequence;
typedef struct _GdkTexture GdkTexture, GdkPaintable;
typedef struct _GdkClipboard GdkClipboard;
typedef struct _GdkContentProvider GdkContentProvider;
typedef struct _GdkFileList GdkFileList;
typedef struct {
  float red, green, blue, alpha;
} GdkRGBA;
typedef struct {
  int x, y, width, height;
} GdkRectangle, GtkAllocation;
typedef struct {
  int width, height;
} GtkRequisition;
typedef struct {
  float x, y;
} graphene_point_t;
typedef struct {
  float width, height;
} graphene_size_t;
typedef struct {
  graphene_point_t origin;
  graphene_size_t size;
} graphene_rect_t;
#define GRAPHENE_POINT_INIT(x_, y_) ((graphene_point_t){(x_), (y_)})

typedef enum {
  GTK_ORIENTATION_HORIZONTAL,
  GTK_ORIENTATION_VERTICAL
} GtkOrientation;
typedef enum {
  GTK_ALIGN_FILL,
  GTK_ALIGN_START,
  GTK_ALIGN_END,
  GTK_ALIGN_CENTER,
  GTK_ALIGN_BASELINE
} GtkAlign;
typedef enum {
  GTK_JUSTIFY_LEFT,
  GTK_JUSTIFY_RIGHT,
  GTK_JUSTIFY_CENTER,
  GTK_JUSTIFY_FILL
} GtkJustification;
typedef enum {
  GTK_POLICY_ALWAYS,
  GTK_POLICY_AUTOMATIC,
  GTK_POLICY_NEVER,
  GTK_POLICY_EXTERNAL
} GtkPolicyType;
typedef enum {
  GTK_SELECTION_NONE,
  GTK_SELECTION_SINGLE,
  GTK_SELECTION_BROWSE,
  GTK_SELECTION_MULTIPLE
} GtkSelectionMode;
typedef enum {
  GTK_POS_LEFT,
  GTK_POS_RIGHT,
  GTK_POS_TOP,
  GTK_POS_BOTTOM
} GtkPositionType;
typedef enum {
  GTK_WRAP_NONE,
  GTK_WRAP_CHAR,
  GTK_WRAP_WORD,
  GTK_WRAP_WORD_CHAR
} GtkWrapMode;
typedef enum {
  GTK_PHASE_NONE,
  GTK_PHASE_CAPTURE,
  GTK_PHASE_BUBBLE,
  GTK_PHASE_TARGET
} GtkPropagationPhase;
typedef enum {
  GTK_EVENT_SEQUENCE_NONE,
  GTK_EVENT_SEQUENCE_CLAIMED,
  GTK_EVENT_SEQUENCE_DENIED
} GtkEventSequenceState;
typedef enum {
  GTK_DIR_TAB_FORWARD,
  GTK_DIR_TAB_BACKWARD,
  GTK_DIR_UP,
  GTK_DIR_DOWN,
  GTK_DIR_LEFT,
  GTK_DIR_RIGHT
} GtkDirectionType;
typedef enum { GTK_SORT_ASCENDING, GTK_SORT_DESCENDING } GtkSortType;
typedef enum {
  GTK_FILTER_CHANGE_DIFFERENT,
  GTK_FILTER_CHANGE_LESS_STRICT,
  GTK_FILTER_CHANGE_MORE_STRICT
} GtkFilterChange;
typedef enum {
  GTK_STRING_FILTER_MATCH_MODE_EXACT,
  GTK_STRING_FILTER_MATCH_MODE_SUBSTRING,
  GTK_STRING_FILTER_MATCH_MODE_PREFIX
} GtkStringFilterMatchMode;
typedef enum {
  GTK_STACK_TRANSITION_TYPE_NONE,
  GTK_STACK_TRANSITION_TYPE_CROSSFADE
} GtkStackTransitionType;
typedef enum {
  GTK_LIST_SCROLL_NONE = 0,
  GTK_LIST_SCROLL_FOCUS = 1,
  GTK_LIST_SCROLL_SELECT = 2
} GtkListScrollFlags;
typedef enum { GTK_PICK_DEFAULT } GtkPickFlags;
typedef enum {
  GTK_INPUT_PURPOSE_FREE_FORM,
  GTK_INPUT_PURPOSE_ALPHA,
  GTK_INPUT_PURPOSE_DIGITS
} GtkInputPurpose;
typedef enum {
  GTK_DIALOG_ERROR_FAILED,
  GTK_DIALOG_ERROR_CANCELLED,
  GTK_DIALOG_ERROR_DISMISSED
} GtkDialogError;
typedef enum {
  GDK_SHIFT_MASK = 1,
  GDK_LOCK_MASK = 2,
  GDK_CONTROL_MASK = 4,
  GDK_ALT_MASK = 8,
  GDK_BUTTON1_MASK = 1 << 8,
  GDK_BUTTON2_MASK = 1 << 9,
  GDK_BUTTON3_MASK = 1 << 10,
  GDK_BUTTON4_MASK = 1 << 11,
  GDK_BUTTON5_MASK = 1 << 12,
  GDK_SUPER_MASK = 1 << 26
} GdkModifierType;
typedef enum {
  GDK_ACTION_NONE = 0,
  GDK_ACTION_COPY = 1,
  GDK_ACTION_MOVE = 2,
  GDK_ACTION_LINK = 4
} GdkDragAction;
typedef enum {
  GDK_MEMORY_B8G8R8A8_PREMULTIPLIED,
  GDK_MEMORY_A8R8G8B8_PREMULTIPLIED,
  GDK_MEMORY_R8G8B8A8,
  GDK_MEMORY_R8G8B8A8_PREMULTIPLIED
} GdkMemoryFormat;
typedef enum {
  GDK_MOTION_NOTIFY = 1,
  GDK_BUTTON_PRESS,
  GDK_BUTTON_RELEASE,
  GDK_KEY_PRESS,
  GDK_SCROLL
} GdkEventType;
typedef enum {
  GDK_SCROLL_UP,
  GDK_SCROLL_DOWN,
  GDK_SCROLL_LEFT,
  GDK_SCROLL_RIGHT,
  GDK_SCROLL_SMOOTH
} GdkScrollDirection;
typedef enum { GDK_SCROLL_UNIT_WHEEL, GDK_SCROLL_UNIT_SURFACE } GdkScrollUnit;
typedef enum {
  GTK_EVENT_CONTROLLER_SCROLL_VERTICAL = 1,
  GTK_EVENT_CONTROLLER_SCROLL_HORIZONTAL = 2,
  GTK_EVENT_CONTROLLER_SCROLL_BOTH_AXES = 3
} GtkEventControllerScrollFlags;
typedef enum { GTK_SCROLL_MINIMUM, GTK_SCROLL_NATURAL } GtkScrollablePolicy;
typedef enum {
  GTK_SCROLL_NONE,
  GTK_SCROLL_JUMP,
  GTK_SCROLL_STEP_BACKWARD,
  GTK_SCROLL_STEP_FORWARD
} GtkScrollType;
typedef enum { GTK_OVERFLOW_VISIBLE, GTK_OVERFLOW_HIDDEN } GtkOverflow;
typedef enum {
  GTK_TEXT_DIR_NONE,
  GTK_TEXT_DIR_LTR,
  GTK_TEXT_DIR_RTL
} GtkTextDirection;

#define GTK_WIDGET_ROOM gint64 room[30]
#ifndef TINYGTK_INTERNAL
struct _GtkWidget {
  GInitiallyUnowned base;
  GTK_WIDGET_ROOM;
};
#endif
typedef struct {
  GInitiallyUnownedClass parent_class;
  void (*measure)(GtkWidget *w, GtkOrientation o, int for_size, int *min,
                  int *nat, int *min_base, int *nat_base);
  void (*size_allocate)(GtkWidget *w, int width, int height, int baseline);
  gboolean (*grab_focus)(GtkWidget *w);
} GtkWidgetClass, GtkBoxClass;

#define GDK_MEMORY_DEFAULT GDK_MEMORY_B8G8R8A8_PREMULTIPLIED

#define GTK_INVALID_LIST_POSITION G_MAXUINT
#define GTK_STYLE_PROVIDER_PRIORITY_APPLICATION 600
#define GTK_STYLE_PROVIDER_PRIORITY_USER 800
#define GTK_DIALOG_ERROR (gtk_dialog_error_quark())
#define GDK_BUTTON_PRIMARY 1
#define GDK_BUTTON_MIDDLE 2
#define GDK_BUTTON_SECONDARY 3
#define GDK_EVENT_PROPAGATE FALSE
#define GDK_EVENT_STOP TRUE

#include <xkbcommon/xkbcommon-keysyms.h>
#define GDK_KEY_BackSpace XKB_KEY_BackSpace
#define GDK_KEY_Delete XKB_KEY_Delete
#define GDK_KEY_Down XKB_KEY_Down
#define GDK_KEY_End XKB_KEY_End
#define GDK_KEY_Escape XKB_KEY_Escape
#define GDK_KEY_F1 XKB_KEY_F1
#define GDK_KEY_F2 XKB_KEY_F2
#define GDK_KEY_F3 XKB_KEY_F3
#define GDK_KEY_F4 XKB_KEY_F4
#define GDK_KEY_F5 XKB_KEY_F5
#define GDK_KEY_F6 XKB_KEY_F6
#define GDK_KEY_F7 XKB_KEY_F7
#define GDK_KEY_F8 XKB_KEY_F8
#define GDK_KEY_F9 XKB_KEY_F9
#define GDK_KEY_F10 XKB_KEY_F10
#define GDK_KEY_F11 XKB_KEY_F11
#define GDK_KEY_F12 XKB_KEY_F12
#define GDK_KEY_Home XKB_KEY_Home
#define GDK_KEY_ISO_Left_Tab XKB_KEY_ISO_Left_Tab
#define GDK_KEY_KP_Enter XKB_KEY_KP_Enter
#define GDK_KEY_Left XKB_KEY_Left
#define GDK_KEY_Page_Down XKB_KEY_Page_Down
#define GDK_KEY_Page_Up XKB_KEY_Page_Up
#define GDK_KEY_Return XKB_KEY_Return
#define GDK_KEY_Right XKB_KEY_Right
#define GDK_KEY_space XKB_KEY_space
#define GDK_KEY_Tab XKB_KEY_Tab
#define GDK_KEY_Up XKB_KEY_Up
#define GDK_KEY_a XKB_KEY_a
#define GDK_KEY_c XKB_KEY_c
#define GDK_KEY_q XKB_KEY_q
#define GDK_KEY_v XKB_KEY_v
#define GDK_KEY_w XKB_KEY_w
#define GDK_KEY_x XKB_KEY_x

#define GDK_KEY_0 XKB_KEY_0
#define GDK_KEY_1 XKB_KEY_1
#define GDK_KEY_2 XKB_KEY_2
#define GDK_KEY_3 XKB_KEY_3
#define GDK_KEY_4 XKB_KEY_4
#define GDK_KEY_5 XKB_KEY_5
#define GDK_KEY_6 XKB_KEY_6
#define GDK_KEY_7 XKB_KEY_7
#define GDK_KEY_8 XKB_KEY_8
#define GDK_KEY_9 XKB_KEY_9
#define GDK_KEY_B XKB_KEY_B
#define GDK_KEY_Back XKB_KEY_XF86Back
#define GDK_KEY_Caps_Lock XKB_KEY_Caps_Lock
#define GDK_KEY_D XKB_KEY_D
#define GDK_KEY_E XKB_KEY_E
#define GDK_KEY_F XKB_KEY_F
#define GDK_KEY_Forward XKB_KEY_XF86Forward
#define GDK_KEY_H XKB_KEY_H
#define GDK_KEY_J XKB_KEY_J
#define GDK_KEY_K XKB_KEY_K
#define GDK_KEY_KP_0 XKB_KEY_KP_0
#define GDK_KEY_KP_1 XKB_KEY_KP_1
#define GDK_KEY_KP_2 XKB_KEY_KP_2
#define GDK_KEY_KP_3 XKB_KEY_KP_3
#define GDK_KEY_KP_4 XKB_KEY_KP_4
#define GDK_KEY_KP_5 XKB_KEY_KP_5
#define GDK_KEY_KP_6 XKB_KEY_KP_6
#define GDK_KEY_KP_7 XKB_KEY_KP_7
#define GDK_KEY_KP_8 XKB_KEY_KP_8
#define GDK_KEY_KP_9 XKB_KEY_KP_9
#define GDK_KEY_KP_Add XKB_KEY_KP_Add
#define GDK_KEY_KP_Begin XKB_KEY_KP_Begin
#define GDK_KEY_KP_Delete XKB_KEY_KP_Delete
#define GDK_KEY_KP_Divide XKB_KEY_KP_Divide
#define GDK_KEY_KP_Down XKB_KEY_KP_Down
#define GDK_KEY_KP_End XKB_KEY_KP_End
#define GDK_KEY_KP_Home XKB_KEY_KP_Home
#define GDK_KEY_KP_Insert XKB_KEY_KP_Insert
#define GDK_KEY_KP_Left XKB_KEY_KP_Left
#define GDK_KEY_KP_Multiply XKB_KEY_KP_Multiply
#define GDK_KEY_KP_Next XKB_KEY_KP_Next
#define GDK_KEY_KP_Page_Down XKB_KEY_KP_Page_Down
#define GDK_KEY_KP_Page_Up XKB_KEY_KP_Page_Up
#define GDK_KEY_KP_Prior XKB_KEY_KP_Prior
#define GDK_KEY_KP_Right XKB_KEY_KP_Right
#define GDK_KEY_KP_Subtract XKB_KEY_KP_Subtract
#define GDK_KEY_KP_Up XKB_KEY_KP_Up
#define GDK_KEY_L XKB_KEY_L
#define GDK_KEY_N XKB_KEY_N
#define GDK_KEY_Num_Lock XKB_KEY_Num_Lock
#define GDK_KEY_O XKB_KEY_O
#define GDK_KEY_P XKB_KEY_P
#define GDK_KEY_Print XKB_KEY_Print
#define GDK_KEY_R XKB_KEY_R
#define GDK_KEY_Scroll_Lock XKB_KEY_Scroll_Lock
#define GDK_KEY_Shift_L XKB_KEY_Shift_L
#define GDK_KEY_Shift_R XKB_KEY_Shift_R
#define GDK_KEY_Super_L XKB_KEY_Super_L
#define GDK_KEY_T XKB_KEY_T
#define GDK_KEY_V XKB_KEY_V
#define GDK_KEY_W XKB_KEY_W
#define GDK_KEY_Y XKB_KEY_Y
#define GDK_KEY_apostrophe XKB_KEY_apostrophe
#define GDK_KEY_asciicircum XKB_KEY_asciicircum
#define GDK_KEY_b XKB_KEY_b
#define GDK_KEY_bracketleft XKB_KEY_bracketleft
#define GDK_KEY_colon XKB_KEY_colon
#define GDK_KEY_comma XKB_KEY_comma
#define GDK_KEY_d XKB_KEY_d
#define GDK_KEY_dollar XKB_KEY_dollar
#define GDK_KEY_e XKB_KEY_e
#define GDK_KEY_equal XKB_KEY_equal
#define GDK_KEY_f XKB_KEY_f
#define GDK_KEY_h XKB_KEY_h
#define GDK_KEY_i XKB_KEY_i
#define GDK_KEY_j XKB_KEY_j
#define GDK_KEY_k XKB_KEY_k
#define GDK_KEY_l XKB_KEY_l
#define GDK_KEY_m XKB_KEY_m
#define GDK_KEY_minus XKB_KEY_minus
#define GDK_KEY_n XKB_KEY_n
#define GDK_KEY_o XKB_KEY_o
#define GDK_KEY_p XKB_KEY_p
#define GDK_KEY_plus XKB_KEY_plus
#define GDK_KEY_question XKB_KEY_question
#define GDK_KEY_r XKB_KEY_r
#define GDK_KEY_s XKB_KEY_s
#define GDK_KEY_semicolon XKB_KEY_semicolon
#define GDK_KEY_slash XKB_KEY_slash
#define GDK_KEY_t XKB_KEY_t
#define GDK_KEY_u XKB_KEY_u
#define GDK_KEY_y XKB_KEY_y

#define GTK_TYPE_WIDGET (gtk_widget_get_type())
#define GTK_TYPE_BOX (gtk_box_get_type())
#define GTK_TYPE_LABEL (gtk_label_get_type())
#define GTK_TYPE_STACK (gtk_stack_get_type())
#define GTK_TYPE_ADJUSTMENT (gtk_adjustment_get_type())
#define GTK_TYPE_BIN_LAYOUT (gtk_bin_layout_get_type())
#define GTK_TYPE_SCROLLABLE (gtk_scrollable_get_type())
#define GTK_TYPE_SCROLLABLE_POLICY (gtk_scrollable_policy_get_type())
#define GDK_TYPE_TEXTURE (gdk_texture_get_type())
#define GTK_TYPE_WINDOW (gtk_window_get_type())
#define GTK_TYPE_LIST_BOX (gtk_list_box_get_type())
#define GTK_TYPE_LIST_BOX_ROW (gtk_list_box_row_get_type())
#define GTK_TYPE_FLOW_BOX_CHILD (gtk_flow_box_child_get_type())
#define GTK_TYPE_FILE_FILTER (gtk_file_filter_get_type())
#define GTK_TYPE_STRING_OBJECT (gtk_string_object_get_type())
#define GDK_TYPE_FILE_LIST (gdk_file_list_get_type())
GType gtk_widget_get_type(void);
GType gtk_box_get_type(void);
GType gtk_label_get_type(void);
GType gtk_stack_get_type(void);
GType gtk_adjustment_get_type(void);
GType gtk_bin_layout_get_type(void);
GType gtk_scrollable_get_type(void);
GType gtk_scrollable_policy_get_type(void);
GType gdk_texture_get_type(void);
GType gtk_window_get_type(void);
GType gtk_list_box_get_type(void);
GType gtk_list_box_row_get_type(void);
GType gtk_flow_box_child_get_type(void);
GType gtk_file_filter_get_type(void);
GType gtk_string_object_get_type(void);
GType gdk_file_list_get_type(void);
GQuark gtk_dialog_error_quark(void);

#define GTK_IS_LIST_BOX(o) G_TYPE_CHECK_INSTANCE_TYPE((o), GTK_TYPE_LIST_BOX)
#define GTK_IS_WIDGET(o) G_TYPE_CHECK_INSTANCE_TYPE((o), GTK_TYPE_WIDGET)
#define GTK_IS_WINDOW(o) G_TYPE_CHECK_INSTANCE_TYPE((o), GTK_TYPE_WINDOW)

#define GTK_IS_LABEL(o) G_TYPE_CHECK_INSTANCE_TYPE((o), GTK_TYPE_LABEL)
#define GTK_IS_STACK(o) G_TYPE_CHECK_INSTANCE_TYPE((o), GTK_TYPE_STACK)
#define GTK_WIDGET_CLASS(c) ((GtkWidgetClass *)(c))
#define GTK_WIDGET_GET_CLASS(o)                                                \
  G_TYPE_INSTANCE_GET_CLASS((o), GTK_TYPE_WIDGET, GtkWidgetClass)
#define GTK_OVERLAY(o) ((GtkOverlay *)(o))
#define GTK_ORIENTABLE(o) ((GtkOrientable *)(o))
#define GTK_SCROLLABLE(o) ((GtkScrollable *)(o))
#define GTK_TREE_EXPANDER(o) ((GtkTreeExpander *)(o))
#define GTK_TREE_LIST_MODEL(o) ((GtkTreeListModel *)(o))
#define GTK_WIDGET(o) ((GtkWidget *)(o))
#define GTK_WINDOW(o) ((GtkWindow *)(o))
#define GTK_APPLICATION_WINDOW(o) ((GtkWindow *)(o))
#define GTK_APPLICATION(o) ((GtkApplication *)(o))
#define GTK_BOX(o) ((GtkBox *)(o))
#define GTK_GRID(o) ((GtkGrid *)(o))
#define GTK_LABEL(o) ((GtkLabel *)(o))
#define GTK_BUTTON(o) ((GtkButton *)(o))
#define GTK_TOGGLE_BUTTON(o) ((GtkToggleButton *)(o))
#define GTK_CHECK_BUTTON(o) ((GtkCheckButton *)(o))
#define GTK_MENU_BUTTON(o) ((GtkMenuButton *)(o))
#define GTK_SWITCH(o) ((GtkSwitch *)(o))
#define GTK_SPINNER(o) ((GtkSpinner *)(o))
#define GTK_IMAGE(o) ((GtkImage *)(o))
#define GTK_ENTRY(o) ((GtkEntry *)(o))
#define GTK_SEARCH_ENTRY(o) ((GtkSearchEntry *)(o))
#define GTK_PASSWORD_ENTRY(o) ((GtkPasswordEntry *)(o))
#define GTK_EDITABLE(o) ((GtkEditable *)(o))
#define GTK_TEXT_VIEW(o) ((GtkTextView *)(o))
#define GTK_STACK(o) ((GtkStack *)(o))
#define GTK_STACK_SWITCHER(o) ((GtkStackSwitcher *)(o))
#define GTK_SCROLLED_WINDOW(o) ((GtkScrolledWindow *)(o))
#define GTK_HEADER_BAR(o) ((GtkHeaderBar *)(o))
#define GTK_DRAWING_AREA(o) ((GtkDrawingArea *)(o))
#define GTK_PROGRESS_BAR(o) ((GtkProgressBar *)(o))
#define GTK_SCALE(o) ((GtkScale *)(o))
#define GTK_RANGE(o) ((GtkRange *)(o))
#define GTK_PANED(o) ((GtkPaned *)(o))
#define GTK_NOTEBOOK(o) ((GtkNotebook *)(o))
#define GTK_POPOVER(o) ((GtkPopover *)(o))
#define GTK_DROP_DOWN(o) ((GtkDropDown *)(o))
#define GTK_LIST_BOX(o) ((GtkListBox *)(o))
#define GTK_LIST_BOX_ROW(o) ((GtkListBoxRow *)(o))
#define GTK_FLOW_BOX(o) ((GtkFlowBox *)(o))
#define GTK_FLOW_BOX_CHILD(o) ((GtkFlowBoxChild *)(o))
#define GTK_LIST_VIEW(o) ((GtkListView *)(o))
#define GTK_GRID_VIEW(o) ((GtkGridView *)(o))
#define GTK_COLUMN_VIEW(o) ((GtkColumnView *)(o))
#define GTK_ACTIONABLE(o) ((GtkActionable *)(o))
#define GTK_ROOT(o) ((GtkRoot *)(o))
#define GTK_EVENT_CONTROLLER(o) ((GtkEventController *)(o))
#define GTK_GESTURE(o) ((GtkGesture *)(o))
#define GTK_GESTURE_SINGLE(o) ((GtkGestureSingle *)(o))
#define GTK_SHORTCUT_CONTROLLER(o) ((GtkShortcutController *)(o))
#define GTK_STYLE_PROVIDER(o) ((GtkStyleProvider *)(o))
#define GTK_ALERT_DIALOG(o) ((GtkAlertDialog *)(o))
#define GTK_FILE_DIALOG(o) ((GtkFileDialog *)(o))
#define GTK_FILE_LAUNCHER(o) ((GtkFileLauncher *)(o))
#define GTK_FILTER(o) ((GtkFilter *)(o))
#define GTK_SORTER(o) ((GtkSorter *)(o))
#define GTK_SELECTION_MODEL(o) ((GtkSelectionModel *)(o))
#define GTK_SINGLE_SELECTION(o) ((GtkSingleSelection *)(o))
#define GTK_STRING_LIST(o) ((GtkStringList *)(o))
#define GTK_STRING_OBJECT(o) ((GtkStringObject *)(o))
#define GTK_LIST_ITEM(o) ((GtkListItem *)(o))
#define GDK_PAINTABLE(o) ((GdkPaintable *)(o))
#define GDK_TEXTURE(o) ((GdkTexture *)(o))
#define GDK_CLIPBOARD(o) ((GdkClipboard *)(o))

typedef void (*GtkDrawingAreaDrawFunc)(GtkDrawingArea *area, cairo_t *cr,
                                       int width, int height, gpointer data);
typedef gboolean (*GtkCustomFilterFunc)(gpointer item, gpointer data);
typedef gboolean (*GtkListBoxFilterFunc)(GtkListBoxRow *row, gpointer data);
typedef gboolean (*GtkFlowBoxFilterFunc)(GtkFlowBoxChild *child, gpointer data);

void gtk_init(void);
gboolean gtk_init_check(void);

void gtk_widget_add_controller(GtkWidget *w, GtkEventController *c);
void gtk_widget_add_css_class(GtkWidget *w, const char *name);
gboolean gtk_widget_child_focus(GtkWidget *w, GtkDirectionType dir);
gboolean gtk_widget_compute_bounds(GtkWidget *w, GtkWidget *target,
                                   graphene_rect_t *out);
gboolean gtk_widget_compute_point(GtkWidget *w, GtkWidget *target,
                                  const graphene_point_t *in,
                                  graphene_point_t *out);
GtkWidget *gtk_widget_get_ancestor(GtkWidget *w, GType type);
gboolean gtk_widget_get_child_visible(GtkWidget *w);
GdkClipboard *gtk_widget_get_clipboard(GtkWidget *w);
void gtk_widget_get_color(GtkWidget *w, GdkRGBA *c);
GdkDisplay *gtk_widget_get_display(GtkWidget *w);
GtkWidget *gtk_widget_get_first_child(GtkWidget *w);
GtkWidget *gtk_widget_get_last_child(GtkWidget *w);
GtkWidget *gtk_widget_get_next_sibling(GtkWidget *w);
GtkWidget *gtk_widget_get_prev_sibling(GtkWidget *w);
GtkWidget *gtk_widget_get_parent(GtkWidget *w);
GtkRoot *gtk_widget_get_root(GtkWidget *w);
gboolean gtk_widget_get_visible(GtkWidget *w);
gboolean gtk_widget_get_sensitive(GtkWidget *w);
gboolean gtk_widget_get_mapped(GtkWidget *w);
gboolean gtk_widget_has_focus(GtkWidget *w);
gboolean gtk_widget_has_css_class(GtkWidget *w, const char *name);
int gtk_widget_get_width(GtkWidget *w);
int gtk_widget_get_height(GtkWidget *w);
gboolean gtk_widget_grab_focus(GtkWidget *w);
void gtk_widget_measure(GtkWidget *w, GtkOrientation o, int for_size, int *min,
                        int *nat, int *min_base, int *nat_base);
GtkWidget *gtk_widget_pick(GtkWidget *w, double x, double y,
                           GtkPickFlags flags);
void gtk_widget_queue_draw(GtkWidget *w);
void gtk_widget_queue_resize(GtkWidget *w);
void gtk_widget_remove_css_class(GtkWidget *w, const char *name);
void gtk_widget_set_focusable(GtkWidget *w, gboolean on);
void gtk_widget_set_halign(GtkWidget *w, GtkAlign a);
void gtk_widget_set_valign(GtkWidget *w, GtkAlign a);
void gtk_widget_set_hexpand(GtkWidget *w, gboolean on);
void gtk_widget_set_vexpand(GtkWidget *w, gboolean on);
void gtk_widget_set_margin_top(GtkWidget *w, int m);
void gtk_widget_set_margin_bottom(GtkWidget *w, int m);
void gtk_widget_set_margin_start(GtkWidget *w, int m);
void gtk_widget_set_margin_end(GtkWidget *w, int m);
void gtk_widget_set_opacity(GtkWidget *w, double o);
void gtk_widget_set_parent(GtkWidget *w, GtkWidget *parent);
void gtk_widget_unparent(GtkWidget *w);
void gtk_widget_set_sensitive(GtkWidget *w, gboolean on);
void gtk_widget_set_size_request(GtkWidget *w, int width, int height);
void gtk_widget_set_tooltip_text(GtkWidget *w, const char *text);
void gtk_widget_set_visible(GtkWidget *w, gboolean on);

GtkApplication *gtk_application_new(const char *id, GApplicationFlags flags);
GtkWidget *gtk_application_window_new(GtkApplication *app);
void gtk_application_set_accels_for_action(GtkApplication *app,
                                           const char *action,
                                           const char *const *accels);
GtkWindow *gtk_application_get_active_window(GtkApplication *app);

GtkWidget *gtk_window_new(void);
void gtk_window_close(GtkWindow *w);
void gtk_window_destroy(GtkWindow *w);
gboolean gtk_window_is_active(GtkWindow *w);
void gtk_window_present(GtkWindow *w);
void gtk_window_set_child(GtkWindow *w, GtkWidget *child);
void gtk_window_set_default_size(GtkWindow *w, int width, int height);
void gtk_window_set_default_widget(GtkWindow *w, GtkWidget *d);
void gtk_window_set_focus(GtkWindow *w, GtkWidget *f);
void gtk_window_set_icon_name(GtkWindow *w, const char *name);
void gtk_window_set_modal(GtkWindow *w, gboolean on);
void gtk_window_set_resizable(GtkWindow *w, gboolean on);
void gtk_window_set_title(GtkWindow *w, const char *title);
void gtk_window_set_titlebar(GtkWindow *w, GtkWidget *bar);
void gtk_window_set_transient_for(GtkWindow *w, GtkWindow *parent);
void gtk_window_fullscreen(GtkWindow *w);
void gtk_window_maximize(GtkWindow *w);
void gtk_window_minimize(GtkWindow *w);

GtkWidget *gtk_box_new(GtkOrientation o, int spacing);
void gtk_box_append(GtkBox *b, GtkWidget *c);
void gtk_box_prepend(GtkBox *b, GtkWidget *c);
void gtk_box_remove(GtkBox *b, GtkWidget *c);
void gtk_box_insert_child_after(GtkBox *b, GtkWidget *c, GtkWidget *after);
void gtk_box_set_spacing(GtkBox *b, int spacing);
void gtk_box_set_homogeneous(GtkBox *b, gboolean on);

GtkWidget *gtk_grid_new(void);
void gtk_grid_attach(GtkGrid *g, GtkWidget *c, int col, int row, int width,
                     int height);
void gtk_grid_set_column_spacing(GtkGrid *g, guint s);
void gtk_grid_set_row_spacing(GtkGrid *g, guint s);
void gtk_grid_set_column_homogeneous(GtkGrid *g, gboolean on);

GtkWidget *gtk_label_new(const char *text);
GtkWidget *gtk_label_new_with_mnemonic(const char *text);
const char *gtk_label_get_text(GtkLabel *l);
void gtk_label_set_text(GtkLabel *l, const char *text);
void gtk_label_set_markup(GtkLabel *l, const char *markup);
void gtk_label_set_ellipsize(GtkLabel *l, PangoEllipsizeMode m);
void gtk_label_set_justify(GtkLabel *l, GtkJustification j);
void gtk_label_set_lines(GtkLabel *l, int n);
void gtk_label_set_max_width_chars(GtkLabel *l, int n);
void gtk_label_set_width_chars(GtkLabel *l, int n);
void gtk_label_set_mnemonic_widget(GtkLabel *l, GtkWidget *w);
void gtk_label_set_selectable(GtkLabel *l, gboolean on);
void gtk_label_set_wrap(GtkLabel *l, gboolean on);
void gtk_label_set_wrap_mode(GtkLabel *l, PangoWrapMode m);
void gtk_label_set_xalign(GtkLabel *l, float a);
void gtk_label_set_yalign(GtkLabel *l, float a);

GtkWidget *gtk_button_new(void);
GtkWidget *gtk_button_new_with_label(const char *text);
GtkWidget *gtk_button_new_with_mnemonic(const char *text);
GtkWidget *gtk_button_new_from_icon_name(const char *name);
void gtk_button_set_label(GtkButton *b, const char *text);
void gtk_button_set_icon_name(GtkButton *b, const char *name);
void gtk_button_set_child(GtkButton *b, GtkWidget *c);
GtkWidget *gtk_button_get_child(GtkButton *b);
void gtk_actionable_set_action_name(GtkActionable *a, const char *name);
GtkWidget *gtk_toggle_button_new(void);
GtkWidget *gtk_toggle_button_new_with_label(const char *text);
gboolean gtk_toggle_button_get_active(GtkToggleButton *b);
void gtk_toggle_button_set_active(GtkToggleButton *b, gboolean on);
GtkWidget *gtk_check_button_new(void);
GtkWidget *gtk_check_button_new_with_label(const char *text);
gboolean gtk_check_button_get_active(GtkCheckButton *b);
void gtk_check_button_set_active(GtkCheckButton *b, gboolean on);
void gtk_check_button_set_child(GtkCheckButton *b, GtkWidget *c);
void gtk_check_button_set_group(GtkCheckButton *b, GtkCheckButton *other);
void gtk_check_button_set_label(GtkCheckButton *b, const char *text);
GtkWidget *gtk_switch_new(void);
gboolean gtk_switch_get_active(GtkSwitch *s);
void gtk_switch_set_active(GtkSwitch *s, gboolean on);
void gtk_switch_set_state(GtkSwitch *s, gboolean on);
GtkWidget *gtk_menu_button_new(void);
void gtk_menu_button_set_icon_name(GtkMenuButton *b, const char *name);
void gtk_menu_button_set_menu_model(GtkMenuButton *b, GMenuModel *m);
void gtk_menu_button_popup(GtkMenuButton *b);
GtkWidget *gtk_popover_menu_new_from_model(GMenuModel *m);
void gtk_popover_popup(GtkPopover *p);
void gtk_popover_popdown(GtkPopover *p);
void gtk_popover_set_has_arrow(GtkPopover *p, gboolean on);
void gtk_popover_set_pointing_to(GtkPopover *p, const GdkRectangle *r);

GtkWidget *gtk_spinner_new(void);
void gtk_spinner_set_spinning(GtkSpinner *s, gboolean on);
void gtk_spinner_start(GtkSpinner *s);
void gtk_spinner_stop(GtkSpinner *s);
GtkWidget *gtk_image_new(void);
GtkWidget *gtk_image_new_from_icon_name(const char *name);
GtkWidget *gtk_image_new_from_gicon(GIcon *icon);
GtkWidget *gtk_image_new_from_paintable(GdkPaintable *p);
void gtk_image_set_from_icon_name(GtkImage *i, const char *name);
void gtk_image_set_from_gicon(GtkImage *i, GIcon *icon);
void gtk_image_set_from_paintable(GtkImage *i, GdkPaintable *p);
void gtk_image_set_from_file(GtkImage *i, const char *path);
void gtk_image_set_pixel_size(GtkImage *i, int px);
GtkWidget *gtk_drawing_area_new(void);
void gtk_drawing_area_set_content_width(GtkDrawingArea *a, int w);
void gtk_drawing_area_set_content_height(GtkDrawingArea *a, int h);
void gtk_drawing_area_set_draw_func(GtkDrawingArea *a, GtkDrawingAreaDrawFunc f,
                                    gpointer data, GDestroyNotify d);
GtkWidget *gtk_progress_bar_new(void);
void gtk_progress_bar_set_fraction(GtkProgressBar *p, double f);
GtkWidget *gtk_scale_new_with_range(GtkOrientation o, double min, double max,
                                    double step);
void gtk_scale_set_draw_value(GtkScale *s, gboolean on);
void gtk_scale_add_mark(GtkScale *s, double v, GtkPositionType pos,
                        const char *markup);
double gtk_range_get_value(GtkRange *r);
void gtk_range_set_value(GtkRange *r, double v);

GtkWidget *gtk_entry_new(void);
void gtk_entry_set_placeholder_text(GtkEntry *e, const char *t);
void gtk_entry_set_max_length(GtkEntry *e, int n);
void gtk_entry_set_input_purpose(GtkEntry *e, GtkInputPurpose p);
GtkWidget *gtk_search_entry_new(void);
void gtk_search_entry_set_placeholder_text(GtkSearchEntry *e, const char *t);
void gtk_search_entry_set_key_capture_widget(GtkSearchEntry *e, GtkWidget *w);
GtkWidget *gtk_password_entry_new(void);
void gtk_password_entry_set_show_peek_icon(GtkPasswordEntry *e, gboolean on);
const char *gtk_editable_get_text(GtkEditable *e);
void gtk_editable_set_text(GtkEditable *e, const char *t);
void gtk_editable_select_region(GtkEditable *e, int start, int end);
void gtk_editable_set_position(GtkEditable *e, int pos);
void gtk_editable_set_width_chars(GtkEditable *e, int n);

GtkWidget *gtk_text_view_new(void);
GtkWidget *gtk_text_view_new_with_buffer(GtkTextBuffer *b);
GtkTextBuffer *gtk_text_view_get_buffer(GtkTextView *v);
void gtk_text_view_set_accepts_tab(GtkTextView *v, gboolean on);
void gtk_text_view_set_cursor_visible(GtkTextView *v, gboolean on);
void gtk_text_view_set_editable(GtkTextView *v, gboolean on);
void gtk_text_view_set_monospace(GtkTextView *v, gboolean on);
void gtk_text_view_set_wrap_mode(GtkTextView *v, GtkWrapMode m);
void gtk_text_view_set_top_margin(GtkTextView *v, int m);
void gtk_text_view_set_bottom_margin(GtkTextView *v, int m);
void gtk_text_view_set_left_margin(GtkTextView *v, int m);
void gtk_text_view_set_right_margin(GtkTextView *v, int m);
void gtk_text_view_scroll_mark_onscreen(GtkTextView *v, GtkTextMark *m);
void gtk_text_view_scroll_to_mark(GtkTextView *v, GtkTextMark *m, double margin,
                                  gboolean align, double x, double y);
GtkTextBuffer *gtk_text_buffer_new(gpointer table);
GtkTextMark *gtk_text_buffer_create_mark(GtkTextBuffer *b, const char *name,
                                         const GtkTextIter *at, gboolean left);
void gtk_text_buffer_delete(GtkTextBuffer *b, GtkTextIter *s, GtkTextIter *e);
void gtk_text_buffer_get_bounds(GtkTextBuffer *b, GtkTextIter *s,
                                GtkTextIter *e);
int gtk_text_buffer_get_char_count(GtkTextBuffer *b);
void gtk_text_buffer_get_start_iter(GtkTextBuffer *b, GtkTextIter *i);
void gtk_text_buffer_get_end_iter(GtkTextBuffer *b, GtkTextIter *i);
void gtk_text_buffer_get_iter_at_offset(GtkTextBuffer *b, GtkTextIter *i,
                                        int off);
char *gtk_text_buffer_get_text(GtkTextBuffer *b, const GtkTextIter *s,
                               const GtkTextIter *e, gboolean hidden);
void gtk_text_buffer_insert(GtkTextBuffer *b, GtkTextIter *i, const char *t,
                            int len);
void gtk_text_buffer_set_text(GtkTextBuffer *b, const char *t, int len);
gboolean gtk_text_iter_forward_line(GtkTextIter *i);

GtkWidget *gtk_stack_new(void);
GtkStackPage *gtk_stack_add_named(GtkStack *s, GtkWidget *c, const char *name);
GtkStackPage *gtk_stack_add_titled(GtkStack *s, GtkWidget *c, const char *name,
                                   const char *title);
GtkStackPage *gtk_stack_get_page(GtkStack *s, GtkWidget *c);
const char *gtk_stack_get_visible_child_name(GtkStack *s);
void gtk_stack_set_visible_child_name(GtkStack *s, const char *name);
void gtk_stack_set_transition_type(GtkStack *s, GtkStackTransitionType t);
void gtk_stack_set_hhomogeneous(GtkStack *s, gboolean on);
void gtk_stack_set_vhomogeneous(GtkStack *s, gboolean on);
void gtk_stack_set_interpolate_size(GtkStack *s, gboolean on);
void gtk_stack_page_set_visible(GtkStackPage *p, gboolean on);
GtkWidget *gtk_stack_switcher_new(void);
void gtk_stack_switcher_set_stack(GtkStackSwitcher *w, GtkStack *s);
GtkWidget *gtk_scrolled_window_new(void);
GtkAdjustment *gtk_scrolled_window_get_hadjustment(GtkScrolledWindow *s);
GtkAdjustment *gtk_scrolled_window_get_vadjustment(GtkScrolledWindow *s);
void gtk_scrolled_window_set_child(GtkScrolledWindow *s, GtkWidget *c);
void gtk_scrolled_window_set_policy(GtkScrolledWindow *s, GtkPolicyType h,
                                    GtkPolicyType v);
void gtk_scrolled_window_set_min_content_height(GtkScrolledWindow *s, int h);
void gtk_scrolled_window_set_max_content_height(GtkScrolledWindow *s, int h);
void gtk_scrolled_window_set_propagate_natural_height(GtkScrolledWindow *s,
                                                      gboolean on);
double gtk_adjustment_get_value(GtkAdjustment *a);
double gtk_adjustment_get_upper(GtkAdjustment *a);
double gtk_adjustment_get_page_size(GtkAdjustment *a);
void gtk_adjustment_set_value(GtkAdjustment *a, double v);
void gtk_adjustment_clamp_page(GtkAdjustment *a, double lower, double upper);
GtkWidget *gtk_header_bar_new(void);
void gtk_header_bar_pack_start(GtkHeaderBar *h, GtkWidget *c);
void gtk_header_bar_pack_end(GtkHeaderBar *h, GtkWidget *c);
void gtk_header_bar_set_title_widget(GtkHeaderBar *h, GtkWidget *c);
GtkWidget *gtk_paned_new(GtkOrientation o);
void gtk_paned_set_start_child(GtkPaned *p, GtkWidget *c);
void gtk_paned_set_end_child(GtkPaned *p, GtkWidget *c);
void gtk_paned_set_position(GtkPaned *p, int pos);
void gtk_paned_set_resize_start_child(GtkPaned *p, gboolean on);
void gtk_paned_set_shrink_start_child(GtkPaned *p, gboolean on);
void gtk_paned_set_shrink_end_child(GtkPaned *p, gboolean on);
GtkWidget *gtk_notebook_new(void);
int gtk_notebook_append_page(GtkNotebook *n, GtkWidget *c, GtkWidget *label);

GtkWidget *gtk_list_box_new(void);
void gtk_list_box_append(GtkListBox *l, GtkWidget *c);
void gtk_list_box_insert(GtkListBox *l, GtkWidget *c, int pos);
void gtk_list_box_remove(GtkListBox *l, GtkWidget *c);
void gtk_list_box_remove_all(GtkListBox *l);
GtkListBoxRow *gtk_list_box_get_row_at_index(GtkListBox *l, int i);
GtkListBoxRow *gtk_list_box_get_row_at_y(GtkListBox *l, int y);
GtkListBoxRow *gtk_list_box_get_selected_row(GtkListBox *l);
void gtk_list_box_select_row(GtkListBox *l, GtkListBoxRow *r);
void gtk_list_box_unselect_all(GtkListBox *l);
void gtk_list_box_set_selection_mode(GtkListBox *l, GtkSelectionMode m);
void gtk_list_box_set_filter_func(GtkListBox *l, GtkListBoxFilterFunc f,
                                  gpointer data, GDestroyNotify d);
void gtk_list_box_invalidate_filter(GtkListBox *l);
GtkWidget *gtk_list_box_row_new(void);
void gtk_list_box_row_set_child(GtkListBoxRow *r, GtkWidget *c);
GtkWidget *gtk_list_box_row_get_child(GtkListBoxRow *r);
int gtk_list_box_row_get_index(GtkListBoxRow *r);
void gtk_list_box_row_set_activatable(GtkListBoxRow *r, gboolean on);
void gtk_list_box_row_set_selectable(GtkListBoxRow *r, gboolean on);
GtkWidget *gtk_flow_box_new(void);
void gtk_flow_box_append(GtkFlowBox *f, GtkWidget *c);
void gtk_flow_box_remove(GtkFlowBox *f, GtkWidget *c);
GtkFlowBoxChild *gtk_flow_box_get_child_at_index(GtkFlowBox *f, int i);
int gtk_flow_box_child_get_index(GtkFlowBoxChild *c);
void gtk_flow_box_set_activate_on_single_click(GtkFlowBox *f, gboolean on);
void gtk_flow_box_set_column_spacing(GtkFlowBox *f, guint s);
void gtk_flow_box_set_row_spacing(GtkFlowBox *f, guint s);
void gtk_flow_box_set_homogeneous(GtkFlowBox *f, gboolean on);
void gtk_flow_box_set_max_children_per_line(GtkFlowBox *f, guint n);
void gtk_flow_box_set_selection_mode(GtkFlowBox *f, GtkSelectionMode m);
void gtk_flow_box_set_filter_func(GtkFlowBox *f, GtkFlowBoxFilterFunc fn,
                                  gpointer data, GDestroyNotify d);
void gtk_flow_box_invalidate_filter(GtkFlowBox *f);

GtkWidget *gtk_drop_down_new(GListModel *m, GtkExpression *e);
GtkWidget *gtk_drop_down_new_from_strings(const char *const *s);
guint gtk_drop_down_get_selected(GtkDropDown *d);
void gtk_drop_down_set_selected(GtkDropDown *d, guint i);
void gtk_drop_down_set_enable_search(GtkDropDown *d, gboolean on);
void gtk_drop_down_set_search_match_mode(GtkDropDown *d,
                                         GtkStringFilterMatchMode m);
GtkExpression *gtk_property_expression_new(GType t, GtkExpression *e,
                                           const char *name);

GtkStringList *gtk_string_list_new(const char *const *s);
void gtk_string_list_append(GtkStringList *l, const char *s);
void gtk_string_list_splice(GtkStringList *l, guint pos, guint removed,
                            const char *const *added);
const char *gtk_string_list_get_string(GtkStringList *l, guint i);
const char *gtk_string_object_get_string(GtkStringObject *o);
GtkFilterListModel *gtk_filter_list_model_new(GListModel *m, GtkFilter *f);
void gtk_filter_list_model_set_model(GtkFilterListModel *l, GListModel *m);
GtkSortListModel *gtk_sort_list_model_new(GListModel *m, GtkSorter *s);
GtkCustomFilter *gtk_custom_filter_new(GtkCustomFilterFunc f, gpointer data,
                                       GDestroyNotify d);
void gtk_filter_changed(GtkFilter *f, GtkFilterChange c);
GtkCustomSorter *gtk_custom_sorter_new(GCompareDataFunc f, gpointer data,
                                       GDestroyNotify d);
GtkMultiSorter *gtk_multi_sorter_new(void);
void gtk_multi_sorter_append(GtkMultiSorter *m, GtkSorter *s);
GtkDirectoryList *gtk_directory_list_new(const char *attrs, GFile *f);
const GError *gtk_directory_list_get_error(GtkDirectoryList *d);
void gtk_directory_list_set_file(GtkDirectoryList *d, GFile *f);
GtkSingleSelection *gtk_single_selection_new(GListModel *m);
guint gtk_single_selection_get_selected(GtkSingleSelection *s);
gpointer gtk_single_selection_get_selected_item(GtkSingleSelection *s);
void gtk_single_selection_set_selected(GtkSingleSelection *s, guint pos);
void gtk_single_selection_set_autoselect(GtkSingleSelection *s, gboolean on);
void gtk_single_selection_set_can_unselect(GtkSingleSelection *s, gboolean on);
GtkMultiSelection *gtk_multi_selection_new(GListModel *m);
GtkBitset *gtk_selection_model_get_selection(GtkSelectionModel *s);
gboolean gtk_selection_model_is_selected(GtkSelectionModel *s, guint pos);
gboolean gtk_selection_model_select_all(GtkSelectionModel *s);
gboolean gtk_selection_model_select_item(GtkSelectionModel *s, guint pos,
                                         gboolean only);
gboolean gtk_selection_model_set_selection(GtkSelectionModel *s,
                                           GtkBitset *selected,
                                           GtkBitset *mask);
gboolean gtk_selection_model_unselect_all(GtkSelectionModel *s);
gboolean gtk_selection_model_unselect_item(GtkSelectionModel *s, guint pos);
GtkBitset *gtk_bitset_new_range(guint start, guint n);
guint64 gtk_bitset_get_size(const GtkBitset *b);
void gtk_bitset_subtract(GtkBitset *b, const GtkBitset *other);
void gtk_bitset_unref(GtkBitset *b);
gboolean gtk_bitset_iter_init_first(GtkBitsetIter *i, const GtkBitset *b,
                                    guint *v);
gboolean gtk_bitset_iter_next(GtkBitsetIter *i, guint *v);
GtkListItemFactory *gtk_signal_list_item_factory_new(void);
GtkWidget *gtk_list_item_get_child(GtkListItem *i);
gpointer gtk_list_item_get_item(GtkListItem *i);
guint gtk_list_item_get_position(GtkListItem *i);
void gtk_list_item_set_child(GtkListItem *i, GtkWidget *c);
GtkWidget *gtk_list_view_new(GtkSelectionModel *m, GtkListItemFactory *f);
void gtk_list_view_scroll_to(GtkListView *l, guint pos, GtkListScrollFlags f,
                             GtkScrollInfo *s);
GtkWidget *gtk_grid_view_new(GtkSelectionModel *m, GtkListItemFactory *f);
void gtk_grid_view_set_max_columns(GtkGridView *g, guint n);
GtkWidget *gtk_column_view_new(GtkSelectionModel *m);
void gtk_column_view_append_column(GtkColumnView *v, GtkColumnViewColumn *c);
GtkSorter *gtk_column_view_get_sorter(GtkColumnView *v);
void gtk_column_view_set_model(GtkColumnView *v, GtkSelectionModel *m);
void gtk_column_view_set_show_column_separators(GtkColumnView *v, gboolean on);
void gtk_column_view_sort_by_column(GtkColumnView *v, GtkColumnViewColumn *c,
                                    GtkSortType t);
GtkColumnViewColumn *gtk_column_view_column_new(const char *title,
                                                GtkListItemFactory *f);
void gtk_column_view_column_set_expand(GtkColumnViewColumn *c, gboolean on);
void gtk_column_view_column_set_fixed_width(GtkColumnViewColumn *c, int w);
void gtk_column_view_column_set_resizable(GtkColumnViewColumn *c, gboolean on);
void gtk_column_view_column_set_sorter(GtkColumnViewColumn *c, GtkSorter *s);

GtkEventController *gtk_event_controller_key_new(void);
GtkEventController *gtk_event_controller_focus_new(void);
GtkEventController *gtk_event_controller_motion_new(void);
GtkEventController *gtk_shortcut_controller_new(void);
GtkGesture *gtk_gesture_click_new(void);
GtkDragSource *gtk_drag_source_new(void);
GtkDropTarget *gtk_drop_target_new(GType type, GdkDragAction actions);
void gtk_drag_source_set_actions(GtkDragSource *s, GdkDragAction a);
GdkModifierType
gtk_event_controller_get_current_event_state(GtkEventController *c);
GtkWidget *gtk_event_controller_get_widget(GtkEventController *c);
void gtk_event_controller_set_propagation_phase(GtkEventController *c,
                                                GtkPropagationPhase p);
void gtk_gesture_single_set_button(GtkGestureSingle *g, guint b);
gboolean gtk_gesture_set_state(GtkGesture *g, GtkEventSequenceState s);
void gtk_shortcut_controller_add_shortcut(GtkShortcutController *c,
                                          GtkShortcut *s);
GtkShortcut *gtk_shortcut_new(GtkShortcutTrigger *t, GtkShortcutAction *a);
GtkShortcutTrigger *gtk_shortcut_trigger_parse_string(const char *s);
GtkShortcutTrigger *gtk_keyval_trigger_new(guint keyval, GdkModifierType m);
GtkShortcutAction *gtk_named_action_new(const char *name);

GtkCssProvider *gtk_css_provider_new(void);
void gtk_css_provider_load_from_string(GtkCssProvider *p, const char *css);
void gtk_style_context_add_provider_for_display(GdkDisplay *d,
                                                GtkStyleProvider *p,
                                                guint priority);
GtkIconTheme *gtk_icon_theme_get_for_display(GdkDisplay *d);
gboolean gtk_icon_theme_has_icon(GtkIconTheme *t, const char *name);

GtkAlertDialog *gtk_alert_dialog_new(const char *fmt, ...) G_GNUC_PRINTF(1, 2);
void gtk_alert_dialog_set_buttons(GtkAlertDialog *d, const char *const *labels);
void gtk_alert_dialog_set_cancel_button(GtkAlertDialog *d, int b);
void gtk_alert_dialog_set_default_button(GtkAlertDialog *d, int b);
void gtk_alert_dialog_set_detail(GtkAlertDialog *d, const char *t);
void gtk_alert_dialog_show(GtkAlertDialog *d, GtkWindow *parent);
void gtk_alert_dialog_choose(GtkAlertDialog *d, GtkWindow *parent,
                             GCancellable *c, GAsyncReadyCallback cb,
                             gpointer data);
int gtk_alert_dialog_choose_finish(GtkAlertDialog *d, GAsyncResult *r,
                                   GError **e);
GtkFileDialog *gtk_file_dialog_new(void);
void gtk_file_dialog_set_title(GtkFileDialog *d, const char *t);
void gtk_file_dialog_set_accept_label(GtkFileDialog *d, const char *t);
void gtk_file_dialog_set_initial_folder(GtkFileDialog *d, GFile *f);
void gtk_file_dialog_set_initial_name(GtkFileDialog *d, const char *n);
void gtk_file_dialog_set_filters(GtkFileDialog *d, GListModel *m);
void gtk_file_dialog_set_default_filter(GtkFileDialog *d, GtkFileFilter *f);
void gtk_file_dialog_open(GtkFileDialog *d, GtkWindow *p, GCancellable *c,
                          GAsyncReadyCallback cb, gpointer data);
void gtk_file_dialog_save(GtkFileDialog *d, GtkWindow *p, GCancellable *c,
                          GAsyncReadyCallback cb, gpointer data);
void gtk_file_dialog_select_folder(GtkFileDialog *d, GtkWindow *p,
                                   GCancellable *c, GAsyncReadyCallback cb,
                                   gpointer data);
GFile *gtk_file_dialog_open_finish(GtkFileDialog *d, GAsyncResult *r,
                                   GError **e);
GFile *gtk_file_dialog_save_finish(GtkFileDialog *d, GAsyncResult *r,
                                   GError **e);
GFile *gtk_file_dialog_select_folder_finish(GtkFileDialog *d, GAsyncResult *r,
                                            GError **e);
GtkFileFilter *gtk_file_filter_new(void);
void gtk_file_filter_add_pattern(GtkFileFilter *f, const char *p);
void gtk_file_filter_add_suffix(GtkFileFilter *f, const char *s);
void gtk_file_filter_set_name(GtkFileFilter *f, const char *n);
GtkFileLauncher *gtk_file_launcher_new(GFile *f);
void gtk_file_launcher_launch(GtkFileLauncher *l, GtkWindow *p, GCancellable *c,
                              GAsyncReadyCallback cb, gpointer data);
gboolean gtk_file_launcher_launch_finish(GtkFileLauncher *l, GAsyncResult *r,
                                         GError **e);

GdkDisplay *gdk_display_get_default(void);
GListModel *gdk_display_get_monitors(GdkDisplay *d);
GAppLaunchContext *gdk_display_get_app_launch_context(GdkDisplay *d);
void gdk_monitor_get_geometry(GdkMonitor *m, GdkRectangle *r);
guint32 gdk_keyval_to_unicode(guint key);
void gdk_clipboard_set_text(GdkClipboard *c, const char *t);
void gdk_clipboard_set(GdkClipboard *c, GType type, ...);
void gdk_clipboard_read_value_async(GdkClipboard *c, GType type, int prio,
                                    GCancellable *cancel,
                                    GAsyncReadyCallback cb, gpointer data);
const GValue *gdk_clipboard_read_value_finish(GdkClipboard *c, GAsyncResult *r,
                                              GError **e);
GdkContentProvider *gdk_content_provider_new_typed(GType type, ...);
GdkFileList *gdk_file_list_new_from_list(GSList *files);
GSList *gdk_file_list_get_files(GdkFileList *l);
GdkTexture *gdk_texture_new_from_filename(const char *path, GError **e);
GdkTexture *gdk_texture_new_from_file(GFile *f, GError **e);
GdkTexture *gdk_texture_new_from_bytes(GBytes *b, GError **e);
GdkTexture *gdk_memory_texture_new(int w, int h, GdkMemoryFormat f, GBytes *b,
                                   gsize stride);
int gdk_texture_get_width(GdkTexture *t);
int gdk_texture_get_height(GdkTexture *t);
void gdk_texture_download(GdkTexture *t, guchar *data, gsize stride);
gboolean gdk_texture_save_to_png(GdkTexture *t, const char *path);
void gdk_cairo_set_source_rgba(cairo_t *cr, const GdkRGBA *c);
gboolean gdk_rgba_parse(GdkRGBA *c, const char *s);

G_DEFINE_AUTOPTR_CLEANUP_FUNC(GdkMonitor, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GdkTexture, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GtkStringList, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GtkAlertDialog, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GtkFileDialog, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GtkFileLauncher, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GtkCssProvider, g_object_unref)

double gtk_adjustment_get_lower(GtkAdjustment *a);
double gtk_adjustment_get_step_increment(GtkAdjustment *a);
double gtk_adjustment_get_page_increment(GtkAdjustment *a);
GtkAdjustment *gtk_adjustment_new(double value, double lower, double upper,
                                  double step, double page_inc, double page);
void gtk_adjustment_set_lower(GtkAdjustment *a, double v);
void gtk_adjustment_set_upper(GtkAdjustment *a, double v);
void gtk_adjustment_set_page_size(GtkAdjustment *a, double v);
void gtk_adjustment_set_step_increment(GtkAdjustment *a, double v);
void gtk_adjustment_set_page_increment(GtkAdjustment *a, double v);
GtkAdjustment *gtk_scrollable_get_hadjustment(GtkScrollable *s);
GtkAdjustment *gtk_scrollable_get_vadjustment(GtkScrollable *s);
GtkWidget *gtk_scrolled_window_get_child(GtkScrolledWindow *w);
void gtk_scrolled_window_set_kinetic_scrolling(GtkScrolledWindow *w,
                                               gboolean on);

void gtk_widget_class_set_layout_manager_type(GtkWidgetClass *c, GType t);
GtkTextDirection gtk_widget_get_direction(GtkWidget *w);
GtkNative *gtk_widget_get_native(GtkWidget *w);
GdkFrameClock *gtk_widget_get_frame_clock(GtkWidget *w);
GtkSettings *gtk_widget_get_settings(GtkWidget *w);
gboolean gtk_widget_get_realized(GtkWidget *w);
int gtk_widget_get_scale_factor(GtkWidget *w);
void gtk_widget_get_preferred_size(GtkWidget *w, GtkRequisition *min,
                                   GtkRequisition *nat);
void gtk_widget_get_size_request(GtkWidget *w, int *width, int *height);
gboolean gtk_widget_is_ancestor(GtkWidget *w, GtkWidget *ancestor);
gboolean gtk_widget_should_layout(GtkWidget *w);
void gtk_widget_queue_allocate(GtkWidget *w);
void gtk_widget_size_allocate(GtkWidget *w, const GtkAllocation *a,
                              int baseline);
void gtk_widget_set_overflow(GtkWidget *w, GtkOverflow o);
void gtk_widget_set_name(GtkWidget *w, const char *name);
void gtk_widget_set_cursor_from_name(GtkWidget *w, const char *name);
void gtk_widget_set_has_tooltip(GtkWidget *w, gboolean on);
void gtk_widget_trigger_tooltip_query(GtkWidget *w);
void gtk_widget_insert_action_group(GtkWidget *w, const char *name,
                                    GActionGroup *g);
void gtk_widget_remove_controller(GtkWidget *w, GtkEventController *c);
void gtk_tooltip_set_text(GtkTooltip *t, const char *text);
void gtk_tooltip_set_custom(GtkTooltip *t, GtkWidget *w);
void gtk_tooltip_set_tip_area(GtkTooltip *t, const GdkRectangle *r);
GtkWidget *gtk_root_get_focus(GtkRoot *r);
GdkSurface *gtk_native_get_surface(GtkNative *n);
void gtk_native_get_surface_transform(GtkNative *n, double *x, double *y);
void gtk_window_set_decorated(GtkWindow *w, gboolean on);
void gtk_window_unfullscreen(GtkWindow *w);
void gtk_application_add_window(GtkApplication *a, GtkWindow *w);

void gtk_orientable_set_orientation(GtkOrientable *w, GtkOrientation o);
GtkWidget *gtk_overlay_new(void);
void gtk_overlay_set_child(GtkOverlay *w, GtkWidget *c);
void gtk_stack_add_child(GtkStack *s, GtkWidget *c);
void gtk_stack_remove(GtkStack *s, GtkWidget *c);
GtkWidget *gtk_stack_get_visible_child(GtkStack *s);
void gtk_stack_set_visible_child(GtkStack *s, GtkWidget *c);
void gtk_label_set_use_markup(GtkLabel *w, gboolean on);
void gtk_entry_set_has_frame(GtkEntry *w, gboolean on);
void gtk_entry_set_visibility(GtkEntry *w, gboolean on);
void gtk_editable_set_editable(GtkEditable *w, gboolean on);
int gtk_editable_get_position(GtkEditable *w);
char *gtk_editable_get_chars(GtkEditable *w, int start, int end);
void gtk_editable_delete_text(GtkEditable *w, int start, int end);
void gtk_editable_insert_text(GtkEditable *w, const char *t, int len, int *pos);

GtkEventController *
gtk_event_controller_scroll_new(GtkEventControllerScrollFlags f);
GtkGesture *gtk_gesture_zoom_new(void);
GdkEvent *gtk_event_controller_get_current_event(GtkEventController *c);
GdkScrollUnit gtk_event_controller_scroll_get_unit(GtkEventControllerScroll *c);
guint gtk_gesture_single_get_current_button(GtkGestureSingle *g);
GdkEventType gdk_event_get_event_type(GdkEvent *e);
gboolean gdk_event_get_position(GdkEvent *e, double *x, double *y);
GdkModifierType gdk_key_event_get_consumed_modifiers(GdkEvent *e);
gboolean gdk_key_event_is_modifier(GdkEvent *e);
GdkScrollDirection gdk_scroll_event_get_direction(GdkEvent *e);
guint gdk_unicode_to_keyval(guint32 c);

gboolean gdk_rgba_equal(gconstpointer a, gconstpointer b);
char *gdk_rgba_to_string(const GdkRGBA *c);
double gdk_surface_get_scale(GdkSurface *s);
void gdk_display_flush(GdkDisplay *d);
GdkClipboard *gdk_display_get_clipboard(GdkDisplay *d);
GdkClipboard *gdk_display_get_primary_clipboard(GdkDisplay *d);
GdkMonitor *gdk_display_get_monitor_at_surface(GdkDisplay *d, GdkSurface *s);
int gdk_monitor_get_width_mm(GdkMonitor *m);
char *gtk_css_section_to_string(const GtkCssSection *s);
void gtk_file_dialog_set_initial_file(GtkFileDialog *d, GFile *f);
void gtk_file_filter_add_mime_type(GtkFileFilter *f, const char *type);

GtkBitset *gtk_bitset_new_empty(void);
gboolean gtk_bitset_add(GtkBitset *b, guint v);
gboolean gtk_bitset_remove(GtkBitset *b, guint v);
void gtk_bitset_remove_all(GtkBitset *b);
gboolean gtk_bitset_is_empty(const GtkBitset *b);
guint gtk_bitset_get_minimum(const GtkBitset *b);
void gtk_list_item_set_activatable(GtkListItem *i, gboolean on);
void gtk_list_item_set_focusable(GtkListItem *i, gboolean on);
void gtk_list_item_set_selectable(GtkListItem *i, gboolean on);
GtkSelectionModel *gtk_list_view_get_model(GtkListView *w);
void gtk_list_view_set_model(GtkListView *w, GtkSelectionModel *m);
void gtk_list_view_set_factory(GtkListView *w, GtkListItemFactory *f);
GListModel *gtk_single_selection_get_model(GtkSingleSelection *s);
GtkSliceListModel *gtk_slice_list_model_new(GListModel *m, guint offset,
                                            guint size);
guint gtk_slice_list_model_get_offset(GtkSliceListModel *m);
void gtk_slice_list_model_set_offset(GtkSliceListModel *m, guint offset);
void gtk_slice_list_model_set_size(GtkSliceListModel *m, guint size);
GtkTreeListModel *gtk_tree_list_model_new(GListModel *root,
                                          gboolean passthrough,
                                          gboolean autoexpand,
                                          GtkTreeListModelCreateModelFunc f,
                                          gpointer data, GDestroyNotify d);
GListModel *gtk_tree_list_model_get_model(GtkTreeListModel *m);
guint gtk_tree_list_row_get_depth(GtkTreeListRow *r);
guint gtk_tree_list_row_get_position(GtkTreeListRow *r);
gpointer gtk_tree_list_row_get_item(GtkTreeListRow *r);
GtkTreeListRow *gtk_tree_list_row_get_parent(GtkTreeListRow *r);
gboolean gtk_tree_list_row_is_expandable(GtkTreeListRow *r);
gboolean gtk_tree_list_row_get_expanded(GtkTreeListRow *r);
void gtk_tree_list_row_set_expanded(GtkTreeListRow *r, gboolean on);
GtkWidget *gtk_tree_expander_new(void);
GtkWidget *gtk_tree_expander_get_child(GtkTreeExpander *w);
void gtk_tree_expander_set_child(GtkTreeExpander *w, GtkWidget *c);
void gtk_tree_expander_set_list_row(GtkTreeExpander *w, GtkTreeListRow *r);

G_DEFINE_AUTOPTR_CLEANUP_FUNC(GtkWidget, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GtkBox, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GtkApplication, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GtkTreeListRow, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GtkFileFilter, g_object_unref)

G_END_DECLS

#include "gui_main.h"
#include "../res/resource.h"
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <uxtheme.h>

#define GUI_CLASS_NAME L"VMetaMainWindow"
#define GUI_WINDOW_TITLE L"Media Metadata Editor"
#define GUI_DEFAULT_WIDTH (940)
#define GUI_DEFAULT_HEIGHT (680)
#define GUI_MIN_WIDTH (640)
#define GUI_MIN_HEIGHT (400)
#define GUI_MARGIN (8)
#define GUI_CONTROL_HEIGHT (24)
#define GUI_LABEL_WIDTH (38)
#define GUI_COMBO_WIDTH (110)
#define GUI_COMBO_LIST_HEIGHT (220)
#define GUI_BUTTON_WIDTH (86)
#define GUI_STATUS_HEIGHT (22)
#define GUI_LABEL_TEXT_OFFSET (4)
#define GUI_VALUE_LABEL_EXTRA (8)
#define GUI_EDIT_MIN_WIDTH (40)
#define GUI_PATH_BUFFER_CHARS (32768u)
#define GUI_SMALL_ICON_SIZE (16)
#define GUI_FONT_HEIGHT (-14)
#define GUI_BASE_DPI (96)
#define GUI_REGISTRY_KEY L"Software\\VideoMetadataEditor"
#define GUI_REGISTRY_DARK_VALUE L"DarkMode"
#define GUI_COMBO_ITEM_HEIGHT (20)
#define GUI_BUTTON_RADIUS (6)
#define GUI_BUTTON_TEXT_MAX (64)
#define GUI_TREE_TEXT_MAX (4096u)
#define GUI_DWMWA_USE_IMMERSIVE_DARK_MODE (20u)
#define GUI_TREE_SUBCLASS_ID (1u)
#define GUI_EDIT_SUBCLASS_ID (2u)
#define GUI_ACCEL_COUNT (4u)
#define GUI_INDENT_CHARS (2u)
#define GUI_INITIAL_CONTROL_SIZE (10)
#define GUI_SIDE_COUNT (2)
#define GUI_PANEL_BUTTON_COUNT (3)
#define GUI_PANEL_BUTTON_GAPS (4)
#define GUI_FOCUS_INSET (2)
#define GUI_COMBO_TEXT_INSET (4)
#define GUI_KEY_DOWN_MASK (0x8000)
#define GUI_MIN_ARG_COUNT (2)
#define GUI_BUTTON_TEXT_COLOR RGB(255, 255, 255)

#define IDC_TREE (100)
#define IDC_KEY_COMBO (101)
#define IDC_VALUE_EDIT (102)
#define IDC_SET_BUTTON (103)
#define IDC_REMOVE_BUTTON (104)
#define IDC_STATUS (105)
#define IDC_OPEN_BUTTON (106)
#define IDC_THEME_BUTTON (107)
#define IDM_OPEN (200)
#define IDM_RELOAD (201)
#define IDM_THEME (202)
#define IDM_ABOUT (203)
#define IDM_COPY_LINE (204)
#define IDM_COPY_SUBTREE (205)
#define IDM_EXPAND_ALL (206)
#define IDM_COLLAPSE_ALL (207)

typedef struct
{
    COLORREF window_color;
    COLORREF field_color;
    COLORREF text_color;
    COLORREF muted_color;
    COLORREF accent_color;
    COLORREF accent_down_color;
    COLORREF secondary_color;
    COLORREF tree_line_color;
} gui_palette_t;

static const gui_palette_t g_dark_palette =
{
    RGB(20, 22, 28), RGB(30, 33, 42), RGB(230, 233, 240), RGB(150, 158, 175),
    RGB(91, 140, 255), RGB(66, 105, 200), RGB(58, 63, 78), RGB(70, 76, 92),
};

static const gui_palette_t g_light_palette =
{
    RGB(243, 244, 247), RGB(255, 255, 255), RGB(28, 32, 40), RGB(96, 104, 120),
    RGB(59, 111, 224), RGB(41, 84, 180), RGB(108, 117, 136), RGB(200, 205, 214),
};

typedef struct
{
    HWND h_main;
    HWND h_tree;
    HWND h_open_button;
    HWND h_key_label;
    HWND h_key_combo;
    HWND h_value_label;
    HWND h_value_edit;
    HWND h_set_button;
    HWND h_remove_button;
    HWND h_theme_button;
    HWND h_status;
    HFONT h_font;
    HBRUSH h_window_brush;
    HBRUSH h_field_brush;
    HACCEL h_accel;
    const gui_palette_t * p_palette;
    bool dark_mode;
    uint32_t dpi;
    wchar_t * p_path;
    const format_ops_t * p_ops;
    tag_set_t tags;
} gui_state_t;

static int32_t gui_scale(const gui_state_t * p_state, int32_t value)
{
    int32_t scaled = 0;

    scaled = MulDiv(value, (int)p_state->dpi, GUI_BASE_DPI);

    return scaled;
}

static bool gui_load_theme_preference(void)
{
    bool dark_mode = true;
    DWORD value = 1u;
    DWORD value_size = 0u;

    value_size = sizeof(value);
    if (ERROR_SUCCESS == RegGetValueW(HKEY_CURRENT_USER, GUI_REGISTRY_KEY, GUI_REGISTRY_DARK_VALUE, RRF_RT_REG_DWORD, NULL, &value, &value_size))
    {
        dark_mode = (0u != value);
    }

    return dark_mode;
}

static void gui_save_theme_preference(bool dark_mode)
{
    HKEY h_key = NULL;
    DWORD value = 0u;

    if (ERROR_SUCCESS != RegCreateKeyExW(HKEY_CURRENT_USER, GUI_REGISTRY_KEY, 0u, NULL, 0u, KEY_SET_VALUE, NULL, &h_key, NULL))
    {
        return;
    }
    value = (true == dark_mode) ? 1u : 0u;
    RegSetValueExW(h_key, GUI_REGISTRY_DARK_VALUE, 0u, REG_DWORD, (const BYTE *)&value, sizeof(value));
    RegCloseKey(h_key);
}

static void gui_apply_theme(gui_state_t * p_state)
{
    HBRUSH h_old_window = NULL;
    HBRUSH h_old_field = NULL;
    BOOL dark_flag = FALSE;

    p_state->p_palette = (true == p_state->dark_mode) ? &g_dark_palette : &g_light_palette;
    h_old_window = p_state->h_window_brush;
    h_old_field = p_state->h_field_brush;
    p_state->h_window_brush = CreateSolidBrush(p_state->p_palette->window_color);
    p_state->h_field_brush = CreateSolidBrush(p_state->p_palette->field_color);
    if ((NULL == p_state->h_window_brush) || (NULL == p_state->h_field_brush))
    {
        p_state->h_window_brush = (NULL != p_state->h_window_brush) ? p_state->h_window_brush : h_old_window;
        p_state->h_field_brush = (NULL != p_state->h_field_brush) ? p_state->h_field_brush : h_old_field;

        return;
    }
    SetClassLongPtrW(p_state->h_main, GCLP_HBRBACKGROUND, (LONG_PTR)(uintptr_t)p_state->h_window_brush);
    if (NULL != h_old_window)
    {
        DeleteObject(h_old_window);
    }
    if (NULL != h_old_field)
    {
        DeleteObject(h_old_field);
    }
    dark_flag = (true == p_state->dark_mode) ? TRUE : FALSE;
    DwmSetWindowAttribute(p_state->h_main, GUI_DWMWA_USE_IMMERSIVE_DARK_MODE, &dark_flag, sizeof(dark_flag));
    SendMessageW(p_state->h_tree, TVM_SETBKCOLOR, 0u, (LPARAM)p_state->p_palette->field_color);
    SendMessageW(p_state->h_tree, TVM_SETTEXTCOLOR, 0u, (LPARAM)p_state->p_palette->text_color);
    SendMessageW(p_state->h_tree, TVM_SETLINECOLOR, 0u, (LPARAM)p_state->p_palette->tree_line_color);
    SetWindowTheme(p_state->h_tree, (true == p_state->dark_mode) ? L"DarkMode_Explorer" : L"Explorer", NULL);
    SetWindowTextW(p_state->h_theme_button, (true == p_state->dark_mode) ? L"Light" : L"Dark");
    RedrawWindow(p_state->h_main, NULL, NULL, RDW_ERASE | RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
}

static gui_state_t * gui_state_from_window(HWND h_window)
{
    gui_state_t * p_state = NULL;

    p_state = (gui_state_t *)(uintptr_t)GetWindowLongPtrW(h_window, GWLP_USERDATA);

    return p_state;
}

static void gui_set_status(gui_state_t * p_state, const wchar_t * p_text)
{
    if (NULL != p_state->h_status)
    {
        SetWindowTextW(p_state->h_status, p_text);
    }
}

static void gui_error_box(gui_state_t * p_state, const wchar_t * p_text)
{
    MessageBoxW(p_state->h_main, p_text, GUI_WINDOW_TITLE, MB_OK | MB_ICONERROR);
}

static bool gui_create_font(gui_state_t * p_state)
{
    HFONT h_new_font = NULL;

    h_new_font = CreateFontW(gui_scale(p_state, GUI_FONT_HEIGHT), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    if (NULL == h_new_font)
    {
        h_new_font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    }
    if ((NULL != p_state->h_font) && ((HFONT)GetStockObject(DEFAULT_GUI_FONT) != p_state->h_font))
    {
        DeleteObject(p_state->h_font);
    }
    p_state->h_font = h_new_font;

    return (NULL != h_new_font);
}

static void gui_apply_font(const gui_state_t * p_state)
{
    HWND h_child = NULL;

    h_child = GetWindow(p_state->h_main, GW_CHILD);
    while (NULL != h_child)
    {
        SendMessageW(h_child, WM_SETFONT, (WPARAM)p_state->h_font, TRUE);
        h_child = GetWindow(h_child, GW_HWNDNEXT);
    }
}

static HWND gui_make_control(gui_state_t * p_state, const wchar_t * p_class_name, const wchar_t * p_text)
{
    HWND h_control = NULL;
    DWORD style = WS_CHILD | WS_VISIBLE;

    if (true == str_equals(p_class_name, WC_TREEVIEWW))
    {
        style |= TVS_HASLINES | TVS_LINESATROOT | TVS_HASBUTTONS | TVS_SHOWSELALWAYS | WS_TABSTOP;
    }
    if (true == str_equals(p_class_name, L"COMBOBOX"))
    {
        style |= CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS | WS_VSCROLL | WS_TABSTOP;
    }
    if (true == str_equals(p_class_name, L"EDIT"))
    {
        style |= ES_AUTOHSCROLL | WS_TABSTOP;
    }
    if (true == str_equals(p_class_name, L"BUTTON"))
    {
        style |= BS_OWNERDRAW | WS_TABSTOP;
    }
    h_control = CreateWindowExW(0u, p_class_name, p_text, style, 0, 0, GUI_INITIAL_CONTROL_SIZE, GUI_INITIAL_CONTROL_SIZE, p_state->h_main, NULL, GetModuleHandleW(NULL), NULL);
    if (NULL != h_control)
    {
        SendMessageW(h_control, WM_SETFONT, (WPARAM)p_state->h_font, TRUE);
    }

    return h_control;
}

static void gui_assign_control_id(HWND h_control, int32_t control_id)
{
    if (NULL != h_control)
    {
        SetWindowLongPtrW(h_control, GWLP_ID, (LONG_PTR)control_id);
    }
}

static const meta_key_t * gui_selected_key(const gui_state_t * p_state)
{
    const meta_key_t * p_key = NULL;
    LRESULT selection = 0;
    LRESULT key_index = 0;

    selection = SendMessageW(p_state->h_key_combo, CB_GETCURSEL, 0u, 0);
    if (CB_ERR == selection)
    {
        goto cleanup;
    }
    key_index = SendMessageW(p_state->h_key_combo, CB_GETITEMDATA, (WPARAM)selection, 0);
    if (CB_ERR == key_index)
    {
        goto cleanup;
    }
    p_key = meta_key_at((uint32_t)key_index);

cleanup:

    return p_key;
}

static void gui_fill_key_combo(gui_state_t * p_state)
{
    uint32_t index = 0u;
    uint32_t mask = META_FORMAT_ALL;
    const meta_key_t * p_key = NULL;
    const meta_key_t * p_previous = NULL;
    LRESULT item = 0;
    LRESULT select = 0;

    p_previous = gui_selected_key(p_state);
    if (NULL != p_state->p_ops)
    {
        mask = p_state->p_ops->key_mask;
    }
    SendMessageW(p_state->h_key_combo, CB_RESETCONTENT, 0u, 0);
    for (index = 0u; index < meta_key_count(); index++)
    {
        p_key = meta_key_at(index);
        if (0u == (p_key->formats & mask))
        {
            continue;
        }
        item = SendMessageW(p_state->h_key_combo, CB_ADDSTRING, 0u, (LPARAM)p_key->p_name);
        if (0 <= item)
        {
            SendMessageW(p_state->h_key_combo, CB_SETITEMDATA, (WPARAM)item, (LPARAM)index);
            if (p_key == p_previous)
            {
                select = item;
            }
        }
    }
    SendMessageW(p_state->h_key_combo, CB_SETCURSEL, (WPARAM)select, 0);
}

static bool gui_create_children(gui_state_t * p_state)
{
    bool ok = false;

    if (false == gui_create_font(p_state))
    {
        goto cleanup;
    }
    p_state->h_tree = gui_make_control(p_state, WC_TREEVIEWW, L"");
    p_state->h_open_button = gui_make_control(p_state, L"BUTTON", L"Open...");
    p_state->h_key_label = gui_make_control(p_state, L"STATIC", L"Key:");
    p_state->h_key_combo = gui_make_control(p_state, L"COMBOBOX", L"");
    p_state->h_value_label = gui_make_control(p_state, L"STATIC", L"Value:");
    p_state->h_value_edit = gui_make_control(p_state, L"EDIT", L"");
    p_state->h_set_button = gui_make_control(p_state, L"BUTTON", L"Set");
    p_state->h_remove_button = gui_make_control(p_state, L"BUTTON", L"Remove");
    p_state->h_theme_button = gui_make_control(p_state, L"BUTTON", L"Light");
    p_state->h_status = gui_make_control(p_state, L"STATIC", L"Open a media file (Ctrl+O) or drop one onto the window. F1 lists shortcuts.");
    if ((NULL == p_state->h_tree) || (NULL == p_state->h_key_combo) || (NULL == p_state->h_value_edit) || (NULL == p_state->h_set_button) || (NULL == p_state->h_remove_button) || (NULL == p_state->h_status))
    {
        goto cleanup;
    }
    gui_assign_control_id(p_state->h_tree, IDC_TREE);
    gui_assign_control_id(p_state->h_open_button, IDC_OPEN_BUTTON);
    gui_assign_control_id(p_state->h_key_combo, IDC_KEY_COMBO);
    gui_assign_control_id(p_state->h_value_edit, IDC_VALUE_EDIT);
    gui_assign_control_id(p_state->h_set_button, IDC_SET_BUTTON);
    gui_assign_control_id(p_state->h_remove_button, IDC_REMOVE_BUTTON);
    gui_assign_control_id(p_state->h_theme_button, IDC_THEME_BUTTON);
    gui_assign_control_id(p_state->h_status, IDC_STATUS);
    gui_fill_key_combo(p_state);
    ok = true;

cleanup:

    return ok;
}

static void gui_layout(gui_state_t * p_state)
{
    RECT client = { 0 };
    int32_t panel_top = 0;
    int32_t status_top = 0;
    int32_t cursor_x = 0;
    int32_t buttons_width = 0;
    int32_t edit_width = 0;
    int32_t margin = 0;
    int32_t control_height = 0;
    int32_t button_width = 0;
    int32_t label_width = 0;

    if (0 == GetClientRect(p_state->h_main, &client))
    {
        return;
    }
    margin = gui_scale(p_state, GUI_MARGIN);
    control_height = gui_scale(p_state, GUI_CONTROL_HEIGHT);
    button_width = gui_scale(p_state, GUI_BUTTON_WIDTH);
    label_width = gui_scale(p_state, GUI_LABEL_WIDTH);
    status_top = client.bottom - gui_scale(p_state, GUI_STATUS_HEIGHT);
    panel_top = status_top - control_height - margin;
    MoveWindow(p_state->h_tree, margin, margin, client.right - (GUI_SIDE_COUNT * margin), panel_top - (GUI_SIDE_COUNT * margin), TRUE);
    cursor_x = margin;
    MoveWindow(p_state->h_open_button, cursor_x, panel_top, button_width, control_height, TRUE);
    cursor_x += button_width + (GUI_SIDE_COUNT * margin);
    MoveWindow(p_state->h_key_label, cursor_x, panel_top + gui_scale(p_state, GUI_LABEL_TEXT_OFFSET), label_width, control_height, TRUE);
    cursor_x += label_width;
    MoveWindow(p_state->h_key_combo, cursor_x, panel_top, gui_scale(p_state, GUI_COMBO_WIDTH), gui_scale(p_state, GUI_COMBO_LIST_HEIGHT), TRUE);
    cursor_x += gui_scale(p_state, GUI_COMBO_WIDTH) + margin;
    MoveWindow(p_state->h_value_label, cursor_x, panel_top + gui_scale(p_state, GUI_LABEL_TEXT_OFFSET), label_width + gui_scale(p_state, GUI_VALUE_LABEL_EXTRA), control_height, TRUE);
    cursor_x += label_width + gui_scale(p_state, GUI_VALUE_LABEL_EXTRA);
    buttons_width = (GUI_PANEL_BUTTON_COUNT * button_width) + (GUI_PANEL_BUTTON_GAPS * margin);
    edit_width = client.right - cursor_x - buttons_width - margin;
    if (gui_scale(p_state, GUI_EDIT_MIN_WIDTH) > edit_width)
    {
        edit_width = gui_scale(p_state, GUI_EDIT_MIN_WIDTH);
    }
    MoveWindow(p_state->h_value_edit, cursor_x, panel_top, edit_width, control_height, TRUE);
    cursor_x += edit_width + margin;
    MoveWindow(p_state->h_set_button, cursor_x, panel_top, button_width, control_height, TRUE);
    cursor_x += button_width + margin;
    MoveWindow(p_state->h_remove_button, cursor_x, panel_top, button_width, control_height, TRUE);
    cursor_x += button_width + margin;
    MoveWindow(p_state->h_theme_button, cursor_x, panel_top, button_width, control_height, TRUE);
    MoveWindow(p_state->h_status, margin, status_top, client.right - (GUI_SIDE_COUNT * margin), gui_scale(p_state, GUI_STATUS_HEIGHT), TRUE);
}

static HTREEITEM gui_tree_insert(HWND h_tree, HTREEITEM h_parent, const doc_node_t * p_node)
{
    TVINSERTSTRUCTW insert = { 0 };
    HTREEITEM h_item = NULL;
    const doc_node_t * p_child = NULL;

    insert.hParent = h_parent;
    insert.hInsertAfter = TVI_LAST;
    insert.item.mask = TVIF_TEXT;
    insert.item.pszText = p_node->p_text;
    h_item = (HTREEITEM)SendMessageW(h_tree, TVM_INSERTITEMW, 0u, (LPARAM)&insert);
    if (NULL == h_item)
    {
        goto cleanup;
    }
    for (p_child = p_node->p_first_child; NULL != p_child; p_child = p_child->p_next_sibling)
    {
        gui_tree_insert(h_tree, h_item, p_child);
    }

cleanup:

    return h_item;
}

static void gui_add_tag_summary(gui_state_t * p_state, doc_node_t * p_root)
{
    doc_node_t * p_summary = NULL;
    str_builder_t builder = { 0 };
    uint32_t index = 0u;
    const meta_key_t * p_key = NULL;
    const wchar_t * p_value = NULL;

    p_summary = doc_node_add(p_root, L"Metadata values (editable below)");
    if (NULL == p_summary)
    {
        return;
    }
    for (index = 0u; index < meta_key_count(); index++)
    {
        p_key = meta_key_at(index);
        if (0u == (p_key->formats & p_state->p_ops->key_mask))
        {
            continue;
        }
        sb_text(&builder, p_key->p_name);
        sb_text(&builder, L": ");
        p_value = tag_set_get(&p_state->tags, p_key);
        if (NULL != p_value)
        {
            sb_text(&builder, L"\"");
            sb_text(&builder, p_value);
            sb_text(&builder, L"\"");
        }
        else
        {
            sb_text(&builder, L"(not set)");
        }
        doc_node_adopt(p_summary, sb_take(&builder));
    }
}

static void gui_sync_value(gui_state_t * p_state)
{
    const meta_key_t * p_key = NULL;
    const wchar_t * p_value = NULL;

    p_key = gui_selected_key(p_state);
    if (NULL == p_key)
    {
        return;
    }
    p_value = tag_set_get(&p_state->tags, p_key);
    SetWindowTextW(p_state->h_value_edit, (NULL != p_value) ? p_value : L"");
}

static void gui_update_title(gui_state_t * p_state)
{
    str_builder_t builder = { 0 };
    wchar_t * p_title = NULL;

    sb_text(&builder, GUI_WINDOW_TITLE);
    if (NULL != p_state->p_path)
    {
        sb_text(&builder, L" - ");
        sb_text(&builder, p_state->p_path);
    }
    p_title = sb_take(&builder);
    if (NULL != p_title)
    {
        SetWindowTextW(p_state->h_main, p_title);
    }
    mem_free(p_title);
}

static bool gui_load_file(gui_state_t * p_state, const wchar_t * p_path)
{
    bool ok = false;
    file_t input_file = { 0 };
    const format_ops_t * p_ops = NULL;
    doc_node_t * p_root = NULL;
    str_builder_t builder = { 0 };
    HTREEITEM h_root_item = NULL;
    bool file_opened = false;
    const wchar_t * p_unsupported_name = NULL;

    input_file.h_file = INVALID_HANDLE_VALUE;
    if (false == file_open(p_path, false, &input_file))
    {
        gui_error_box(p_state, L"The file could not be opened for reading.");
        goto cleanup;
    }
    file_opened = true;
    p_ops = format_ops(format_detect(&input_file));
    if (NULL == p_ops)
    {
        p_unsupported_name = format_unsupported_name(&input_file);
        if (NULL != p_unsupported_name)
        {
            sb_text(&builder, L"This is actually a ");
            sb_text(&builder, p_unsupported_name);
            sb_text(&builder, L" file, which is not supported (supported: ");
        }
        else
        {
            sb_text(&builder, L"Unrecognized container format (supported: ");
        }
        sb_text(&builder, format_supported_list());
        sb_text(&builder, L").");
        gui_error_box(p_state, builder.p_data);
        goto cleanup;
    }
    sb_text(&builder, p_ops->p_display_name);
    sb_text(&builder, L"  -  ");
    sb_u64(&builder, input_file.size);
    sb_text(&builder, L" bytes");
    sb_bytes_paren(&builder, input_file.size, PLATFORM_BYTES_PER_KIB);
    p_root = doc_node_create(L"");
    if (NULL == p_root)
    {
        goto cleanup;
    }
    mem_free(p_root->p_text);
    p_root->p_text = sb_take(&builder);
    p_state->p_ops = p_ops;
    tag_set_free(&p_state->tags);
    p_ops->read_tags(&input_file, &p_state->tags);
    gui_add_tag_summary(p_state, p_root);
    p_ops->build_tree(&input_file, p_root);
    file_close(&input_file);
    file_opened = false;
    mem_free(p_state->p_path);
    p_state->p_path = str_duplicate(p_path);
    SendMessageW(p_state->h_tree, WM_SETREDRAW, FALSE, 0);
    SendMessageW(p_state->h_tree, TVM_DELETEITEM, 0u, (LPARAM)TVI_ROOT);
    h_root_item = gui_tree_insert(p_state->h_tree, TVI_ROOT, p_root);
    if (NULL != h_root_item)
    {
        SendMessageW(p_state->h_tree, TVM_EXPAND, TVE_EXPAND, (LPARAM)h_root_item);
        SendMessageW(p_state->h_tree, TVM_EXPAND, TVE_EXPAND, SendMessageW(p_state->h_tree, TVM_GETNEXTITEM, TVGN_CHILD, (LPARAM)h_root_item));
    }
    SendMessageW(p_state->h_tree, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(p_state->h_tree, NULL, TRUE);
    gui_fill_key_combo(p_state);
    gui_sync_value(p_state);
    gui_update_title(p_state);
    sb_text(&builder, L"Loaded: ");
    sb_text(&builder, p_path);
    gui_set_status(p_state, builder.p_data);
    ok = true;

cleanup:
    if (true == file_opened)
    {
        file_close(&input_file);
    }
    doc_free(p_root);
    sb_free(&builder);

    return ok;
}

static const wchar_t * gui_last_line(const wchar_t * p_text)
{
    const wchar_t * p_line = NULL;
    uint64_t index = 0u;
    uint64_t length = 0u;

    if (NULL == p_text)
    {
        goto cleanup;
    }
    length = str_length(p_text);
    while ((0u != length) && ((L'\r' == p_text[length - 1u]) || (L'\n' == p_text[length - 1u])))
    {
        length--;
    }
    index = length;
    while ((0u != index) && (L'\n' != p_text[index - 1u]))
    {
        index--;
    }
    p_line = &p_text[index];

cleanup:

    return p_line;
}

static bool gui_pick_image(gui_state_t * p_state, wchar_t ** pp_path)
{
    bool ok = false;
    OPENFILENAMEW dialog = { 0 };
    wchar_t * p_buffer = NULL;

    p_buffer = (wchar_t *)mem_alloc(GUI_PATH_BUFFER_CHARS * sizeof(wchar_t));
    if (NULL == p_buffer)
    {
        goto cleanup;
    }
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = p_state->h_main;
    dialog.lpstrTitle = L"Choose a cover image";
    dialog.lpstrFilter = L"Images (*.jpg;*.jpeg;*.png)\0*.jpg;*.jpeg;*.png\0All files (*.*)\0*.*\0";
    dialog.lpstrFile = p_buffer;
    dialog.nMaxFile = GUI_PATH_BUFFER_CHARS;
    dialog.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY;
    if (0 == GetOpenFileNameW(&dialog))
    {
        goto cleanup;
    }
    *pp_path = p_buffer;
    p_buffer = NULL;
    ok = true;

cleanup:
    mem_free(p_buffer);

    return ok;
}

static wchar_t * gui_edit_value(gui_state_t * p_state, const meta_key_t * p_key, bool remove_key)
{
    wchar_t * p_value = NULL;
    int32_t value_length = 0;
    DWORD attributes = 0u;
    bool needs_picker = false;

    value_length = GetWindowTextLengthW(p_state->h_value_edit);
    p_value = (wchar_t *)mem_alloc(((uint64_t)value_length + 1u) * sizeof(wchar_t));
    if (NULL == p_value)
    {
        goto cleanup;
    }
    GetWindowTextW(p_state->h_value_edit, p_value, value_length + 1);
    if (true == remove_key)
    {
        goto cleanup;
    }
    if (META_KIND_IMAGE == p_key->kind)
    {
        attributes = GetFileAttributesW(p_value);
        needs_picker = ((0 == value_length) || (INVALID_FILE_ATTRIBUTES == attributes) || (0u != (attributes & FILE_ATTRIBUTE_DIRECTORY)));
        if (true == needs_picker)
        {
            mem_free(p_value);
            p_value = NULL;
            if (false == gui_pick_image(p_state, &p_value))
            {
                goto cleanup;
            }
            SetWindowTextW(p_state->h_value_edit, p_value);
        }
        goto cleanup;
    }
    if (0 >= value_length)
    {
        gui_error_box(p_state, L"Enter a value, or use Remove to delete the key.");
        mem_free(p_value);
        p_value = NULL;
    }

cleanup:

    return p_value;
}

static void gui_apply_edit(gui_state_t * p_state, bool remove_key)
{
    const meta_key_t * p_key = NULL;
    wchar_t * p_value = NULL;
    edit_item_t item = { 0 };
    edit_request_t request = { 0 };
    str_builder_t capture = { 0 };
    str_builder_t status = { 0 };
    bool ok = false;

    if ((NULL == p_state->p_path) || (NULL == p_state->p_ops))
    {
        gui_set_status(p_state, L"Open a media file first.");
        goto cleanup;
    }
    p_key = gui_selected_key(p_state);
    if (NULL == p_key)
    {
        goto cleanup;
    }
    p_value = gui_edit_value(p_state, p_key, remove_key);
    if (NULL == p_value)
    {
        goto cleanup;
    }
    item.p_key = p_key;
    item.p_value = p_value;
    item.remove = remove_key;
    request.p_items = &item;
    request.count = 1u;
    con_capture_begin(&capture);
    ok = format_check_request(p_state->p_ops, &request);
    if (true == ok)
    {
        ok = p_state->p_ops->edit(p_state->p_path, &request);
    }
    con_capture_end();
    if (false == ok)
    {
        gui_error_box(p_state, (NULL != capture.p_data) ? capture.p_data : L"The edit failed.");
        goto cleanup;
    }
    gui_load_file(p_state, p_state->p_path);
    sb_text(&status, (true == remove_key) ? L"Removed " : L"Set ");
    sb_text(&status, p_key->p_name);
    sb_text(&status, L". ");
    sb_text(&status, gui_last_line(capture.p_data));
    gui_set_status(p_state, status.p_data);

cleanup:
    con_capture_end();
    sb_free(&capture);
    sb_free(&status);
    mem_free(p_value);
}

static void gui_open_dialog(gui_state_t * p_state)
{
    OPENFILENAMEW dialog = { 0 };
    wchar_t * p_buffer = NULL;

    p_buffer = (wchar_t *)mem_alloc(GUI_PATH_BUFFER_CHARS * sizeof(wchar_t));
    if (NULL == p_buffer)
    {
        goto cleanup;
    }
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = p_state->h_main;
    dialog.lpstrFilter = L"Media files (*.mp4;*.m4v;*.m4a;*.mov;*.3gp;*.avi;*.mkv;*.webm;*.wav;*.flac)\0*.mp4;*.m4v;*.m4a;*.mov;*.3gp;*.avi;*.mkv;*.webm;*.wav;*.flac\0All files (*.*)\0*.*\0";
    dialog.lpstrFile = p_buffer;
    dialog.nMaxFile = GUI_PATH_BUFFER_CHARS;
    dialog.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY;
    if (0 == GetOpenFileNameW(&dialog))
    {
        goto cleanup;
    }
    gui_load_file(p_state, p_buffer);

cleanup:
    mem_free(p_buffer);
}

static void gui_on_drop(gui_state_t * p_state, HDROP h_drop)
{
    wchar_t * p_buffer = NULL;
    UINT copied = 0u;

    p_buffer = (wchar_t *)mem_alloc(GUI_PATH_BUFFER_CHARS * sizeof(wchar_t));
    if (NULL == p_buffer)
    {
        goto cleanup;
    }
    copied = DragQueryFileW(h_drop, 0u, p_buffer, GUI_PATH_BUFFER_CHARS);
    if (0u != copied)
    {
        gui_load_file(p_state, p_buffer);
    }

cleanup:
    DragFinish(h_drop);
    mem_free(p_buffer);
}

static void gui_copy_text(const wchar_t * p_text)
{
    HGLOBAL h_memory = NULL;
    wchar_t * p_locked = NULL;
    uint64_t length = 0u;

    if (NULL == p_text)
    {
        return;
    }
    length = str_length(p_text);
    h_memory = GlobalAlloc(GMEM_MOVEABLE, (SIZE_T)((length + 1u) * sizeof(wchar_t)));
    if (NULL == h_memory)
    {
        return;
    }
    p_locked = (wchar_t *)GlobalLock(h_memory);
    if (NULL == p_locked)
    {
        GlobalFree(h_memory);

        return;
    }
    mem_copy(p_locked, p_text, length * sizeof(wchar_t));
    p_locked[length] = L'\0';
    GlobalUnlock(h_memory);
    if (0 == OpenClipboard(NULL))
    {
        GlobalFree(h_memory);

        return;
    }
    EmptyClipboard();
    if (NULL == SetClipboardData(CF_UNICODETEXT, h_memory))
    {
        GlobalFree(h_memory);
    }
    CloseClipboard();
}

static bool gui_tree_item_text(HWND h_tree, HTREEITEM h_item, wchar_t * p_buffer)
{
    TVITEMW item = { 0 };

    item.mask = TVIF_TEXT;
    item.hItem = h_item;
    item.pszText = p_buffer;
    item.cchTextMax = GUI_TREE_TEXT_MAX;
    p_buffer[0] = L'\0';

    return (0 != SendMessageW(h_tree, TVM_GETITEMW, 0u, (LPARAM)&item));
}

typedef struct
{
    HWND h_tree;
    str_builder_t * p_out;
    wchar_t * p_buffer;
} gui_subtree_t;

static void gui_collect_subtree(gui_subtree_t * p_walk, HTREEITEM h_item, uint32_t depth)
{
    HTREEITEM h_child = NULL;
    uint32_t index = 0u;

    if (false == gui_tree_item_text(p_walk->h_tree, h_item, p_walk->p_buffer))
    {
        return;
    }
    for (index = 0u; index < (depth * GUI_INDENT_CHARS); index++)
    {
        sb_char(p_walk->p_out, L' ');
    }
    sb_text(p_walk->p_out, p_walk->p_buffer);
    sb_text(p_walk->p_out, L"\r\n");
    h_child = (HTREEITEM)SendMessageW(p_walk->h_tree, TVM_GETNEXTITEM, TVGN_CHILD, (LPARAM)h_item);
    while (NULL != h_child)
    {
        gui_collect_subtree(p_walk, h_child, depth + 1u);
        h_child = (HTREEITEM)SendMessageW(p_walk->h_tree, TVM_GETNEXTITEM, TVGN_NEXT, (LPARAM)h_child);
    }
}

static void gui_copy_tree_selection(gui_state_t * p_state, bool whole_subtree)
{
    HTREEITEM h_item = NULL;
    str_builder_t text = { 0 };
    gui_subtree_t walk = { 0 };
    wchar_t * p_buffer = NULL;

    h_item = (HTREEITEM)SendMessageW(p_state->h_tree, TVM_GETNEXTITEM, TVGN_CARET, 0);
    if (NULL == h_item)
    {
        goto cleanup;
    }
    p_buffer = (wchar_t *)mem_alloc(GUI_TREE_TEXT_MAX * sizeof(wchar_t));
    if (NULL == p_buffer)
    {
        goto cleanup;
    }
    if (true == whole_subtree)
    {
        walk.h_tree = p_state->h_tree;
        walk.p_out = &text;
        walk.p_buffer = p_buffer;
        gui_collect_subtree(&walk, h_item, 0u);
        gui_copy_text(text.p_data);
        gui_set_status(p_state, L"Copied the selected subtree to the clipboard.");
    }
    else
    {
        if (true == gui_tree_item_text(p_state->h_tree, h_item, p_buffer))
        {
            gui_copy_text(p_buffer);
            gui_set_status(p_state, L"Copied the selected line to the clipboard.");
        }
    }

cleanup:
    sb_free(&text);
    mem_free(p_buffer);
}

static void gui_expand_all(HWND h_tree, HTREEITEM h_item, bool expand)
{
    HTREEITEM h_child = NULL;

    while (NULL != h_item)
    {
        h_child = (HTREEITEM)SendMessageW(h_tree, TVM_GETNEXTITEM, TVGN_CHILD, (LPARAM)h_item);
        if (NULL != h_child)
        {
            gui_expand_all(h_tree, h_child, expand);
            SendMessageW(h_tree, TVM_EXPAND, (true == expand) ? TVE_EXPAND : TVE_COLLAPSE, (LPARAM)h_item);
        }
        h_item = (HTREEITEM)SendMessageW(h_tree, TVM_GETNEXTITEM, TVGN_NEXT, (LPARAM)h_item);
    }
}

static void gui_tree_context_menu(gui_state_t * p_state, int32_t screen_x, int32_t screen_y)
{
    HMENU h_menu = NULL;
    TVHITTESTINFO hit = { 0 };
    POINT point = { 0 };
    RECT tree_rect = { 0 };

    if ((-1 == screen_x) && (-1 == screen_y))
    {
        GetWindowRect(p_state->h_tree, &tree_rect);
        screen_x = tree_rect.left + gui_scale(p_state, GUI_MARGIN);
        screen_y = tree_rect.top + gui_scale(p_state, GUI_MARGIN);
    }
    else
    {
        point.x = screen_x;
        point.y = screen_y;
        ScreenToClient(p_state->h_tree, &point);
        hit.pt = point;
        SendMessageW(p_state->h_tree, TVM_HITTEST, 0u, (LPARAM)&hit);
        if (NULL != hit.hItem)
        {
            SendMessageW(p_state->h_tree, TVM_SELECTITEM, TVGN_CARET, (LPARAM)hit.hItem);
        }
    }
    h_menu = CreatePopupMenu();
    if (NULL == h_menu)
    {
        return;
    }
    AppendMenuW(h_menu, MF_STRING, IDM_COPY_LINE, L"Copy line\tCtrl+C");
    AppendMenuW(h_menu, MF_STRING, IDM_COPY_SUBTREE, L"Copy subtree\tCtrl+Shift+C");
    AppendMenuW(h_menu, MF_SEPARATOR, 0u, NULL);
    AppendMenuW(h_menu, MF_STRING, IDM_EXPAND_ALL, L"Expand all");
    AppendMenuW(h_menu, MF_STRING, IDM_COLLAPSE_ALL, L"Collapse all");
    AppendMenuW(h_menu, MF_SEPARATOR, 0u, NULL);
    AppendMenuW(h_menu, MF_STRING, IDM_RELOAD, L"Reload file\tF5");
    TrackPopupMenu(h_menu, TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RIGHTBUTTON, screen_x, screen_y, 0, p_state->h_main, NULL);
    DestroyMenu(h_menu);
}

static void gui_show_about(gui_state_t * p_state)
{
    str_builder_t text = { 0 };

    sb_text(&text, GUI_WINDOW_TITLE);
    sb_text(&text, L"\nWin32-only metadata viewer/editor, no C runtime.\n\nSupported: ");
    sb_text(&text, format_supported_list());
    sb_text(&text, L"\n\nShortcuts:\n  Ctrl+O   open a file\n  F5       reload the current file\n  Enter    apply Set from the Value box\n  Tab      move between controls\n  Ctrl+T   toggle light/dark theme\n  Ctrl+C   copy the selected tree line (Ctrl+Shift+C: subtree)\n  F1       this text");
    MessageBoxW(p_state->h_main, text.p_data, GUI_WINDOW_TITLE, MB_OK | MB_ICONINFORMATION);
    sb_free(&text);
}

static void gui_on_command(gui_state_t * p_state, uint32_t command_id)
{
    HTREEITEM h_root = NULL;

    switch (command_id)
    {
        case IDC_OPEN_BUTTON:
        case IDM_OPEN:
            gui_open_dialog(p_state);
            break;
        case IDC_SET_BUTTON:
            gui_apply_edit(p_state, false);
            break;
        case IDC_REMOVE_BUTTON:
            gui_apply_edit(p_state, true);
            break;
        case IDC_THEME_BUTTON:
        case IDM_THEME:
            p_state->dark_mode = (false == p_state->dark_mode);
            gui_save_theme_preference(p_state->dark_mode);
            gui_apply_theme(p_state);
            break;
        case IDM_RELOAD:
            if (NULL != p_state->p_path)
            {
                gui_load_file(p_state, p_state->p_path);
            }
            break;
        case IDM_ABOUT:
            gui_show_about(p_state);
            break;
        case IDM_COPY_LINE:
            gui_copy_tree_selection(p_state, false);
            break;
        case IDM_COPY_SUBTREE:
            gui_copy_tree_selection(p_state, true);
            break;
        case IDM_EXPAND_ALL:
        case IDM_COLLAPSE_ALL:
            h_root = (HTREEITEM)SendMessageW(p_state->h_tree, TVM_GETNEXTITEM, TVGN_ROOT, 0);
            SendMessageW(p_state->h_tree, WM_SETREDRAW, FALSE, 0);
            gui_expand_all(p_state->h_tree, h_root, (IDM_EXPAND_ALL == command_id));
            SendMessageW(p_state->h_tree, WM_SETREDRAW, TRUE, 0);
            InvalidateRect(p_state->h_tree, NULL, TRUE);
            break;
        default:
            break;
    }
}

static void gui_draw_button(gui_state_t * p_state, const DRAWITEMSTRUCT * p_draw)
{
    HBRUSH h_fill = NULL;
    COLORREF fill_color = 0u;
    wchar_t * p_text = NULL;
    RECT text_rect = { 0 };

    fill_color = (IDC_SET_BUTTON == p_draw->CtlID) ? p_state->p_palette->accent_color : p_state->p_palette->secondary_color;
    if (0u != (p_draw->itemState & ODS_SELECTED))
    {
        fill_color = p_state->p_palette->accent_down_color;
    }
    FillRect(p_draw->hDC, &p_draw->rcItem, p_state->h_window_brush);
    h_fill = CreateSolidBrush(fill_color);
    if (NULL == h_fill)
    {
        return;
    }
    SelectObject(p_draw->hDC, h_fill);
    SelectObject(p_draw->hDC, GetStockObject(NULL_PEN));
    RoundRect(p_draw->hDC, p_draw->rcItem.left, p_draw->rcItem.top, p_draw->rcItem.right + 1, p_draw->rcItem.bottom + 1, gui_scale(p_state, GUI_BUTTON_RADIUS), gui_scale(p_state, GUI_BUTTON_RADIUS));
    p_text = (wchar_t *)mem_alloc(GUI_BUTTON_TEXT_MAX * sizeof(wchar_t));
    if (NULL != p_text)
    {
        GetWindowTextW(p_draw->hwndItem, p_text, GUI_BUTTON_TEXT_MAX);
        SetBkMode(p_draw->hDC, TRANSPARENT);
        SetTextColor(p_draw->hDC, GUI_BUTTON_TEXT_COLOR);
        text_rect = p_draw->rcItem;
        DrawTextW(p_draw->hDC, p_text, -1, &text_rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        if (0u != (p_draw->itemState & ODS_FOCUS))
        {
            InflateRect(&text_rect, -gui_scale(p_state, GUI_FOCUS_INSET), -gui_scale(p_state, GUI_FOCUS_INSET));
            DrawFocusRect(p_draw->hDC, &text_rect);
        }
    }
    mem_free(p_text);
    DeleteObject(h_fill);
}

static void gui_draw_combo_item(gui_state_t * p_state, const DRAWITEMSTRUCT * p_draw)
{
    HBRUSH h_fill = NULL;
    wchar_t * p_text = NULL;
    LRESULT text_length = 0;
    RECT text_rect = { 0 };
    bool selected = false;

    selected = (0u != (p_draw->itemState & ODS_SELECTED));
    h_fill = CreateSolidBrush(selected ? p_state->p_palette->accent_color : p_state->p_palette->field_color);
    if (NULL == h_fill)
    {
        return;
    }
    FillRect(p_draw->hDC, &p_draw->rcItem, h_fill);
    if ((int)p_draw->itemID < 0)
    {
        goto cleanup;
    }
    text_length = SendMessageW(p_state->h_key_combo, CB_GETLBTEXTLEN, p_draw->itemID, 0);
    if ((CB_ERR == text_length) || (GUI_BUTTON_TEXT_MAX <= text_length))
    {
        goto cleanup;
    }
    p_text = (wchar_t *)mem_alloc(((uint64_t)text_length + 1u) * sizeof(wchar_t));
    if (NULL == p_text)
    {
        goto cleanup;
    }
    SendMessageW(p_state->h_key_combo, CB_GETLBTEXT, p_draw->itemID, (LPARAM)p_text);
    SetBkMode(p_draw->hDC, TRANSPARENT);
    SetTextColor(p_draw->hDC, selected ? GUI_BUTTON_TEXT_COLOR : p_state->p_palette->text_color);
    text_rect = p_draw->rcItem;
    text_rect.left += gui_scale(p_state, GUI_COMBO_TEXT_INSET);
    DrawTextW(p_draw->hDC, p_text, -1, &text_rect, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

cleanup:
    mem_free(p_text);
    DeleteObject(h_fill);
}

static void gui_on_draw_item(gui_state_t * p_state, const DRAWITEMSTRUCT * p_draw)
{
    if (ODT_BUTTON == p_draw->CtlType)
    {
        gui_draw_button(p_state, p_draw);
    }
    if (ODT_COMBOBOX == p_draw->CtlType)
    {
        gui_draw_combo_item(p_state, p_draw);
    }
}

static LRESULT gui_on_control_color(gui_state_t * p_state, UINT message, HDC h_device)
{
    LRESULT result = 0;

    if ((WM_CTLCOLOREDIT == message) || (WM_CTLCOLORLISTBOX == message))
    {
        SetTextColor(h_device, p_state->p_palette->text_color);
        SetBkColor(h_device, p_state->p_palette->field_color);
        result = (LRESULT)(uintptr_t)p_state->h_field_brush;
    }
    else
    {
        SetTextColor(h_device, (WM_CTLCOLORSTATIC == message) ? p_state->p_palette->muted_color : p_state->p_palette->text_color);
        SetBkColor(h_device, p_state->p_palette->window_color);
        result = (LRESULT)(uintptr_t)p_state->h_window_brush;
    }

    return result;
}

static void gui_on_dpi_changed(gui_state_t * p_state, uint32_t new_dpi, const RECT * p_suggested)
{
    p_state->dpi = new_dpi;
    gui_create_font(p_state);
    gui_apply_font(p_state);
    SendMessageW(p_state->h_key_combo, CB_SETITEMHEIGHT, (WPARAM)-1, (LPARAM)gui_scale(p_state, GUI_COMBO_ITEM_HEIGHT));
    SendMessageW(p_state->h_key_combo, CB_SETITEMHEIGHT, 0u, (LPARAM)gui_scale(p_state, GUI_COMBO_ITEM_HEIGHT));
    SetWindowPos(p_state->h_main, NULL, p_suggested->left, p_suggested->top, p_suggested->right - p_suggested->left, p_suggested->bottom - p_suggested->top, SWP_NOZORDER | SWP_NOACTIVATE);
    gui_layout(p_state);
}

/* Subclass procedures have a signature fixed by the Win32 API contract (6 parameters). */
static LRESULT CALLBACK gui_edit_subclass_proc(HWND h_window, UINT message, WPARAM w_param, LPARAM l_param, UINT_PTR subclass_id, DWORD_PTR reference)
{
    LRESULT result = 0;

    (void)subclass_id;
    if ((WM_CHAR == message) && (VK_RETURN == w_param))
    {
        PostMessageW((HWND)(uintptr_t)reference, WM_COMMAND, MAKEWPARAM(IDC_SET_BUTTON, BN_CLICKED), 0);
        goto cleanup;
    }
    if ((WM_CHAR == message) && (VK_ESCAPE == w_param))
    {
        goto cleanup;
    }
    result = DefSubclassProc(h_window, message, w_param, l_param);

cleanup:

    return result;
}

static LRESULT CALLBACK gui_tree_subclass_proc(HWND h_window, UINT message, WPARAM w_param, LPARAM l_param, UINT_PTR subclass_id, DWORD_PTR reference)
{
    LRESULT result = 0;
    bool control_down = false;
    bool shift_down = false;

    (void)subclass_id;
    if ((WM_KEYDOWN == message) && ('C' == w_param))
    {
        control_down = (0 != (GetKeyState(VK_CONTROL) & GUI_KEY_DOWN_MASK));
        shift_down = (0 != (GetKeyState(VK_SHIFT) & GUI_KEY_DOWN_MASK));
        if (true == control_down)
        {
            PostMessageW((HWND)(uintptr_t)reference, WM_COMMAND, MAKEWPARAM((true == shift_down) ? IDM_COPY_SUBTREE : IDM_COPY_LINE, 0), 0);
            goto cleanup;
        }
    }
    result = DefSubclassProc(h_window, message, w_param, l_param);

cleanup:

    return result;
}

/* The window procedure signature (4 parameters) is fixed by the Win32 API contract. */
static LRESULT CALLBACK gui_window_proc(HWND h_window, UINT message, WPARAM w_param, LPARAM l_param)
{
    LRESULT result = 0;
    gui_state_t * p_state = NULL;
    CREATESTRUCTW * p_create = NULL;
    MINMAXINFO * p_min_max = NULL;

    if (WM_NCCREATE == message)
    {
        p_create = (CREATESTRUCTW *)l_param;
        SetWindowLongPtrW(h_window, GWLP_USERDATA, (LONG_PTR)(uintptr_t)p_create->lpCreateParams);
        result = DefWindowProcW(h_window, message, w_param, l_param);
        goto cleanup;
    }
    p_state = gui_state_from_window(h_window);
    if (NULL == p_state)
    {
        result = DefWindowProcW(h_window, message, w_param, l_param);
        goto cleanup;
    }
    switch (message)
    {
        case WM_CREATE:
            p_state->h_main = h_window;
            p_state->dpi = GetDpiForWindow(h_window);
            if (0u == p_state->dpi)
            {
                p_state->dpi = GUI_BASE_DPI;
            }
            if (false == gui_create_children(p_state))
            {
                result = -1;
                goto cleanup;
            }
            SetWindowSubclass(p_state->h_value_edit, gui_edit_subclass_proc, GUI_EDIT_SUBCLASS_ID, (DWORD_PTR)(uintptr_t)h_window);
            SetWindowSubclass(p_state->h_tree, gui_tree_subclass_proc, GUI_TREE_SUBCLASS_ID, (DWORD_PTR)(uintptr_t)h_window);
            gui_apply_theme(p_state);
            DragAcceptFiles(h_window, TRUE);
            break;
        case WM_SIZE:
            gui_layout(p_state);
            break;
        case WM_GETMINMAXINFO:
            p_min_max = (MINMAXINFO *)l_param;
            p_min_max->ptMinTrackSize.x = gui_scale(p_state, GUI_MIN_WIDTH);
            p_min_max->ptMinTrackSize.y = gui_scale(p_state, GUI_MIN_HEIGHT);
            break;
        case WM_DPICHANGED:
            gui_on_dpi_changed(p_state, HIWORD(w_param), (const RECT *)l_param);
            break;
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX:
        case WM_CTLCOLORBTN:
            result = gui_on_control_color(p_state, message, (HDC)w_param);
            break;
        case WM_DRAWITEM:
            gui_on_draw_item(p_state, (const DRAWITEMSTRUCT *)l_param);
            result = TRUE;
            break;
        case WM_MEASUREITEM:
            ((MEASUREITEMSTRUCT *)l_param)->itemHeight = (UINT)gui_scale(p_state, GUI_COMBO_ITEM_HEIGHT);
            result = TRUE;
            break;
        case WM_COMMAND:
            if ((IDC_KEY_COMBO == LOWORD(w_param)) && (CBN_SELCHANGE == HIWORD(w_param)))
            {
                gui_sync_value(p_state);
            }
            else
            {
                gui_on_command(p_state, (uint32_t)LOWORD(w_param));
            }
            break;
        case WM_CONTEXTMENU:
            if ((HWND)w_param == p_state->h_tree)
            {
                gui_tree_context_menu(p_state, (int32_t)(int16_t)LOWORD(l_param), (int32_t)(int16_t)HIWORD(l_param));
            }
            else
            {
                result = DefWindowProcW(h_window, message, w_param, l_param);
            }
            break;
        case WM_DROPFILES:
            gui_on_drop(p_state, (HDROP)w_param);
            break;
        case WM_DESTROY:
            PostQuitMessage(0);
            break;
        default:
            result = DefWindowProcW(h_window, message, w_param, l_param);
            break;
    }

cleanup:

    return result;
}

static const ACCEL g_accelerators[GUI_ACCEL_COUNT] =
{
    { FVIRTKEY | FCONTROL, 'O', IDM_OPEN },
    { FVIRTKEY, VK_F5, IDM_RELOAD },
    { FVIRTKEY | FCONTROL, 'T', IDM_THEME },
    { FVIRTKEY, VK_F1, IDM_ABOUT },
};

static HACCEL gui_create_accelerators(void)
{
    HACCEL h_accel = NULL;
    ACCEL * p_table = NULL;

    p_table = (ACCEL *)mem_alloc(sizeof(g_accelerators));
    if (NULL == p_table)
    {
        goto cleanup;
    }
    mem_copy(p_table, g_accelerators, sizeof(g_accelerators));
    h_accel = CreateAcceleratorTableW(p_table, (int)GUI_ACCEL_COUNT);

cleanup:
    mem_free(p_table);

    return h_accel;
}

static HWND gui_create_main_window(gui_state_t * p_state)
{
    HWND h_window = NULL;
    WNDCLASSEXW window_class = { 0 };

    p_state->dark_mode = gui_load_theme_preference();
    p_state->p_palette = (true == p_state->dark_mode) ? &g_dark_palette : &g_light_palette;
    p_state->dpi = GUI_BASE_DPI;
    p_state->h_window_brush = CreateSolidBrush(p_state->p_palette->window_color);
    p_state->h_field_brush = CreateSolidBrush(p_state->p_palette->field_color);
    if ((NULL == p_state->h_window_brush) || (NULL == p_state->h_field_brush))
    {
        goto cleanup;
    }
    window_class.cbSize = sizeof(window_class);
    window_class.style = CS_HREDRAW | CS_VREDRAW;
    window_class.lpfnWndProc = gui_window_proc;
    window_class.hInstance = GetModuleHandleW(NULL);
    window_class.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    window_class.hIcon = LoadIconW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(IDI_APP_ICON));
    window_class.hIconSm = (HICON)LoadImageW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, GUI_SMALL_ICON_SIZE, GUI_SMALL_ICON_SIZE, 0u);
    if (NULL == window_class.hIcon)
    {
        window_class.hIcon = LoadIconW(NULL, (LPCWSTR)IDI_APPLICATION);
    }
    window_class.hbrBackground = p_state->h_window_brush;
    window_class.lpszClassName = GUI_CLASS_NAME;
    if (0 == RegisterClassExW(&window_class))
    {
        goto cleanup;
    }
    h_window = CreateWindowExW(0u, GUI_CLASS_NAME, GUI_WINDOW_TITLE, WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, GUI_DEFAULT_WIDTH, GUI_DEFAULT_HEIGHT, NULL, NULL, GetModuleHandleW(NULL), p_state);
    if (NULL == h_window)
    {
        goto cleanup;
    }
    if (GUI_BASE_DPI != p_state->dpi)
    {
        SetWindowPos(h_window, NULL, 0, 0, gui_scale(p_state, GUI_DEFAULT_WIDTH), gui_scale(p_state, GUI_DEFAULT_HEIGHT), SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    }

cleanup:

    return h_window;
}

static void gui_load_startup_file(gui_state_t * p_state)
{
    int argument_count = 0;
    wchar_t ** pp_arguments = NULL;
    DWORD attributes = 0u;

    pp_arguments = CommandLineToArgvW(GetCommandLineW(), &argument_count);
    if (NULL == pp_arguments)
    {
        return;
    }
    if (GUI_MIN_ARG_COUNT <= argument_count)
    {
        attributes = GetFileAttributesW(pp_arguments[1]);
        if ((INVALID_FILE_ATTRIBUTES != attributes) && (0u == (attributes & FILE_ATTRIBUTE_DIRECTORY)))
        {
            gui_load_file(p_state, pp_arguments[1]);
        }
        else
        {
            gui_error_box(p_state, L"The file given on the command line does not exist.");
        }
    }
    LocalFree(pp_arguments);
}

void entry_gui(void)
{
    gui_state_t * p_state = NULL;
    HWND h_window = NULL;
    MSG message = { 0 };
    INITCOMMONCONTROLSEX common_controls = { 0 };

    con_init();
    common_controls.dwSize = sizeof(common_controls);
    common_controls.dwICC = ICC_TREEVIEW_CLASSES | ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&common_controls);
    p_state = (gui_state_t *)mem_alloc(sizeof(gui_state_t));
    if (NULL == p_state)
    {
        ExitProcess(1u);
    }
    h_window = gui_create_main_window(p_state);
    if (NULL == h_window)
    {
        ExitProcess(1u);
    }
    p_state->h_accel = gui_create_accelerators();
    ShowWindow(h_window, SW_SHOWDEFAULT);
    UpdateWindow(h_window);
    gui_load_startup_file(p_state);
    while (0 < GetMessageW(&message, NULL, 0u, 0u))
    {
        if ((NULL != p_state->h_accel) && (0 != TranslateAcceleratorW(h_window, p_state->h_accel, &message)))
        {
            continue;
        }
        if (0 != IsDialogMessageW(h_window, &message))
        {
            continue;
        }
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    tag_set_free(&p_state->tags);
    if (NULL != p_state->h_accel)
    {
        DestroyAcceleratorTable(p_state->h_accel);
    }
    if (NULL != p_state->h_window_brush)
    {
        DeleteObject(p_state->h_window_brush);
    }
    if (NULL != p_state->h_field_brush)
    {
        DeleteObject(p_state->h_field_brush);
    }
    mem_free(p_state->p_path);
    mem_free(p_state);
    ExitProcess(0u);
}

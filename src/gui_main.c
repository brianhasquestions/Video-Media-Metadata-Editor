#include "gui_main.h"
#include "mp4.h"
#include "avi.h"
#include "mkv.h"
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
#define GUI_MARGIN (8)
#define GUI_CONTROL_HEIGHT (24)
#define GUI_LABEL_WIDTH (38)
#define GUI_COMBO_WIDTH (110)
#define GUI_COMBO_LIST_HEIGHT (220)
#define GUI_BUTTON_WIDTH (86)
#define GUI_STATUS_HEIGHT (22)
#define GUI_PANEL_HEIGHT (GUI_CONTROL_HEIGHT + (2 * GUI_MARGIN))
#define GUI_LABEL_TEXT_OFFSET (4)
#define GUI_PATH_BUFFER_CHARS (32768u)
#define GUI_SMALL_ICON_SIZE (16)
#define GUI_FONT_HEIGHT (-14)
#define GUI_REGISTRY_KEY L"Software\\VideoMetadataEditor"
#define GUI_REGISTRY_DARK_VALUE L"DarkMode"
#define GUI_COMBO_ITEM_HEIGHT (20u)
#define GUI_BUTTON_RADIUS (6)
#define GUI_BUTTON_TEXT_MAX (64)
#define GUI_DWMWA_USE_IMMERSIVE_DARK_MODE (20u)

#define IDC_TREE (100)
#define IDC_KEY_COMBO (101)
#define IDC_VALUE_EDIT (102)
#define IDC_SET_BUTTON (103)
#define IDC_REMOVE_BUTTON (104)
#define IDC_STATUS (105)
#define IDC_OPEN_BUTTON (106)
#define IDC_THEME_BUTTON (107)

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
    const gui_palette_t * p_palette;
    bool dark_mode;
    wchar_t * p_path;
    media_format_t format;
    tag_set_t tags;
} gui_state_t;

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

static HWND gui_make_control(gui_state_t * p_state, const wchar_t * p_class_name, const wchar_t * p_text)
{
    HWND h_control = NULL;
    DWORD style = WS_CHILD | WS_VISIBLE;

    if (true == str_equals(p_class_name, WC_TREEVIEWW))
    {
        style |= TVS_HASLINES | TVS_LINESATROOT | TVS_HASBUTTONS;
    }
    if (true == str_equals(p_class_name, L"COMBOBOX"))
    {
        style |= CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS | WS_VSCROLL;
    }
    if (true == str_equals(p_class_name, L"EDIT"))
    {
        style |= ES_AUTOHSCROLL;
    }
    if (true == str_equals(p_class_name, L"BUTTON"))
    {
        style |= BS_OWNERDRAW;
    }
    h_control = CreateWindowExW(0u, p_class_name, p_text, style, 0, 0, 10, 10, p_state->h_main, NULL, GetModuleHandleW(NULL), NULL);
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

static bool gui_create_children(gui_state_t * p_state)
{
    bool ok = false;
    uint32_t index = 0u;
    const meta_key_t * p_key = NULL;

    p_state->h_font = CreateFontW(GUI_FONT_HEIGHT, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    if (NULL == p_state->h_font)
    {
        p_state->h_font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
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
    p_state->h_status = gui_make_control(p_state, L"STATIC", L"Open a video file (File > Open) or drop one onto the window.");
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
    for (index = 0u; index < meta_key_count(); index++)
    {
        p_key = meta_key_at(index);
        SendMessageW(p_state->h_key_combo, CB_ADDSTRING, 0u, (LPARAM)p_key->p_name);
    }
    SendMessageW(p_state->h_key_combo, CB_SETCURSEL, 0u, 0);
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

    if (0 == GetClientRect(p_state->h_main, &client))
    {
        return;
    }
    status_top = client.bottom - GUI_STATUS_HEIGHT;
    panel_top = status_top - GUI_PANEL_HEIGHT + GUI_MARGIN;
    MoveWindow(p_state->h_tree, GUI_MARGIN, GUI_MARGIN, client.right - (2 * GUI_MARGIN), panel_top - (2 * GUI_MARGIN), TRUE);
    cursor_x = GUI_MARGIN;
    MoveWindow(p_state->h_open_button, cursor_x, panel_top, GUI_BUTTON_WIDTH, GUI_CONTROL_HEIGHT, TRUE);
    cursor_x += GUI_BUTTON_WIDTH + (2 * GUI_MARGIN);
    MoveWindow(p_state->h_key_label, cursor_x, panel_top + GUI_LABEL_TEXT_OFFSET, GUI_LABEL_WIDTH, GUI_CONTROL_HEIGHT, TRUE);
    cursor_x += GUI_LABEL_WIDTH;
    MoveWindow(p_state->h_key_combo, cursor_x, panel_top, GUI_COMBO_WIDTH, GUI_COMBO_LIST_HEIGHT, TRUE);
    cursor_x += GUI_COMBO_WIDTH + GUI_MARGIN;
    MoveWindow(p_state->h_value_label, cursor_x, panel_top + GUI_LABEL_TEXT_OFFSET, GUI_LABEL_WIDTH + 8, GUI_CONTROL_HEIGHT, TRUE);
    cursor_x += GUI_LABEL_WIDTH + 8;
    buttons_width = (3 * GUI_BUTTON_WIDTH) + (4 * GUI_MARGIN);
    edit_width = client.right - cursor_x - buttons_width - GUI_MARGIN;
    if (40 > edit_width)
    {
        edit_width = 40;
    }
    MoveWindow(p_state->h_value_edit, cursor_x, panel_top, edit_width, GUI_CONTROL_HEIGHT, TRUE);
    cursor_x += edit_width + GUI_MARGIN;
    MoveWindow(p_state->h_set_button, cursor_x, panel_top, GUI_BUTTON_WIDTH, GUI_CONTROL_HEIGHT, TRUE);
    cursor_x += GUI_BUTTON_WIDTH + GUI_MARGIN;
    MoveWindow(p_state->h_remove_button, cursor_x, panel_top, GUI_BUTTON_WIDTH, GUI_CONTROL_HEIGHT, TRUE);
    cursor_x += GUI_BUTTON_WIDTH + GUI_MARGIN;
    MoveWindow(p_state->h_theme_button, cursor_x, panel_top, GUI_BUTTON_WIDTH, GUI_CONTROL_HEIGHT, TRUE);
    MoveWindow(p_state->h_status, GUI_MARGIN, status_top, client.right - (2 * GUI_MARGIN), GUI_STATUS_HEIGHT, TRUE);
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

static bool gui_build_document(file_t * p_file, media_format_t format, doc_node_t * p_root)
{
    bool ok = false;

    if (FORMAT_MP4 == format)
    {
        ok = mp4_build_tree(p_file, p_root);
    }
    else if (FORMAT_AVI == format)
    {
        ok = avi_build_tree(p_file, p_root);
    }
    else
    {
        ok = mkv_build_tree(p_file, p_root);
    }

    return ok;
}

static void gui_read_tags(gui_state_t * p_state, file_t * p_file, media_format_t format)
{
    tag_set_free(&p_state->tags);
    if (FORMAT_MP4 == format)
    {
        mp4_read_tags(p_file, &p_state->tags);
    }
    else if (FORMAT_AVI == format)
    {
        avi_read_tags(p_file, &p_state->tags);
    }
    else
    {
        mkv_read_tags(p_file, &p_state->tags);
    }
}

static void gui_add_tag_summary(gui_state_t * p_state, media_format_t format, doc_node_t * p_root)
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
        if ((FORMAT_MKV == format) && (false == p_key->mkv_supported))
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
    LRESULT selection = 0;
    const meta_key_t * p_key = NULL;
    const wchar_t * p_value = NULL;

    selection = SendMessageW(p_state->h_key_combo, CB_GETCURSEL, 0u, 0);
    if (CB_ERR == selection)
    {
        return;
    }
    p_key = meta_key_at((uint32_t)selection);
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
    media_format_t format = FORMAT_UNKNOWN;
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
    format = format_detect(&input_file);
    if (FORMAT_UNKNOWN == format)
    {
        p_unsupported_name = format_unsupported_name(&input_file);
        if (NULL != p_unsupported_name)
        {
            sb_text(&builder, L"This is actually a ");
            sb_text(&builder, p_unsupported_name);
            sb_text(&builder, L" file, which is not supported (supported: MP4/MOV, AVI, MKV/WebM).");
            gui_error_box(p_state, builder.p_data);
        }
        else
        {
            gui_error_box(p_state, L"Unrecognized container format (supported: MP4/MOV, AVI, MKV/WebM).");
        }
        goto cleanup;
    }
    sb_text(&builder, format_display_name(format));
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
    gui_read_tags(p_state, &input_file, format);
    gui_add_tag_summary(p_state, format, p_root);
    gui_build_document(&input_file, format, p_root);
    file_close(&input_file);
    file_opened = false;
    mem_free(p_state->p_path);
    p_state->p_path = str_duplicate(p_path);
    p_state->format = format;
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

static bool gui_run_edit(gui_state_t * p_state, edit_request_t * p_request)
{
    bool ok = false;
    file_t input_file = { 0 };

    input_file.h_file = INVALID_HANDLE_VALUE;
    if (FORMAT_MKV == p_state->format)
    {
        ok = mkv_edit(p_state->p_path, p_request);
        goto cleanup;
    }
    if (false == file_open(p_state->p_path, false, &input_file))
    {
        con_write_line(L"Error: the file could not be reopened for editing.");
        goto cleanup;
    }
    if (FORMAT_MP4 == p_state->format)
    {
        ok = mp4_edit(&input_file, p_request, p_state->p_path);
    }
    else
    {
        ok = avi_edit(&input_file, p_request, p_state->p_path);
    }
    file_close(&input_file);

cleanup:

    return ok;
}

static void gui_apply_edit(gui_state_t * p_state, bool remove_key)
{
    LRESULT selection = 0;
    const meta_key_t * p_key = NULL;
    wchar_t * p_value = NULL;
    int32_t value_length = 0;
    edit_item_t item = { 0 };
    edit_request_t request = { 0 };
    str_builder_t capture = { 0 };
    str_builder_t status = { 0 };
    bool ok = false;

    if (NULL == p_state->p_path)
    {
        gui_set_status(p_state, L"Open a video file first.");
        goto cleanup;
    }
    selection = SendMessageW(p_state->h_key_combo, CB_GETCURSEL, 0u, 0);
    if (CB_ERR == selection)
    {
        goto cleanup;
    }
    p_key = meta_key_at((uint32_t)selection);
    if (NULL == p_key)
    {
        goto cleanup;
    }
    value_length = GetWindowTextLengthW(p_state->h_value_edit);
    if ((false == remove_key) && (0 >= value_length))
    {
        gui_error_box(p_state, L"Enter a value, or use Remove to delete the key.");
        goto cleanup;
    }
    p_value = (wchar_t *)mem_alloc(((uint64_t)value_length + 1u) * sizeof(wchar_t));
    if (NULL == p_value)
    {
        goto cleanup;
    }
    GetWindowTextW(p_state->h_value_edit, p_value, value_length + 1);
    item.p_key = p_key;
    item.p_value = p_value;
    item.remove = remove_key;
    request.p_items = &item;
    request.count = 1u;
    con_capture_begin(&capture);
    ok = gui_run_edit(p_state, &request);
    con_capture_end();
    if (false == ok)
    {
        gui_error_box(p_state, (NULL != capture.p_data) ? capture.p_data : L"The edit failed.");
        goto cleanup;
    }
    gui_load_file(p_state, p_state->p_path);
    sb_text(&status, (true == remove_key) ? L"Removed: " : L"Updated: ");
    sb_text(&status, p_key->p_name);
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
    dialog.lpstrFilter = L"Video files (*.mp4;*.m4v;*.mov;*.avi;*.mkv;*.webm)\0*.mp4;*.m4v;*.mov;*.avi;*.mkv;*.webm\0All files (*.*)\0*.*\0";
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

static void gui_on_command(gui_state_t * p_state, uint32_t command_id)
{
    switch (command_id)
    {
        case IDC_OPEN_BUTTON:
            gui_open_dialog(p_state);
            break;
        case IDC_SET_BUTTON:
            gui_apply_edit(p_state, false);
            break;
        case IDC_REMOVE_BUTTON:
            gui_apply_edit(p_state, true);
            break;
        case IDC_THEME_BUTTON:
            p_state->dark_mode = (false == p_state->dark_mode);
            gui_save_theme_preference(p_state->dark_mode);
            gui_apply_theme(p_state);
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
    RoundRect(p_draw->hDC, p_draw->rcItem.left, p_draw->rcItem.top, p_draw->rcItem.right + 1, p_draw->rcItem.bottom + 1, GUI_BUTTON_RADIUS, GUI_BUTTON_RADIUS);
    p_text = (wchar_t *)mem_alloc(GUI_BUTTON_TEXT_MAX * sizeof(wchar_t));
    if (NULL != p_text)
    {
        GetWindowTextW(p_draw->hwndItem, p_text, GUI_BUTTON_TEXT_MAX);
        SetBkMode(p_draw->hDC, TRANSPARENT);
        SetTextColor(p_draw->hDC, RGB(255, 255, 255));
        text_rect = p_draw->rcItem;
        DrawTextW(p_draw->hDC, p_text, -1, &text_rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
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
    SetTextColor(p_draw->hDC, selected ? RGB(255, 255, 255) : p_state->p_palette->text_color);
    text_rect = p_draw->rcItem;
    text_rect.left += GUI_MARGIN / 2;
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

/* The window procedure signature (4 parameters) is fixed by the Win32 API contract. */
static LRESULT CALLBACK gui_window_proc(HWND h_window, UINT message, WPARAM w_param, LPARAM l_param)
{
    LRESULT result = 0;
    gui_state_t * p_state = NULL;
    CREATESTRUCTW * p_create = NULL;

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
            if (false == gui_create_children(p_state))
            {
                result = -1;
                goto cleanup;
            }
            gui_apply_theme(p_state);
            DragAcceptFiles(h_window, TRUE);
            break;
        case WM_SIZE:
            gui_layout(p_state);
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
            ((MEASUREITEMSTRUCT *)l_param)->itemHeight = GUI_COMBO_ITEM_HEIGHT;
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

static HWND gui_create_main_window(gui_state_t * p_state)
{
    HWND h_window = NULL;
    WNDCLASSEXW window_class = { 0 };

    p_state->dark_mode = gui_load_theme_preference();
    p_state->p_palette = (true == p_state->dark_mode) ? &g_dark_palette : &g_light_palette;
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
    if (2 <= argument_count)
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
    common_controls.dwICC = ICC_TREEVIEW_CLASSES;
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
    ShowWindow(h_window, SW_SHOWDEFAULT);
    UpdateWindow(h_window);
    gui_load_startup_file(p_state);
    while (0 < GetMessageW(&message, NULL, 0u, 0u))
    {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    tag_set_free(&p_state->tags);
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

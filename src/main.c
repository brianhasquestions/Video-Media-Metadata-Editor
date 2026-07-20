#include "main.h"
#include "mp4.h"
#include "avi.h"
#include "mkv.h"
#include <shellapi.h>

#define MAIN_EXIT_SUCCESS (0u)
#define MAIN_EXIT_FAILURE (1u)
#define MAIN_MIN_ARG_COUNT (2)

static void print_usage(void)
{
    con_write_line(L"vmeta - Media Metadata Editor: view and edit media file metadata (MP4/MOV, AVI, MKV/WebM)");
    con_write_line(NULL);
    con_write_line(L"Usage:");
    con_write_line(L"  vmeta <file>                      view the full header/metadata tree");
    con_write_line(L"  vmeta <file> --set <key>=<value>  set a metadata value (repeatable)");
    con_write_line(L"  vmeta <file> --remove <key>       remove a metadata value (repeatable)");
    con_write_line(NULL);
    con_write(L"Keys: ");
    meta_key_print_names();
    con_write_line(NULL);
    con_write_line(NULL);
    con_write_line(L"Notes:");
    con_write_line(L"  MP4 edits rewrite the file and patch stco/co64 chunk offsets as needed.");
    con_write_line(L"  AVI edits rewrite the RIFF INFO list without moving stream data.");
    con_write_line(L"  MKV editing supports the title key only, applied in place.");
}

static bool parse_set_option(const wchar_t * p_argument, edit_request_t * p_request)
{
    bool ok = false;
    const wchar_t * p_equals = NULL;
    wchar_t * p_key_name = NULL;
    const meta_key_t * p_key = NULL;
    edit_item_t * p_item = NULL;

    p_equals = str_find_char(p_argument, L'=');
    if ((NULL == p_equals) || (p_equals == p_argument))
    {
        con_write_line(L"Error: --set requires the form <key>=<value>.");
        goto cleanup;
    }
    p_key_name = str_duplicate_range(p_argument, (uint64_t)(p_equals - p_argument));
    if (NULL == p_key_name)
    {
        goto cleanup;
    }
    p_key = meta_key_find(p_key_name);
    if (NULL == p_key)
    {
        con_write(L"Error: unknown key \"");
        con_write(p_key_name);
        con_write(L"\". Valid keys: ");
        meta_key_print_names();
        con_write_line(NULL);
        goto cleanup;
    }
    if (L'\0' == p_equals[1])
    {
        con_write_line(L"Error: empty value; use --remove to delete a key instead.");
        goto cleanup;
    }
    p_item = &p_request->p_items[p_request->count];
    p_item->p_key = p_key;
    p_item->p_value = &p_equals[1];
    p_item->remove = false;
    p_request->count++;
    ok = true;

cleanup:
    mem_free(p_key_name);

    return ok;
}

static bool parse_remove_option(const wchar_t * p_argument, edit_request_t * p_request)
{
    bool ok = false;
    const meta_key_t * p_key = NULL;
    edit_item_t * p_item = NULL;

    p_key = meta_key_find(p_argument);
    if (NULL == p_key)
    {
        con_write(L"Error: unknown key \"");
        con_write(p_argument);
        con_write(L"\". Valid keys: ");
        meta_key_print_names();
        con_write_line(NULL);
        goto cleanup;
    }
    p_item = &p_request->p_items[p_request->count];
    p_item->p_key = p_key;
    p_item->p_value = NULL;
    p_item->remove = true;
    p_request->count++;
    ok = true;

cleanup:

    return ok;
}

static bool parse_arguments(int argument_count, wchar_t ** pp_arguments, app_args_t * p_args)
{
    bool ok = false;
    int index = 0;
    DWORD attributes = 0u;
    const wchar_t * p_argument = NULL;

    p_args->p_path = NULL;
    p_args->request.p_items = NULL;
    p_args->request.count = 0u;
    p_args->help_requested = false;
    if (MAIN_MIN_ARG_COUNT > argument_count)
    {
        print_usage();
        goto cleanup;
    }
    if ((true == str_iequals(pp_arguments[1], L"--help")) || (true == str_iequals(pp_arguments[1], L"-h")) || (true == str_iequals(pp_arguments[1], L"/?")))
    {
        print_usage();
        p_args->help_requested = true;
        goto cleanup;
    }
    p_args->p_path = pp_arguments[1];
    attributes = GetFileAttributesW(p_args->p_path);
    if (INVALID_FILE_ATTRIBUTES == attributes)
    {
        con_write(L"Error: cannot access file \"");
        con_write(p_args->p_path);
        con_write_line(L"\".");
        goto cleanup;
    }
    if (0u != (attributes & FILE_ATTRIBUTE_DIRECTORY))
    {
        con_write_line(L"Error: the given path is a directory, not a file.");
        goto cleanup;
    }
    p_args->request.p_items = (edit_item_t *)mem_alloc((uint64_t)argument_count * sizeof(edit_item_t));
    if (NULL == p_args->request.p_items)
    {
        goto cleanup;
    }
    index = 2;
    while (index < argument_count)
    {
        p_argument = pp_arguments[index];
        if ((true == str_iequals(p_argument, L"--set")) && ((index + 1) < argument_count))
        {
            if (false == parse_set_option(pp_arguments[index + 1], &p_args->request))
            {
                goto cleanup;
            }
            index += 2;
        }
        else if ((true == str_iequals(p_argument, L"--remove")) && ((index + 1) < argument_count))
        {
            if (false == parse_remove_option(pp_arguments[index + 1], &p_args->request))
            {
                goto cleanup;
            }
            index += 2;
        }
        else
        {
            con_write(L"Error: unrecognized or incomplete option \"");
            con_write(p_argument);
            con_write_line(L"\".");
            con_write_line(NULL);
            print_usage();
            goto cleanup;
        }
    }
    ok = true;

cleanup:

    return ok;
}

static void print_file_banner(const app_args_t * p_args, file_t * p_file, media_format_t format)
{
    str_builder_t builder = { 0 };

    con_write(L"File: ");
    con_write_line(p_args->p_path);
    sb_text(&builder, L"Size: ");
    sb_u64(&builder, p_file->size);
    sb_text(&builder, L" bytes");
    sb_bytes_paren(&builder, p_file->size, PLATFORM_BYTES_PER_KIB);
    con_write_line(builder.p_data);
    sb_free(&builder);
    con_write(L"Format: ");
    con_write_line(format_display_name(format));
    con_write_line(NULL);
}

static bool read_tags_for_format(file_t * p_file, media_format_t format, tag_set_t * p_tags)
{
    bool ok = false;

    if (FORMAT_MP4 == format)
    {
        ok = mp4_read_tags(p_file, p_tags);
    }
    else if (FORMAT_AVI == format)
    {
        ok = avi_read_tags(p_file, p_tags);
    }
    else
    {
        ok = mkv_read_tags(p_file, p_tags);
    }

    return ok;
}

static void print_tag_summary(file_t * p_file, media_format_t format)
{
    tag_set_t tags = { 0 };
    uint32_t index = 0u;
    const meta_key_t * p_key = NULL;
    const wchar_t * p_value = NULL;

    read_tags_for_format(p_file, format, &tags);
    con_write_line(L"Metadata values (editable):");
    for (index = 0u; index < meta_key_count(); index++)
    {
        p_key = meta_key_at(index);
        if ((FORMAT_MKV == format) && (false == p_key->mkv_supported))
        {
            continue;
        }
        con_write(L"  ");
        con_write(p_key->p_name);
        con_write(L": ");
        p_value = tag_set_get(&tags, p_key);
        if (NULL != p_value)
        {
            con_write(L"\"");
            con_write(p_value);
            con_write_line(L"\"");
        }
        else
        {
            con_write_line(L"(not set)");
        }
    }
    con_write_line(NULL);
    tag_set_free(&tags);
}

static bool run_view(file_t * p_file, media_format_t format)
{
    bool ok = false;

    if (FORMAT_MP4 == format)
    {
        ok = mp4_view(p_file);
    }
    else if (FORMAT_AVI == format)
    {
        ok = avi_view(p_file);
    }
    else
    {
        ok = mkv_view(p_file);
    }

    return ok;
}

static bool run_edit(app_args_t * p_args, file_t * p_file, media_format_t format)
{
    bool ok = false;

    if (FORMAT_MP4 == format)
    {
        ok = mp4_edit(p_file, &p_args->request, p_args->p_path);
    }
    else if (FORMAT_AVI == format)
    {
        ok = avi_edit(p_file, &p_args->request, p_args->p_path);
    }
    else
    {
        file_close(p_file);
        ok = mkv_edit(p_args->p_path, &p_args->request);
    }
    if (true == ok)
    {
        con_write(L"Metadata updated (");
        con_write_u64(p_args->request.count);
        con_write_line(L" change(s) applied).");
    }

    return ok;
}

void entry_main(void)
{
    uint32_t exit_code = MAIN_EXIT_FAILURE;
    int argument_count = 0;
    wchar_t ** pp_arguments = NULL;
    app_args_t args = { 0 };
    file_t input_file = { 0 };
    media_format_t format = FORMAT_UNKNOWN;
    const wchar_t * p_unsupported_name = NULL;

    input_file.h_file = INVALID_HANDLE_VALUE;
    con_init();
    pp_arguments = CommandLineToArgvW(GetCommandLineW(), &argument_count);
    if (NULL == pp_arguments)
    {
        con_write_line(L"Error: could not read the command line.");
        goto cleanup;
    }
    if (false == parse_arguments(argument_count, pp_arguments, &args))
    {
        if (true == args.help_requested)
        {
            exit_code = MAIN_EXIT_SUCCESS;
        }
        goto cleanup;
    }
    if (false == file_open(args.p_path, false, &input_file))
    {
        con_write_line(L"Error: could not open the file for reading.");
        goto cleanup;
    }
    format = format_detect(&input_file);
    if (FORMAT_UNKNOWN == format)
    {
        p_unsupported_name = format_unsupported_name(&input_file);
        if (NULL != p_unsupported_name)
        {
            con_write(L"Error: this is actually a ");
            con_write(p_unsupported_name);
            con_write_line(L" file, which is not supported (supported: MP4/MOV, AVI, MKV/WebM).");
        }
        else
        {
            con_write_line(L"Error: unrecognized container format (supported: MP4/MOV, AVI, MKV/WebM).");
        }
        goto cleanup;
    }
    print_file_banner(&args, &input_file, format);
    if (0u == args.request.count)
    {
        print_tag_summary(&input_file, format);
        if (false == run_view(&input_file, format))
        {
            goto cleanup;
        }
    }
    else
    {
        if (false == run_edit(&args, &input_file, format))
        {
            goto cleanup;
        }
    }
    exit_code = MAIN_EXIT_SUCCESS;

cleanup:
    file_close(&input_file);
    mem_free(args.request.p_items);
    if (NULL != pp_arguments)
    {
        LocalFree(pp_arguments);
    }
    ExitProcess(exit_code);
}

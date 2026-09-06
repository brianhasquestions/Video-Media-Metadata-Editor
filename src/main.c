#include "main.h"
#include <shellapi.h>

#define MAIN_EXIT_SUCCESS (0u)
#define MAIN_EXIT_FAILURE (1u)
#define MAIN_EXIT_USAGE (2u)
#define MAIN_MIN_ARG_COUNT (2)
#define MAIN_OPTION_ARG_COUNT (2)
#define MAIN_KEY_COLUMN_WIDTH (13u)

static void print_usage(void)
{
    con_write_line(L"vmeta - Media Metadata Editor: view and edit media file metadata");
    con_write(L"Supported containers: ");
    con_write_line(format_supported_list());
    con_write_line(NULL);
    con_write_line(L"Usage:");
    con_write_line(L"  vmeta [options] <file>... [--set <key>=<value>]... [--remove <key>]...");
    con_write_line(NULL);
    con_write_line(L"  With no --set/--remove, prints the metadata summary and the full header tree.");
    con_write_line(L"  <file> may contain * and ? wildcards in its final component.");
    con_write_line(NULL);
    con_write_line(L"Options:");
    con_write_line(L"  --set <key>=<value>   set a metadata value (repeatable)");
    con_write_line(L"  --remove <key>        remove a metadata value (repeatable)");
    con_write_line(L"  --json                print a JSON array (one object per file) instead of text");
    con_write_line(L"  --summary             print the metadata summary only (no header tree)");
    con_write_line(L"  --dry-run             show what an edit would do without writing anything");
    con_write_line(L"  --backup              keep the original as <file>.bak when editing");
    con_write_line(L"  --keys                list every key and the containers that support it");
    con_write_line(L"  --help                show this text");
    con_write_line(NULL);
    con_write(L"Keys: ");
    meta_key_print_names(META_FORMAT_ALL);
    con_write_line(NULL);
    con_write_line(L"  track and disc take \"number\" or \"number/total\"; cover takes the path of a JPEG or PNG file.");
    con_write_line(NULL);
    con_write_line(L"Exit codes: 0 success, 1 a file could not be read or edited, 2 usage error.");
}

static void print_keys(void)
{
    uint32_t index = 0u;
    uint32_t pad = 0u;
    const meta_key_t * p_key = NULL;

    con_write_line(L"key           kind   containers");
    for (index = 0u; index < meta_key_count(); index++)
    {
        p_key = meta_key_at(index);
        con_write(p_key->p_name);
        for (pad = (uint32_t)str_length(p_key->p_name); pad < (MAIN_KEY_COLUMN_WIDTH + 1u); pad++)
        {
            con_write(L" ");
        }
        if (META_KIND_PAIR == p_key->kind)
        {
            con_write(L"pair   ");
        }
        else if (META_KIND_IMAGE == p_key->kind)
        {
            con_write(L"image  ");
        }
        else
        {
            con_write(L"text   ");
        }
        con_write((0u != (p_key->formats & META_FORMAT_MP4)) ? L"mp4 " : L"    ");
        con_write((0u != (p_key->formats & META_FORMAT_AVI)) ? L"avi " : L"    ");
        con_write((0u != (p_key->formats & META_FORMAT_MKV)) ? L"mkv " : L"    ");
        con_write((0u != (p_key->formats & META_FORMAT_WAVE)) ? L"wave " : L"     ");
        con_write((0u != (p_key->formats & META_FORMAT_FLAC)) ? L"flac" : L"    ");
        con_write_line(NULL);
    }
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
        meta_key_print_names(META_FORMAT_ALL);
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
        meta_key_print_names(META_FORMAT_ALL);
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

static bool parse_flag(const wchar_t * p_argument, app_args_t * p_args)
{
    bool recognized = true;

    if ((true == str_iequals(p_argument, L"--help")) || (true == str_iequals(p_argument, L"-h")) || (true == str_iequals(p_argument, L"/?")))
    {
        p_args->help_requested = true;
    }
    else if (true == str_iequals(p_argument, L"--json"))
    {
        p_args->json_output = true;
    }
    else if (true == str_iequals(p_argument, L"--summary"))
    {
        p_args->summary_only = true;
    }
    else if (true == str_iequals(p_argument, L"--dry-run"))
    {
        p_args->request.dry_run = true;
    }
    else if (true == str_iequals(p_argument, L"--backup"))
    {
        p_args->request.keep_backup = true;
    }
    else if (true == str_iequals(p_argument, L"--keys"))
    {
        p_args->keys_requested = true;
    }
    else
    {
        recognized = false;
    }

    return recognized;
}

static bool add_path_argument(const wchar_t * p_argument, app_args_t * p_args)
{
    bool ok = false;
    DWORD attributes = 0u;
    uint32_t before = 0u;

    before = p_args->paths.count;
    if (false == path_list_expand(p_argument, &p_args->paths))
    {
        con_write(L"Error: no files match \"");
        con_write(p_argument);
        con_write_line(L"\".");
        goto cleanup;
    }
    if ((before + 1u) == p_args->paths.count)
    {
        attributes = GetFileAttributesW(p_args->paths.pp_paths[before]);
        if (INVALID_FILE_ATTRIBUTES == attributes)
        {
            con_write(L"Error: cannot access file \"");
            con_write(p_argument);
            con_write_line(L"\".");
            goto cleanup;
        }
        if (0u != (attributes & FILE_ATTRIBUTE_DIRECTORY))
        {
            con_write(L"Error: \"");
            con_write(p_argument);
            con_write_line(L"\" is a directory, not a file.");
            goto cleanup;
        }
    }
    ok = true;

cleanup:

    return ok;
}

static bool parse_arguments(int argument_count, wchar_t ** pp_arguments, app_args_t * p_args)
{
    bool ok = false;
    int index = 0;
    const wchar_t * p_argument = NULL;

    mem_zero(p_args, sizeof(*p_args));
    if (MAIN_MIN_ARG_COUNT > argument_count)
    {
        print_usage();
        p_args->usage_error = true;
        goto cleanup;
    }
    p_args->request.p_items = (edit_item_t *)mem_alloc((uint64_t)argument_count * sizeof(edit_item_t));
    if (NULL == p_args->request.p_items)
    {
        goto cleanup;
    }
    index = 1;
    while (index < argument_count)
    {
        p_argument = pp_arguments[index];
        if ((true == str_iequals(p_argument, L"--set")) && ((index + 1) < argument_count))
        {
            if (false == parse_set_option(pp_arguments[index + 1], &p_args->request))
            {
                p_args->usage_error = true;
                goto cleanup;
            }
            index += MAIN_OPTION_ARG_COUNT;
        }
        else if ((true == str_iequals(p_argument, L"--remove")) && ((index + 1) < argument_count))
        {
            if (false == parse_remove_option(pp_arguments[index + 1], &p_args->request))
            {
                p_args->usage_error = true;
                goto cleanup;
            }
            index += MAIN_OPTION_ARG_COUNT;
        }
        else if (true == parse_flag(p_argument, p_args))
        {
            index++;
        }
        else if ((L'-' == p_argument[0]) && (L'-' == p_argument[1]))
        {
            con_write(L"Error: unrecognized or incomplete option \"");
            con_write(p_argument);
            con_write_line(L"\".");
            con_write_line(NULL);
            print_usage();
            p_args->usage_error = true;
            goto cleanup;
        }
        else
        {
            if (false == add_path_argument(p_argument, p_args))
            {
                goto cleanup;
            }
            index++;
        }
    }
    if ((true == p_args->help_requested) || (true == p_args->keys_requested))
    {
        ok = true;
        goto cleanup;
    }
    if (0u == p_args->paths.count)
    {
        con_write_line(L"Error: no input file given.");
        con_write_line(NULL);
        print_usage();
        p_args->usage_error = true;
        goto cleanup;
    }
    if ((0u == p_args->request.count) && ((true == p_args->request.dry_run) || (true == p_args->request.keep_backup)))
    {
        con_write_line(L"Error: --dry-run and --backup only apply together with --set or --remove.");
        p_args->usage_error = true;
        goto cleanup;
    }
    ok = true;

cleanup:

    return ok;
}

static void print_file_banner(const wchar_t * p_path, file_t * p_file, const format_ops_t * p_ops)
{
    str_builder_t builder = { 0 };

    con_write(L"File: ");
    con_write_line(p_path);
    sb_text(&builder, L"Size: ");
    sb_u64(&builder, p_file->size);
    sb_text(&builder, L" bytes");
    sb_bytes_paren(&builder, p_file->size, PLATFORM_BYTES_PER_KIB);
    con_write_line(builder.p_data);
    sb_free(&builder);
    con_write(L"Format: ");
    con_write_line(p_ops->p_display_name);
    con_write_line(NULL);
}

static void print_tag_summary(file_t * p_file, const format_ops_t * p_ops)
{
    tag_set_t tags = { 0 };
    uint32_t index = 0u;
    const meta_key_t * p_key = NULL;
    const wchar_t * p_value = NULL;

    p_ops->read_tags(p_file, &tags);
    con_write_line(L"Metadata values (editable):");
    for (index = 0u; index < meta_key_count(); index++)
    {
        p_key = meta_key_at(index);
        if (0u == (p_key->formats & p_ops->key_mask))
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

typedef struct
{
    const wchar_t * p_path;
    file_t * p_file;
    const format_ops_t * p_ops;
    str_builder_t * p_json;
} file_job_t;

static void json_add_tags(file_job_t * p_job)
{
    tag_set_t tags = { 0 };
    uint32_t index = 0u;
    const meta_key_t * p_key = NULL;
    const wchar_t * p_value = NULL;
    bool first = true;

    p_job->p_ops->read_tags(p_job->p_file, &tags);
    sb_text(p_job->p_json, L"\"tags\":{");
    for (index = 0u; index < meta_key_count(); index++)
    {
        p_key = meta_key_at(index);
        p_value = tag_set_get(&tags, p_key);
        if (NULL == p_value)
        {
            continue;
        }
        if (false == first)
        {
            sb_text(p_job->p_json, L",");
        }
        sb_json_string(p_job->p_json, p_key->p_name);
        sb_text(p_job->p_json, L":");
        sb_json_string(p_job->p_json, p_value);
        first = false;
    }
    sb_text(p_job->p_json, L"}");
    tag_set_free(&tags);
}

static void json_begin_object(file_job_t * p_job)
{
    sb_text(p_job->p_json, L"{\"file\":");
    sb_json_string(p_job->p_json, p_job->p_path);
    if (NULL != p_job->p_ops)
    {
        sb_text(p_job->p_json, L",\"size\":");
        sb_u64(p_job->p_json, p_job->p_file->size);
        sb_text(p_job->p_json, L",\"format\":");
        sb_json_string(p_job->p_json, p_job->p_ops->p_short_name);
        sb_text(p_job->p_json, L",\"formatName\":");
        sb_json_string(p_job->p_json, p_job->p_ops->p_display_name);
    }
}

static bool run_edit(file_job_t * p_job, const edit_request_t * p_request)
{
    bool ok = false;
    str_builder_t capture = { 0 };

    if (false == format_check_request(p_job->p_ops, p_request))
    {
        goto cleanup;
    }
    file_close(p_job->p_file);
    if (NULL != p_job->p_json)
    {
        con_capture_begin(&capture);
    }
    ok = p_job->p_ops->edit(p_job->p_path, p_request);
    con_capture_end();
    if (NULL != p_job->p_json)
    {
        sb_text(p_job->p_json, L",\"updated\":");
        sb_text(p_job->p_json, (true == ok) ? L"true" : L"false");
        sb_text(p_job->p_json, L",\"dryRun\":");
        sb_text(p_job->p_json, (true == p_request->dry_run) ? L"true" : L"false");
        sb_text(p_job->p_json, L",\"message\":");
        sb_json_string(p_job->p_json, (NULL != capture.p_data) ? capture.p_data : L"");
    }
    else if (true == ok)
    {
        con_write(L"Metadata updated (");
        con_write_u64(p_request->count);
        con_write_line((true == p_request->dry_run) ? L" change(s) planned, nothing written)." : L" change(s) applied).");
    }

cleanup:
    sb_free(&capture);

    return ok;
}

static bool process_file(const wchar_t * p_path, app_args_t * p_args, str_builder_t * p_json)
{
    bool ok = false;
    file_t input_file = { 0 };
    media_format_t format = FORMAT_UNKNOWN;
    const format_ops_t * p_ops = NULL;
    const wchar_t * p_unsupported_name = NULL;
    file_job_t job = { 0 };
    str_builder_t error_text = { 0 };

    input_file.h_file = INVALID_HANDLE_VALUE;
    job.p_path = p_path;
    job.p_file = &input_file;
    job.p_json = p_json;
    if (false == file_open(p_path, false, &input_file))
    {
        sb_text(&error_text, L"could not open the file for reading");
        goto cleanup;
    }
    format = format_detect(&input_file);
    p_ops = format_ops(format);
    if (NULL == p_ops)
    {
        p_unsupported_name = format_unsupported_name(&input_file);
        if (NULL != p_unsupported_name)
        {
            sb_text(&error_text, L"this is actually a ");
            sb_text(&error_text, p_unsupported_name);
            sb_text(&error_text, L" file, which is not supported (supported: ");
        }
        else
        {
            sb_text(&error_text, L"unrecognized container format (supported: ");
        }
        sb_text(&error_text, format_supported_list());
        sb_text(&error_text, L")");
        goto cleanup;
    }
    job.p_ops = p_ops;
    if (NULL != p_json)
    {
        json_begin_object(&job);
        if (0u == p_args->request.count)
        {
            sb_text(p_json, L",");
            json_add_tags(&job);
            ok = true;
        }
        else
        {
            ok = run_edit(&job, &p_args->request);
        }
        sb_text(p_json, L"}");
        goto cleanup;
    }
    print_file_banner(p_path, &input_file, p_ops);
    if (0u == p_args->request.count)
    {
        print_tag_summary(&input_file, p_ops);
        ok = true;
        if (false == p_args->summary_only)
        {
            ok = format_print_tree(&input_file, p_ops);
        }
    }
    else
    {
        ok = run_edit(&job, &p_args->request);
    }

cleanup:
    if (NULL != error_text.p_data)
    {
        if (NULL != p_json)
        {
            json_begin_object(&job);
            sb_text(p_json, L",\"error\":");
            sb_json_string(p_json, error_text.p_data);
            sb_text(p_json, L"}");
        }
        else
        {
            con_write(L"Error: ");
            con_write(p_path);
            con_write(L": ");
            con_write(error_text.p_data);
            con_write_line(L".");
        }
    }
    sb_free(&error_text);
    file_close(&input_file);

    return ok;
}

void entry_main(void)
{
    uint32_t exit_code = MAIN_EXIT_FAILURE;
    int argument_count = 0;
    wchar_t ** pp_arguments = NULL;
    app_args_t args = { 0 };
    str_builder_t json = { 0 };
    uint32_t index = 0u;
    uint32_t failures = 0u;

    con_init();
    pp_arguments = CommandLineToArgvW(GetCommandLineW(), &argument_count);
    if (NULL == pp_arguments)
    {
        con_write_line(L"Error: could not read the command line.");
        goto cleanup;
    }
    if (false == parse_arguments(argument_count, pp_arguments, &args))
    {
        if (true == args.usage_error)
        {
            exit_code = MAIN_EXIT_USAGE;
        }
        goto cleanup;
    }
    if (true == args.help_requested)
    {
        print_usage();
        exit_code = MAIN_EXIT_SUCCESS;
        goto cleanup;
    }
    if (true == args.keys_requested)
    {
        print_keys();
        exit_code = MAIN_EXIT_SUCCESS;
        goto cleanup;
    }
    if (true == args.json_output)
    {
        sb_text(&json, L"[");
    }
    for (index = 0u; index < args.paths.count; index++)
    {
        if ((true == args.json_output) && (0u != index))
        {
            sb_text(&json, L",");
        }
        if ((false == args.json_output) && (0u != index))
        {
            con_write_line(NULL);
        }
        if (false == process_file(args.paths.pp_paths[index], &args, (true == args.json_output) ? &json : NULL))
        {
            failures++;
        }
    }
    if (true == args.json_output)
    {
        sb_text(&json, L"]");
        con_write_line(json.p_data);
    }
    exit_code = (0u == failures) ? MAIN_EXIT_SUCCESS : MAIN_EXIT_FAILURE;

cleanup:
    sb_free(&json);
    path_list_free(&args.paths);
    mem_free(args.request.p_items);
    if (NULL != pp_arguments)
    {
        LocalFree(pp_arguments);
    }
    ExitProcess(exit_code);
}

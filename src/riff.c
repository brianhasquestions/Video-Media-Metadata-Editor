#include "riff.h"

#define RIFF_CHUNK_SIZE_OFFSET (4u)
#define RIFF_LIST_TYPE_OFFSET (8u)
#define RIFF_SIZE_FIELD_SIZE (4u)
#define RIFF_INFO_VALUE_MAX (65536u)
#define RIFF_SIZE_FIELD_MAX (0xFFFFFFFFull)
#define RIFF_DELETED_ENTRY (0u)
#define RIFF_INFO_SET_INITIAL (8u)

typedef struct
{
    uint32_t fourcc;
    uint8_t * p_text;
    uint64_t size;
} info_entry_t;

typedef struct
{
    info_entry_t * p_entries;
    uint32_t count;
    uint32_t capacity;
} info_set_t;

typedef struct
{
    uint32_t fourcc;
    const wchar_t * p_name;
} info_name_t;

static const info_name_t g_info_names[] =
{
    { MAKE_FOURCC('I', 'N', 'A', 'M'), L"title" },
    { MAKE_FOURCC('I', 'A', 'R', 'T'), L"artist" },
    { MAKE_FOURCC('I', 'P', 'R', 'D'), L"album/product" },
    { MAKE_FOURCC('I', 'C', 'R', 'D'), L"creation date" },
    { MAKE_FOURCC('I', 'C', 'M', 'T'), L"comment" },
    { MAKE_FOURCC('I', 'G', 'N', 'R'), L"genre" },
    { MAKE_FOURCC('I', 'S', 'F', 'T'), L"software" },
    { MAKE_FOURCC('I', 'C', 'O', 'P'), L"copyright" },
    { MAKE_FOURCC('I', 'E', 'N', 'G'), L"engineer" },
    { MAKE_FOURCC('I', 'K', 'E', 'Y'), L"keywords" },
    { MAKE_FOURCC('I', 'L', 'N', 'G'), L"language" },
    { MAKE_FOURCC('I', 'S', 'B', 'J'), L"subject/description" },
    { MAKE_FOURCC('I', 'A', 'R', 'L'), L"archival location" },
    { MAKE_FOURCC('I', 'T', 'C', 'H'), L"technician" },
    { MAKE_FOURCC('I', 'S', 'R', 'C'), L"source" },
    { MAKE_FOURCC('I', 'P', 'R', 'T'), L"part/track" },
    { MAKE_FOURCC('I', 'M', 'E', 'D'), L"medium" },
    { MAKE_FOURCC('I', 'S', 'R', 'F'), L"source form" },
    { MAKE_FOURCC('I', 'C', 'M', 'S'), L"commissioned" },
    { MAKE_FOURCC('I', 'T', 'R', 'K'), L"track number" },
};

const wchar_t * riff_info_name(uint32_t fourcc)
{
    const wchar_t * p_name = NULL;
    uint32_t index = 0u;

    for (index = 0u; index < (uint32_t)(sizeof(g_info_names) / sizeof(g_info_names[0])); index++)
    {
        if (fourcc == g_info_names[index].fourcc)
        {
            p_name = g_info_names[index].p_name;
            goto cleanup;
        }
    }

cleanup:

    return p_name;
}

bool riff_read_chunk(file_t * p_file, const riff_range_t * p_range, riff_chunk_t * p_chunk)
{
    bool ok = false;
    byte_span_t header = { 0 };
    uint64_t available = 0u;
    uint32_t data_size = 0u;

    p_chunk->valid = false;
    p_chunk->offset = p_range->start;
    available = p_range->end - p_range->start;
    if (RIFF_CHUNK_HEADER_SIZE > available)
    {
        goto cleanup;
    }
    if (false == span_alloc(&header, RIFF_LIST_HEADER_SIZE))
    {
        goto cleanup;
    }
    header.size = (RIFF_LIST_HEADER_SIZE > available) ? available : RIFF_LIST_HEADER_SIZE;
    if (false == file_read_at(p_file, p_range->start, &header))
    {
        goto cleanup;
    }
    p_chunk->chunk_id = le_read_u32(header.p_data);
    data_size = le_read_u32(&header.p_data[RIFF_CHUNK_SIZE_OFFSET]);
    p_chunk->is_list = ((RIFF_ID_RIFF == p_chunk->chunk_id) || (RIFF_ID_LIST == p_chunk->chunk_id));
    p_chunk->list_type = 0u;
    p_chunk->payload_offset = p_range->start + RIFF_CHUNK_HEADER_SIZE;
    if (true == p_chunk->is_list)
    {
        if (RIFF_LIST_HEADER_SIZE > header.size)
        {
            goto cleanup;
        }
        p_chunk->list_type = le_read_u32(&header.p_data[RIFF_LIST_TYPE_OFFSET]);
        p_chunk->payload_offset = p_range->start + RIFF_LIST_HEADER_SIZE;
    }
    p_chunk->end = p_range->start + RIFF_CHUNK_HEADER_SIZE + data_size;
    p_chunk->next = p_chunk->end + (data_size & 1u);
    if (p_chunk->end > p_range->end)
    {
        goto cleanup;
    }
    if (p_chunk->payload_offset > p_chunk->end)
    {
        goto cleanup;
    }
    p_chunk->valid = true;
    ok = true;

cleanup:
    span_free(&header);

    return ok;
}

bool riff_read_chunk_data(file_t * p_file, const riff_chunk_t * p_chunk, byte_span_t * p_span)
{
    bool ok = false;
    uint64_t data_size = 0u;

    p_span->p_data = NULL;
    p_span->size = 0u;
    data_size = p_chunk->end - p_chunk->payload_offset;
    if (0u == data_size)
    {
        goto cleanup;
    }
    if (RIFF_DETAIL_READ_MAX < data_size)
    {
        data_size = RIFF_DETAIL_READ_MAX;
    }
    if (false == span_alloc(p_span, data_size))
    {
        goto cleanup;
    }
    ok = file_read_at(p_file, p_chunk->payload_offset, p_span);
    if (false == ok)
    {
        span_free(p_span);
    }

cleanup:

    return ok;
}

void riff_add_line(doc_node_t * p_node, str_builder_t * p_builder)
{
    doc_node_adopt(p_node, sb_take(p_builder));
}

void riff_add_info_value(const riff_chunk_t * p_chunk, doc_node_t * p_node, const byte_span_t * p_data)
{
    str_builder_t builder = { 0 };
    const wchar_t * p_name = NULL;

    p_name = riff_info_name(p_chunk->chunk_id);
    sb_text(&builder, (NULL != p_name) ? p_name : L"value");
    sb_text(&builder, L": \"");
    sb_text_span_auto(&builder, p_data);
    sb_text(&builder, L"\"");
    riff_add_line(p_node, &builder);
}

static doc_node_t * riff_chunk_node(const riff_chunk_t * p_chunk, doc_node_t * p_parent)
{
    str_builder_t builder = { 0 };

    sb_text(&builder, L"[");
    sb_fourcc(&builder, p_chunk->chunk_id);
    if (true == p_chunk->is_list)
    {
        sb_text(&builder, L":");
        sb_fourcc(&builder, p_chunk->list_type);
    }
    sb_text(&builder, L"]  size=");
    sb_u64(&builder, p_chunk->end - p_chunk->offset);
    sb_bytes_paren(&builder, p_chunk->end - p_chunk->offset, PLATFORM_BYTES_PER_MIB);
    sb_text(&builder, L"  offset=");
    sb_u64(&builder, p_chunk->offset);

    return doc_node_adopt(p_parent, sb_take(&builder));
}

bool riff_walk(riff_ctx_t * p_ctx, const riff_range_t * p_range, doc_node_t * p_parent)
{
    bool ok = true;
    uint64_t offset = 0u;
    riff_range_t cursor = { 0 };
    riff_range_t child = { 0 };
    riff_chunk_t chunk = { 0 };
    doc_node_t * p_node = NULL;
    bool descend = false;

    offset = p_range->start;
    while ((offset + RIFF_CHUNK_HEADER_SIZE) <= p_range->end)
    {
        cursor.start = offset;
        cursor.end = p_range->end;
        cursor.parent_type = p_range->parent_type;
        if (false == riff_read_chunk(p_ctx->p_file, &cursor, &chunk))
        {
            doc_node_add(p_parent, L"(invalid chunk header - stopping at this level)");
            ok = false;
            goto cleanup;
        }
        p_node = riff_chunk_node(&chunk, p_parent);
        if (NULL == p_node)
        {
            ok = false;
            goto cleanup;
        }
        p_ctx->parent_type = p_range->parent_type;
        if (NULL != p_ctx->detail)
        {
            p_ctx->detail(p_ctx, &chunk, p_node);
        }
        descend = chunk.is_list;
        if ((0u != p_ctx->skip_list_type) && (p_ctx->skip_list_type == chunk.list_type))
        {
            descend = false;
            doc_node_add(p_node, L"(interleaved stream data - not expanded)");
        }
        if (true == descend)
        {
            child.start = chunk.payload_offset;
            child.end = chunk.end;
            child.parent_type = chunk.list_type;
            riff_walk(p_ctx, &child, p_node);
        }
        offset = chunk.next;
    }

cleanup:

    return ok;
}

static bool info_set_add(info_set_t * p_set, uint32_t fourcc, byte_span_t * p_text)
{
    bool ok = false;
    info_entry_t * p_grown = NULL;
    uint32_t new_capacity = 0u;

    if (p_set->count == p_set->capacity)
    {
        new_capacity = (0u == p_set->capacity) ? RIFF_INFO_SET_INITIAL : (p_set->capacity * PLATFORM_GROWTH_FACTOR);
        p_grown = (info_entry_t *)mem_realloc(p_set->p_entries, (uint64_t)new_capacity * sizeof(info_entry_t));
        if (NULL == p_grown)
        {
            goto cleanup;
        }
        p_set->p_entries = p_grown;
        p_set->capacity = new_capacity;
    }
    p_set->p_entries[p_set->count].fourcc = fourcc;
    p_set->p_entries[p_set->count].p_text = p_text->p_data;
    p_set->p_entries[p_set->count].size = p_text->size;
    p_set->count++;
    p_text->p_data = NULL;
    p_text->size = 0u;
    ok = true;

cleanup:

    return ok;
}

static void info_set_free(info_set_t * p_set)
{
    uint32_t index = 0u;

    if (NULL == p_set)
    {
        return;
    }
    for (index = 0u; index < p_set->count; index++)
    {
        mem_free(p_set->p_entries[index].p_text);
    }
    mem_free(p_set->p_entries);
    p_set->p_entries = NULL;
    p_set->count = 0u;
    p_set->capacity = 0u;
}

static info_entry_t * info_set_find(info_set_t * p_set, uint32_t fourcc)
{
    info_entry_t * p_found = NULL;
    uint32_t index = 0u;

    for (index = 0u; index < p_set->count; index++)
    {
        if (fourcc == p_set->p_entries[index].fourcc)
        {
            p_found = &p_set->p_entries[index];
            goto cleanup;
        }
    }

cleanup:

    return p_found;
}

static bool riff_collect_info(file_t * p_file, const riff_chunk_t * p_info, info_set_t * p_set)
{
    bool ok = false;
    uint64_t offset = 0u;
    riff_range_t cursor = { 0 };
    riff_chunk_t chunk = { 0 };
    byte_span_t text = { 0 };

    offset = p_info->payload_offset;
    while ((offset + RIFF_CHUNK_HEADER_SIZE) <= p_info->end)
    {
        cursor.start = offset;
        cursor.end = p_info->end;
        cursor.parent_type = RIFF_TYPE_INFO;
        if (false == riff_read_chunk(p_file, &cursor, &chunk))
        {
            goto cleanup;
        }
        if (RIFF_INFO_VALUE_MAX < (chunk.end - chunk.payload_offset))
        {
            goto cleanup;
        }
        if (chunk.end > chunk.payload_offset)
        {
            if (false == span_alloc(&text, chunk.end - chunk.payload_offset))
            {
                goto cleanup;
            }
            if (false == file_read_at(p_file, chunk.payload_offset, &text))
            {
                goto cleanup;
            }
        }
        if (false == info_set_add(p_set, chunk.chunk_id, &text))
        {
            goto cleanup;
        }
        offset = chunk.next;
    }
    ok = true;

cleanup:
    span_free(&text);

    return ok;
}

static bool riff_apply_edits(info_set_t * p_set, const edit_request_t * p_request)
{
    bool ok = false;
    uint32_t index = 0u;
    const edit_item_t * p_item = NULL;
    info_entry_t * p_entry = NULL;
    byte_span_t utf8_text = { 0 };
    byte_span_t with_nul = { 0 };

    for (index = 0u; index < p_request->count; index++)
    {
        p_item = &p_request->p_items[index];
        p_entry = info_set_find(p_set, p_item->p_key->riff_fourcc);
        if (true == p_item->remove)
        {
            if (NULL != p_entry)
            {
                p_entry->fourcc = RIFF_DELETED_ENTRY;
            }
            continue;
        }
        if (false == wide_to_utf8(p_item->p_value, &utf8_text))
        {
            goto cleanup;
        }
        if (false == span_alloc(&with_nul, utf8_text.size + 1u))
        {
            goto cleanup;
        }
        mem_copy(with_nul.p_data, utf8_text.p_data, utf8_text.size);
        with_nul.p_data[utf8_text.size] = 0u;
        span_free(&utf8_text);
        if (NULL != p_entry)
        {
            mem_free(p_entry->p_text);
            p_entry->p_text = with_nul.p_data;
            p_entry->size = with_nul.size;
            with_nul.p_data = NULL;
            with_nul.size = 0u;
        }
        else
        {
            if (false == info_set_add(p_set, p_item->p_key->riff_fourcc, &with_nul))
            {
                goto cleanup;
            }
        }
    }
    ok = true;

cleanup:
    span_free(&utf8_text);
    span_free(&with_nul);

    return ok;
}

static bool riff_build_info_bytes(info_set_t * p_set, byte_buffer_t * p_out)
{
    bool ok = false;
    uint32_t index = 0u;
    uint32_t live_count = 0u;
    uint8_t * p_header = NULL;
    const uint8_t pad_byte = 0u;
    const info_entry_t * p_entry = NULL;

    p_header = (uint8_t *)mem_alloc(RIFF_LIST_HEADER_SIZE);
    if (NULL == p_header)
    {
        goto cleanup;
    }
    for (index = 0u; index < p_set->count; index++)
    {
        if (RIFF_DELETED_ENTRY != p_set->p_entries[index].fourcc)
        {
            live_count++;
        }
    }
    if (0u == live_count)
    {
        ok = true;
        goto cleanup;
    }
    le_write_u32(p_header, RIFF_ID_LIST);
    le_write_u32(&p_header[RIFF_CHUNK_SIZE_OFFSET], 0u);
    le_write_u32(&p_header[RIFF_LIST_TYPE_OFFSET], RIFF_TYPE_INFO);
    if (false == buf_append(p_out, p_header, RIFF_LIST_HEADER_SIZE))
    {
        goto cleanup;
    }
    for (index = 0u; index < p_set->count; index++)
    {
        p_entry = &p_set->p_entries[index];
        if (RIFF_DELETED_ENTRY == p_entry->fourcc)
        {
            continue;
        }
        le_write_u32(p_header, p_entry->fourcc);
        le_write_u32(&p_header[RIFF_CHUNK_SIZE_OFFSET], (uint32_t)p_entry->size);
        if (false == buf_append(p_out, p_header, RIFF_CHUNK_HEADER_SIZE))
        {
            goto cleanup;
        }
        if (false == buf_append(p_out, p_entry->p_text, p_entry->size))
        {
            goto cleanup;
        }
        if (0u != (p_entry->size & 1u))
        {
            if (false == buf_append(p_out, &pad_byte, 1u))
            {
                goto cleanup;
            }
        }
    }
    le_write_u32(&p_out->p_data[RIFF_CHUNK_SIZE_OFFSET], (uint32_t)(p_out->size - RIFF_CHUNK_HEADER_SIZE));
    ok = true;

cleanup:
    mem_free(p_header);

    return ok;
}

static bool riff_find_top_info(file_t * p_file, const riff_range_t * p_range, riff_chunk_t * p_info)
{
    bool ok = false;
    uint64_t offset = 0u;
    riff_range_t cursor = { 0 };
    riff_chunk_t chunk = { 0 };

    p_info->valid = false;
    offset = p_range->start;
    while ((offset + RIFF_CHUNK_HEADER_SIZE) <= p_range->end)
    {
        cursor.start = offset;
        cursor.end = p_range->end;
        cursor.parent_type = p_range->parent_type;
        if (false == riff_read_chunk(p_file, &cursor, &chunk))
        {
            goto cleanup;
        }
        if ((true == chunk.is_list) && (RIFF_TYPE_INFO == chunk.list_type))
        {
            *p_info = chunk;
            break;
        }
        offset = chunk.next;
    }
    ok = true;

cleanup:

    return ok;
}

typedef struct
{
    file_t * p_file;
    uint32_t form_type;
    uint64_t riff_end;
    riff_range_t top_range;
    riff_chunk_t info_chunk;
} riff_layout_t;

static bool riff_scan_layout(riff_layout_t * p_layout, bool strict)
{
    bool ok = false;
    byte_span_t riff_header = { 0 };

    if (false == span_alloc(&riff_header, RIFF_LIST_HEADER_SIZE))
    {
        goto cleanup;
    }
    if (false == file_read_at(p_layout->p_file, 0u, &riff_header))
    {
        goto cleanup;
    }
    if ((RIFF_ID_RIFF != le_read_u32(riff_header.p_data)) || (p_layout->form_type != le_read_u32(&riff_header.p_data[RIFF_LIST_TYPE_OFFSET])))
    {
        con_write_line(L"Error: not a RIFF file of the expected form type.");
        goto cleanup;
    }
    p_layout->riff_end = (uint64_t)RIFF_CHUNK_HEADER_SIZE + le_read_u32(&riff_header.p_data[RIFF_CHUNK_SIZE_OFFSET]);
    p_layout->riff_end += (p_layout->riff_end & 1u);
    if (p_layout->riff_end > p_layout->p_file->size)
    {
        if (true == strict)
        {
            con_write_line(L"Error: RIFF size extends past the end of the file; refusing to edit.");
            goto cleanup;
        }
        p_layout->riff_end = p_layout->p_file->size;
    }
    if ((true == strict) && (p_layout->p_file->size >= (p_layout->riff_end + RIFF_CHUNK_HEADER_SIZE)))
    {
        con_write_line(L"Error: data follows the RIFF chunk (OpenDML multi-RIFF or trailing content); this file is not supported for editing.");
        goto cleanup;
    }
    p_layout->top_range.start = RIFF_LIST_HEADER_SIZE;
    p_layout->top_range.end = p_layout->riff_end;
    p_layout->top_range.parent_type = p_layout->form_type;
    if (false == riff_find_top_info(p_layout->p_file, &p_layout->top_range, &p_layout->info_chunk))
    {
        con_write_line(L"Error: could not parse the top-level chunk structure.");
        goto cleanup;
    }
    ok = true;

cleanup:
    span_free(&riff_header);

    return ok;
}

bool riff_read_tags(file_t * p_file, uint32_t form_type, tag_set_t * p_tags)
{
    bool ok = false;
    riff_layout_t layout = { 0 };
    info_set_t info_set = { 0 };
    byte_span_t text = { 0 };
    str_builder_t builder = { 0 };
    str_builder_t capture = { 0 };
    uint32_t index = 0u;
    const meta_key_t * p_key = NULL;

    if ((NULL == p_file) || (NULL == p_tags))
    {
        goto cleanup;
    }
    layout.p_file = p_file;
    layout.form_type = form_type;
    con_capture_begin(&capture);
    ok = riff_scan_layout(&layout, false);
    con_capture_end();
    if (false == ok)
    {
        goto cleanup;
    }
    if (false == layout.info_chunk.valid)
    {
        goto cleanup;
    }
    if (false == riff_collect_info(p_file, &layout.info_chunk, &info_set))
    {
        ok = false;
        goto cleanup;
    }
    for (index = 0u; index < info_set.count; index++)
    {
        p_key = meta_key_by_riff(info_set.p_entries[index].fourcc);
        if ((NULL == p_key) || (NULL != tag_set_get(p_tags, p_key)))
        {
            continue;
        }
        text.p_data = info_set.p_entries[index].p_text;
        text.size = info_set.p_entries[index].size;
        sb_text_span_auto(&builder, &text);
        if (false == tag_set_add(p_tags, p_key, sb_take(&builder)))
        {
            ok = false;
            goto cleanup;
        }
    }

cleanup:
    con_capture_end();
    sb_free(&capture);
    sb_free(&builder);
    info_set_free(&info_set);

    return ok;
}

static bool riff_write_output(const riff_layout_t * p_layout, const byte_buffer_t * p_info_bytes, const wchar_t * p_temp_path)
{
    bool ok = false;
    file_t temp_file = { 0 };
    file_copy_t copy = { 0 };
    byte_span_t patch_span = { 0 };
    byte_span_t info_span = { 0 };
    uint64_t head_size = 0u;
    uint64_t new_riff_size = 0u;
    bool info_at_end = false;

    temp_file.h_file = INVALID_HANDLE_VALUE;
    if (false == span_alloc(&patch_span, RIFF_SIZE_FIELD_SIZE))
    {
        goto cleanup;
    }
    if (false == file_create(p_temp_path, &temp_file))
    {
        con_write_line(L"Error: could not create the temporary output file.");
        goto cleanup;
    }
    info_at_end = ((true == p_layout->info_chunk.valid) && (p_layout->info_chunk.next >= p_layout->riff_end));
    head_size = (true == info_at_end) ? p_layout->info_chunk.offset : p_layout->riff_end;
    copy.p_source = p_layout->p_file;
    copy.p_target = &temp_file;
    if (false == file_copy_range(&copy, 0u, head_size))
    {
        goto cleanup;
    }
    if ((true == p_layout->info_chunk.valid) && (false == info_at_end))
    {
        le_write_u32(patch_span.p_data, RIFF_ID_JUNK);
        if (false == file_write_at(&temp_file, p_layout->info_chunk.offset, &patch_span))
        {
            goto cleanup;
        }
    }
    if (0u != p_info_bytes->size)
    {
        info_span.p_data = p_info_bytes->p_data;
        info_span.size = p_info_bytes->size;
        if (false == file_append(&temp_file, &info_span))
        {
            goto cleanup;
        }
    }
    new_riff_size = temp_file.size - RIFF_CHUNK_HEADER_SIZE;
    if (RIFF_SIZE_FIELD_MAX < new_riff_size)
    {
        con_write_line(L"Error: the resulting file would exceed the RIFF 4 GiB limit.");
        goto cleanup;
    }
    le_write_u32(patch_span.p_data, (uint32_t)new_riff_size);
    if (false == file_write_at(&temp_file, RIFF_CHUNK_SIZE_OFFSET, &patch_span))
    {
        goto cleanup;
    }
    ok = true;

cleanup:
    file_close(&temp_file);
    span_free(&patch_span);

    return ok;
}

bool riff_edit(const wchar_t * p_path, uint32_t form_type, const edit_request_t * p_request)
{
    bool ok = false;
    file_t input_file = { 0 };
    riff_layout_t layout = { 0 };
    info_set_t info_set = { 0 };
    byte_buffer_t info_bytes = { 0 };
    wchar_t * p_temp_path = NULL;
    bool file_opened = false;
    bool temp_created = false;

    input_file.h_file = INVALID_HANDLE_VALUE;
    if ((NULL == p_path) || (NULL == p_request))
    {
        goto cleanup;
    }
    if (false == file_open(p_path, false, &input_file))
    {
        con_write_line(L"Error: could not open the file for reading.");
        goto cleanup;
    }
    file_opened = true;
    layout.p_file = &input_file;
    layout.form_type = form_type;
    if (false == riff_scan_layout(&layout, true))
    {
        goto cleanup;
    }
    if (true == layout.info_chunk.valid)
    {
        if (false == riff_collect_info(&input_file, &layout.info_chunk, &info_set))
        {
            con_write_line(L"Error: could not read the existing INFO list.");
            goto cleanup;
        }
    }
    if (false == riff_apply_edits(&info_set, p_request))
    {
        con_write_line(L"Error: failed to apply a metadata edit.");
        goto cleanup;
    }
    if (false == buf_init(&info_bytes, 0u))
    {
        goto cleanup;
    }
    if (false == riff_build_info_bytes(&info_set, &info_bytes))
    {
        con_write_line(L"Error: failed to build the new INFO list.");
        goto cleanup;
    }
    if (true == p_request->dry_run)
    {
        con_write(L"Dry run: would rewrite the file with a ");
        con_write_u64(info_bytes.size);
        con_write_line(L"-byte INFO list appended (stream data unchanged).");
        ok = true;
        goto cleanup;
    }
    p_temp_path = str_concat(p_path, L".vmtmp");
    if (NULL == p_temp_path)
    {
        goto cleanup;
    }
    temp_created = true;
    if (false == riff_write_output(&layout, &info_bytes, p_temp_path))
    {
        goto cleanup;
    }
    file_close(&input_file);
    file_opened = false;
    if (false == file_replace(p_temp_path, p_path, p_request->keep_backup))
    {
        con_write_line(L"Error: could not replace the original file.");
        goto cleanup;
    }
    temp_created = false;
    con_write_line(L"Updated: file rewritten with a new INFO list (stream data and index offsets unchanged).");
    ok = true;

cleanup:
    if (true == file_opened)
    {
        file_close(&input_file);
    }
    if (true == temp_created)
    {
        DeleteFileW(p_temp_path);
    }
    mem_free(p_temp_path);
    buf_free(&info_bytes);
    info_set_free(&info_set);

    return ok;
}

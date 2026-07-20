#include "avi.h"

#define AVI_CHUNK_HEADER_SIZE (8u)
#define AVI_LIST_HEADER_SIZE (12u)
#define AVI_RIFF_SIZE_OFFSET (4u)
#define AVI_DETAIL_READ_MAX (1024u)
#define AVI_INFO_VALUE_MAX (65536u)
#define AVI_IDX1_ENTRY_SIZE (16u)
#define AVI_MICROSECONDS_PER_SECOND (1000000u)
#define AVI_FPS_SCALE (100u)
#define AVI_SIZE_FIELD_MAX (0xFFFFFFFFull)
#define AVI_DELETED_ENTRY (0u)

#define AVI_ID_RIFF MAKE_FOURCC('R', 'I', 'F', 'F')
#define AVI_ID_LIST MAKE_FOURCC('L', 'I', 'S', 'T')
#define AVI_ID_JUNK MAKE_FOURCC('J', 'U', 'N', 'K')
#define AVI_TYPE_AVI MAKE_FOURCC('A', 'V', 'I', ' ')
#define AVI_TYPE_HDRL MAKE_FOURCC('h', 'd', 'r', 'l')
#define AVI_TYPE_STRL MAKE_FOURCC('s', 't', 'r', 'l')
#define AVI_TYPE_MOVI MAKE_FOURCC('m', 'o', 'v', 'i')
#define AVI_TYPE_INFO MAKE_FOURCC('I', 'N', 'F', 'O')
#define AVI_TYPE_ODML MAKE_FOURCC('o', 'd', 'm', 'l')
#define AVI_ID_AVIH MAKE_FOURCC('a', 'v', 'i', 'h')
#define AVI_ID_STRH MAKE_FOURCC('s', 't', 'r', 'h')
#define AVI_ID_STRF MAKE_FOURCC('s', 't', 'r', 'f')
#define AVI_ID_IDX1 MAKE_FOURCC('i', 'd', 'x', '1')
#define AVI_ID_DMLH MAKE_FOURCC('d', 'm', 'l', 'h')
#define AVI_STREAM_VIDS MAKE_FOURCC('v', 'i', 'd', 's')
#define AVI_STREAM_AUDS MAKE_FOURCC('a', 'u', 'd', 's')

#define AVI_WAVE_FORMAT_PCM (0x0001u)
#define AVI_WAVE_FORMAT_MP3 (0x0055u)
#define AVI_WAVE_FORMAT_AAC (0x00FFu)
#define AVI_WAVE_FORMAT_AC3 (0x2000u)
#define AVI_WAVE_FORMAT_WMA (0x0161u)

typedef struct
{
    file_t * p_file;
    uint32_t stream_type;
    uint32_t parent_type;
} avi_ctx_t;

typedef struct
{
    uint64_t start;
    uint64_t end;
    uint32_t parent_type;
} avi_range_t;

typedef struct
{
    uint64_t offset;
    uint64_t payload_offset;
    uint64_t end;
    uint64_t next;
    uint32_t chunk_id;
    uint32_t list_type;
    bool is_list;
    bool valid;
} avi_chunk_t;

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
};

static const wchar_t * avi_info_name(uint32_t fourcc)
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

static bool avi_read_chunk(file_t * p_file, const avi_range_t * p_range, avi_chunk_t * p_chunk)
{
    bool ok = false;
    byte_span_t header = { 0 };
    uint64_t available = 0u;
    uint32_t data_size = 0u;

    p_chunk->valid = false;
    p_chunk->offset = p_range->start;
    available = p_range->end - p_range->start;
    if (AVI_CHUNK_HEADER_SIZE > available)
    {
        goto cleanup;
    }
    if (false == span_alloc(&header, AVI_LIST_HEADER_SIZE))
    {
        goto cleanup;
    }
    header.size = (available < AVI_LIST_HEADER_SIZE) ? available : AVI_LIST_HEADER_SIZE;
    if (false == file_read_at(p_file, p_range->start, &header))
    {
        goto cleanup;
    }
    p_chunk->chunk_id = le_read_u32(header.p_data);
    data_size = le_read_u32(&header.p_data[4]);
    p_chunk->is_list = ((AVI_ID_RIFF == p_chunk->chunk_id) || (AVI_ID_LIST == p_chunk->chunk_id));
    p_chunk->list_type = 0u;
    p_chunk->payload_offset = p_range->start + AVI_CHUNK_HEADER_SIZE;
    if (true == p_chunk->is_list)
    {
        if (AVI_LIST_HEADER_SIZE > header.size)
        {
            goto cleanup;
        }
        p_chunk->list_type = le_read_u32(&header.p_data[8]);
        p_chunk->payload_offset = p_range->start + AVI_LIST_HEADER_SIZE;
    }
    p_chunk->end = p_range->start + AVI_CHUNK_HEADER_SIZE + data_size;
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

static bool avi_read_chunk_data(file_t * p_file, const avi_chunk_t * p_chunk, byte_span_t * p_span)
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
    if (AVI_DETAIL_READ_MAX < data_size)
    {
        data_size = AVI_DETAIL_READ_MAX;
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

static void avi_add_line(doc_node_t * p_node, str_builder_t * p_builder)
{
    doc_node_adopt(p_node, sb_take(p_builder));
}

static void avi_sb_fps(str_builder_t * p_builder, uint64_t numerator, uint64_t denominator)
{
    uint64_t fps_scaled = 0u;

    if (0u == denominator)
    {
        sb_text(p_builder, L"?");

        return;
    }
    fps_scaled = (numerator * AVI_FPS_SCALE) / denominator;
    sb_u64(p_builder, fps_scaled / AVI_FPS_SCALE);
    sb_text(p_builder, L".");
    sb_u64(p_builder, fps_scaled % AVI_FPS_SCALE);
}

static void avi_add_avih(doc_node_t * p_node, const byte_span_t * p_data)
{
    str_builder_t builder = { 0 };

    if (40u > p_data->size)
    {
        return;
    }
    sb_text(&builder, L"frame rate: ");
    avi_sb_fps(&builder, AVI_MICROSECONDS_PER_SECOND, le_read_u32(p_data->p_data));
    sb_text(&builder, L" fps");
    avi_add_line(p_node, &builder);
    sb_text(&builder, L"total frames: ");
    sb_u64(&builder, le_read_u32(&p_data->p_data[16]));
    avi_add_line(p_node, &builder);
    sb_text(&builder, L"streams: ");
    sb_u64(&builder, le_read_u32(&p_data->p_data[24]));
    avi_add_line(p_node, &builder);
    sb_text(&builder, L"dimensions: ");
    sb_u64(&builder, le_read_u32(&p_data->p_data[32]));
    sb_text(&builder, L" x ");
    sb_u64(&builder, le_read_u32(&p_data->p_data[36]));
    avi_add_line(p_node, &builder);
    sb_text(&builder, L"flags: ");
    sb_hex(&builder, le_read_u32(&p_data->p_data[12]), 8u);
    avi_add_line(p_node, &builder);
}

static void avi_add_strh(avi_ctx_t * p_ctx, doc_node_t * p_node, const byte_span_t * p_data)
{
    str_builder_t builder = { 0 };
    uint32_t scale = 0u;
    uint32_t rate = 0u;

    if (36u > p_data->size)
    {
        return;
    }
    p_ctx->stream_type = le_read_u32(p_data->p_data);
    scale = le_read_u32(&p_data->p_data[20]);
    rate = le_read_u32(&p_data->p_data[24]);
    sb_text(&builder, L"stream type: ");
    sb_fourcc(&builder, p_ctx->stream_type);
    avi_add_line(p_node, &builder);
    sb_text(&builder, L"handler: ");
    sb_fourcc(&builder, le_read_u32(&p_data->p_data[4]));
    avi_add_line(p_node, &builder);
    sb_text(&builder, L"rate/scale: ");
    sb_u64(&builder, rate);
    sb_text(&builder, L"/");
    sb_u64(&builder, scale);
    if (AVI_STREAM_VIDS == p_ctx->stream_type)
    {
        sb_text(&builder, L" (");
        avi_sb_fps(&builder, rate, scale);
        sb_text(&builder, L" fps)");
    }
    avi_add_line(p_node, &builder);
    sb_text(&builder, L"length: ");
    sb_u64(&builder, le_read_u32(&p_data->p_data[32]));
    sb_text(&builder, L" units");
    avi_add_line(p_node, &builder);
}

static void avi_add_strf_video(doc_node_t * p_node, const byte_span_t * p_data)
{
    str_builder_t builder = { 0 };

    if (20u > p_data->size)
    {
        return;
    }
    sb_text(&builder, L"dimensions: ");
    sb_u64(&builder, le_read_u32(&p_data->p_data[4]));
    sb_text(&builder, L" x ");
    sb_u64(&builder, le_read_u32(&p_data->p_data[8]));
    avi_add_line(p_node, &builder);
    sb_text(&builder, L"bit depth: ");
    sb_u64(&builder, le_read_u16(&p_data->p_data[14]));
    avi_add_line(p_node, &builder);
    sb_text(&builder, L"compression: ");
    sb_fourcc(&builder, le_read_u32(&p_data->p_data[16]));
    avi_add_line(p_node, &builder);
}

static void avi_add_strf_audio(doc_node_t * p_node, const byte_span_t * p_data)
{
    str_builder_t builder = { 0 };
    uint16_t format_tag = 0u;
    const wchar_t * p_format_name = NULL;

    if (16u > p_data->size)
    {
        return;
    }
    format_tag = le_read_u16(p_data->p_data);
    if (AVI_WAVE_FORMAT_PCM == format_tag)
    {
        p_format_name = L"PCM";
    }
    else if (AVI_WAVE_FORMAT_MP3 == format_tag)
    {
        p_format_name = L"MP3";
    }
    else if (AVI_WAVE_FORMAT_AAC == format_tag)
    {
        p_format_name = L"AAC";
    }
    else if (AVI_WAVE_FORMAT_AC3 == format_tag)
    {
        p_format_name = L"AC-3";
    }
    else if (AVI_WAVE_FORMAT_WMA == format_tag)
    {
        p_format_name = L"WMA";
    }
    else
    {
        p_format_name = NULL;
    }
    sb_text(&builder, L"format tag: ");
    sb_hex(&builder, format_tag, 4u);
    if (NULL != p_format_name)
    {
        sb_text(&builder, L" (");
        sb_text(&builder, p_format_name);
        sb_text(&builder, L")");
    }
    avi_add_line(p_node, &builder);
    sb_text(&builder, L"channels: ");
    sb_u64(&builder, le_read_u16(&p_data->p_data[2]));
    avi_add_line(p_node, &builder);
    sb_text(&builder, L"sample rate: ");
    sb_u64(&builder, le_read_u32(&p_data->p_data[4]));
    sb_text(&builder, L" Hz");
    avi_add_line(p_node, &builder);
    sb_text(&builder, L"bits/sample: ");
    sb_u64(&builder, le_read_u16(&p_data->p_data[14]));
    avi_add_line(p_node, &builder);
}

static void avi_add_info_value(const avi_chunk_t * p_chunk, doc_node_t * p_node, const byte_span_t * p_data)
{
    str_builder_t builder = { 0 };
    const wchar_t * p_name = NULL;

    p_name = avi_info_name(p_chunk->chunk_id);
    sb_text(&builder, (NULL != p_name) ? p_name : L"value");
    sb_text(&builder, L": \"");
    sb_ansi_span(&builder, p_data);
    sb_text(&builder, L"\"");
    avi_add_line(p_node, &builder);
}

static void avi_add_detail(avi_ctx_t * p_ctx, const avi_chunk_t * p_chunk, doc_node_t * p_node)
{
    str_builder_t builder = { 0 };
    byte_span_t data = { 0 };
    bool wanted = false;

    wanted = ((AVI_ID_AVIH == p_chunk->chunk_id) || (AVI_ID_STRH == p_chunk->chunk_id) || (AVI_ID_STRF == p_chunk->chunk_id) || (AVI_ID_DMLH == p_chunk->chunk_id) || (AVI_TYPE_INFO == p_ctx->parent_type));
    if (AVI_ID_IDX1 == p_chunk->chunk_id)
    {
        sb_text(&builder, L"index entries: ");
        sb_u64(&builder, (p_chunk->end - p_chunk->payload_offset) / AVI_IDX1_ENTRY_SIZE);
        avi_add_line(p_node, &builder);
    }
    if (false == wanted)
    {
        return;
    }
    if (false == avi_read_chunk_data(p_ctx->p_file, p_chunk, &data))
    {
        return;
    }
    if (AVI_ID_AVIH == p_chunk->chunk_id)
    {
        avi_add_avih(p_node, &data);
    }
    else if (AVI_ID_STRH == p_chunk->chunk_id)
    {
        avi_add_strh(p_ctx, p_node, &data);
    }
    else if (AVI_ID_STRF == p_chunk->chunk_id)
    {
        if (AVI_STREAM_VIDS == p_ctx->stream_type)
        {
            avi_add_strf_video(p_node, &data);
        }
        else if (AVI_STREAM_AUDS == p_ctx->stream_type)
        {
            avi_add_strf_audio(p_node, &data);
        }
    }
    else if (AVI_ID_DMLH == p_chunk->chunk_id)
    {
        if (4u <= data.size)
        {
            sb_text(&builder, L"total frames (odml): ");
            sb_u64(&builder, le_read_u32(data.p_data));
            avi_add_line(p_node, &builder);
        }
    }
    else
    {
        avi_add_info_value(p_chunk, p_node, &data);
    }
    span_free(&data);
}

static doc_node_t * avi_chunk_node(const avi_chunk_t * p_chunk, doc_node_t * p_parent)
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

static bool avi_walk(avi_ctx_t * p_ctx, const avi_range_t * p_range, doc_node_t * p_parent)
{
    bool ok = true;
    uint64_t offset = 0u;
    avi_range_t cursor = { 0 };
    avi_range_t child = { 0 };
    avi_chunk_t chunk = { 0 };
    doc_node_t * p_node = NULL;
    bool descend = false;

    offset = p_range->start;
    while ((offset + AVI_CHUNK_HEADER_SIZE) <= p_range->end)
    {
        cursor.start = offset;
        cursor.end = p_range->end;
        cursor.parent_type = p_range->parent_type;
        if (false == avi_read_chunk(p_ctx->p_file, &cursor, &chunk))
        {
            doc_node_add(p_parent, L"(invalid chunk header - stopping at this level)");
            ok = false;
            goto cleanup;
        }
        p_node = avi_chunk_node(&chunk, p_parent);
        if (NULL == p_node)
        {
            ok = false;
            goto cleanup;
        }
        p_ctx->parent_type = p_range->parent_type;
        avi_add_detail(p_ctx, &chunk, p_node);
        descend = chunk.is_list;
        if (AVI_TYPE_MOVI == chunk.list_type)
        {
            descend = false;
            doc_node_add(p_node, L"(interleaved stream data - not expanded)");
        }
        if (true == descend)
        {
            child.start = chunk.payload_offset;
            child.end = chunk.end;
            child.parent_type = chunk.list_type;
            avi_walk(p_ctx, &child, p_node);
        }
        offset = chunk.next;
    }

cleanup:

    return ok;
}

bool avi_build_tree(file_t * p_file, doc_node_t * p_parent)
{
    bool ok = false;
    avi_ctx_t ctx = { 0 };
    avi_range_t range = { 0 };

    if ((NULL == p_file) || (NULL == p_parent))
    {
        goto cleanup;
    }
    ctx.p_file = p_file;
    range.start = 0u;
    range.end = p_file->size;
    range.parent_type = 0u;
    ok = avi_walk(&ctx, &range, p_parent);

cleanup:

    return ok;
}

bool avi_view(file_t * p_file)
{
    bool ok = false;
    doc_node_t * p_root = NULL;

    p_root = doc_node_create(L"Chunk tree (RIFF/AVI):");
    if (NULL == p_root)
    {
        goto cleanup;
    }
    ok = avi_build_tree(p_file, p_root);
    doc_print(p_root);

cleanup:
    doc_free(p_root);

    return ok;
}

static bool info_set_add(info_set_t * p_set, uint32_t fourcc, byte_span_t * p_text)
{
    bool ok = false;
    info_entry_t * p_grown = NULL;
    uint32_t new_capacity = 0u;

    if (p_set->count == p_set->capacity)
    {
        new_capacity = (0u == p_set->capacity) ? 8u : (p_set->capacity * 2u);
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

static bool avi_collect_info(avi_ctx_t * p_ctx, const avi_chunk_t * p_info, info_set_t * p_set)
{
    bool ok = false;
    uint64_t offset = 0u;
    avi_range_t cursor = { 0 };
    avi_chunk_t chunk = { 0 };
    byte_span_t text = { 0 };

    offset = p_info->payload_offset;
    while ((offset + AVI_CHUNK_HEADER_SIZE) <= p_info->end)
    {
        cursor.start = offset;
        cursor.end = p_info->end;
        cursor.parent_type = AVI_TYPE_INFO;
        if (false == avi_read_chunk(p_ctx->p_file, &cursor, &chunk))
        {
            goto cleanup;
        }
        if (AVI_INFO_VALUE_MAX < (chunk.end - chunk.payload_offset))
        {
            goto cleanup;
        }
        if (chunk.end > chunk.payload_offset)
        {
            if (false == span_alloc(&text, chunk.end - chunk.payload_offset))
            {
                goto cleanup;
            }
            if (false == file_read_at(p_ctx->p_file, chunk.payload_offset, &text))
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

static bool avi_apply_edits(info_set_t * p_set, const edit_request_t * p_request)
{
    bool ok = false;
    uint32_t index = 0u;
    const edit_item_t * p_item = NULL;
    info_entry_t * p_entry = NULL;
    byte_span_t ansi_text = { 0 };
    byte_span_t with_nul = { 0 };

    for (index = 0u; index < p_request->count; index++)
    {
        p_item = &p_request->p_items[index];
        p_entry = info_set_find(p_set, p_item->p_key->avi_fourcc);
        if (true == p_item->remove)
        {
            if (NULL != p_entry)
            {
                p_entry->fourcc = AVI_DELETED_ENTRY;
            }
            continue;
        }
        if (false == wide_to_ansi(p_item->p_value, &ansi_text))
        {
            goto cleanup;
        }
        if (false == span_alloc(&with_nul, ansi_text.size + 1u))
        {
            goto cleanup;
        }
        mem_copy(with_nul.p_data, ansi_text.p_data, ansi_text.size);
        with_nul.p_data[ansi_text.size] = 0u;
        span_free(&ansi_text);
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
            if (false == info_set_add(p_set, p_item->p_key->avi_fourcc, &with_nul))
            {
                goto cleanup;
            }
        }
    }
    ok = true;

cleanup:
    span_free(&ansi_text);
    span_free(&with_nul);

    return ok;
}

static bool avi_build_info_bytes(info_set_t * p_set, byte_buffer_t * p_out)
{
    bool ok = false;
    uint32_t index = 0u;
    uint32_t live_count = 0u;
    uint8_t * p_header = NULL;
    const uint8_t pad_byte = 0u;
    const info_entry_t * p_entry = NULL;

    p_header = (uint8_t *)mem_alloc(AVI_LIST_HEADER_SIZE);
    if (NULL == p_header)
    {
        goto cleanup;
    }
    for (index = 0u; index < p_set->count; index++)
    {
        if (AVI_DELETED_ENTRY != p_set->p_entries[index].fourcc)
        {
            live_count++;
        }
    }
    if (0u == live_count)
    {
        ok = true;
        goto cleanup;
    }
    le_write_u32(p_header, AVI_ID_LIST);
    le_write_u32(&p_header[4], 0u);
    le_write_u32(&p_header[8], AVI_TYPE_INFO);
    if (false == buf_append(p_out, p_header, AVI_LIST_HEADER_SIZE))
    {
        goto cleanup;
    }
    for (index = 0u; index < p_set->count; index++)
    {
        p_entry = &p_set->p_entries[index];
        if (AVI_DELETED_ENTRY == p_entry->fourcc)
        {
            continue;
        }
        le_write_u32(p_header, p_entry->fourcc);
        le_write_u32(&p_header[4], (uint32_t)p_entry->size);
        if (false == buf_append(p_out, p_header, AVI_CHUNK_HEADER_SIZE))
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
    le_write_u32(&p_out->p_data[4], (uint32_t)(p_out->size - AVI_CHUNK_HEADER_SIZE));
    ok = true;

cleanup:
    mem_free(p_header);

    return ok;
}

static bool avi_find_top_info(avi_ctx_t * p_ctx, const avi_range_t * p_range, avi_chunk_t * p_info)
{
    bool ok = false;
    uint64_t offset = 0u;
    avi_range_t cursor = { 0 };
    avi_chunk_t chunk = { 0 };

    p_info->valid = false;
    offset = p_range->start;
    while ((offset + AVI_CHUNK_HEADER_SIZE) <= p_range->end)
    {
        cursor.start = offset;
        cursor.end = p_range->end;
        cursor.parent_type = p_range->parent_type;
        if (false == avi_read_chunk(p_ctx->p_file, &cursor, &chunk))
        {
            goto cleanup;
        }
        if ((true == chunk.is_list) && (AVI_TYPE_INFO == chunk.list_type))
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

bool avi_edit(file_t * p_file, const edit_request_t * p_request, const wchar_t * p_path)
{
    bool ok = false;
    avi_ctx_t ctx = { 0 };
    avi_range_t top_range = { 0 };
    avi_chunk_t info_chunk = { 0 };
    info_set_t info_set = { 0 };
    byte_buffer_t info_bytes = { 0 };
    byte_span_t riff_header = { 0 };
    byte_span_t patch_span = { 0 };
    file_t temp_file = { 0 };
    file_copy_t copy = { 0 };
    wchar_t * p_temp_path = NULL;
    uint64_t riff_end = 0u;
    uint64_t head_size = 0u;
    uint64_t new_riff_size = 0u;
    bool info_at_end = false;
    bool temp_created = false;

    temp_file.h_file = INVALID_HANDLE_VALUE;
    if ((NULL == p_file) || (NULL == p_request) || (NULL == p_path))
    {
        goto cleanup;
    }
    ctx.p_file = p_file;
    if (false == span_alloc(&riff_header, AVI_LIST_HEADER_SIZE))
    {
        goto cleanup;
    }
    if (false == file_read_at(p_file, 0u, &riff_header))
    {
        goto cleanup;
    }
    if ((AVI_ID_RIFF != le_read_u32(riff_header.p_data)) || (AVI_TYPE_AVI != le_read_u32(&riff_header.p_data[8])))
    {
        con_write_line(L"Error: not a RIFF/AVI file.");
        goto cleanup;
    }
    riff_end = 8ull + le_read_u32(&riff_header.p_data[4]);
    riff_end += (riff_end & 1u);
    if (riff_end > p_file->size)
    {
        con_write_line(L"Error: RIFF size extends past the end of the file; refusing to edit.");
        goto cleanup;
    }
    if (p_file->size >= (riff_end + AVI_CHUNK_HEADER_SIZE))
    {
        con_write_line(L"Error: OpenDML (multi-RIFF) AVI files are not supported for editing.");
        goto cleanup;
    }
    top_range.start = AVI_LIST_HEADER_SIZE;
    top_range.end = riff_end;
    top_range.parent_type = AVI_TYPE_AVI;
    if (false == avi_find_top_info(&ctx, &top_range, &info_chunk))
    {
        con_write_line(L"Error: could not parse the top-level chunk structure.");
        goto cleanup;
    }
    if (true == info_chunk.valid)
    {
        if (false == avi_collect_info(&ctx, &info_chunk, &info_set))
        {
            con_write_line(L"Error: could not read the existing INFO list.");
            goto cleanup;
        }
    }
    if (false == avi_apply_edits(&info_set, p_request))
    {
        con_write_line(L"Error: failed to apply a metadata edit.");
        goto cleanup;
    }
    if (false == buf_init(&info_bytes, 0u))
    {
        goto cleanup;
    }
    if (false == avi_build_info_bytes(&info_set, &info_bytes))
    {
        con_write_line(L"Error: failed to build the new INFO list.");
        goto cleanup;
    }
    p_temp_path = str_concat(p_path, L".vmtmp");
    if (NULL == p_temp_path)
    {
        goto cleanup;
    }
    if (false == file_create(p_temp_path, &temp_file))
    {
        con_write_line(L"Error: could not create the temporary output file.");
        goto cleanup;
    }
    temp_created = true;
    info_at_end = ((true == info_chunk.valid) && (info_chunk.next >= riff_end));
    head_size = (true == info_at_end) ? info_chunk.offset : riff_end;
    copy.p_source = p_file;
    copy.p_target = &temp_file;
    if (false == file_copy_range(&copy, 0u, head_size))
    {
        goto cleanup;
    }
    if ((true == info_chunk.valid) && (false == info_at_end))
    {
        patch_span.p_data = riff_header.p_data;
        patch_span.size = 4u;
        le_write_u32(patch_span.p_data, AVI_ID_JUNK);
        if (false == file_write_at(&temp_file, info_chunk.offset, &patch_span))
        {
            goto cleanup;
        }
    }
    if (0u != info_bytes.size)
    {
        patch_span.p_data = info_bytes.p_data;
        patch_span.size = info_bytes.size;
        if (false == file_append(&temp_file, &patch_span))
        {
            goto cleanup;
        }
    }
    new_riff_size = temp_file.size - AVI_CHUNK_HEADER_SIZE;
    if (AVI_SIZE_FIELD_MAX < new_riff_size)
    {
        con_write_line(L"Error: the resulting file would exceed the RIFF 4 GiB limit.");
        goto cleanup;
    }
    patch_span.p_data = riff_header.p_data;
    patch_span.size = 4u;
    le_write_u32(patch_span.p_data, (uint32_t)new_riff_size);
    if (false == file_write_at(&temp_file, AVI_RIFF_SIZE_OFFSET, &patch_span))
    {
        goto cleanup;
    }
    file_close(&temp_file);
    file_close(p_file);
    if (false == file_replace(p_temp_path, p_path))
    {
        con_write_line(L"Error: could not replace the original file.");
        goto cleanup;
    }
    temp_created = false;
    ok = true;

cleanup:
    file_close(&temp_file);
    if (true == temp_created)
    {
        DeleteFileW(p_temp_path);
    }
    mem_free(p_temp_path);
    buf_free(&info_bytes);
    info_set_free(&info_set);
    span_free(&riff_header);

    return ok;
}

bool avi_read_tags(file_t * p_file, tag_set_t * p_tags)
{
    bool ok = false;
    avi_ctx_t ctx = { 0 };
    avi_range_t top_range = { 0 };
    avi_chunk_t info_chunk = { 0 };
    info_set_t info_set = { 0 };
    byte_span_t riff_header = { 0 };
    byte_span_t text = { 0 };
    str_builder_t builder = { 0 };
    uint64_t riff_end = 0u;
    uint32_t index = 0u;
    const meta_key_t * p_key = NULL;

    if ((NULL == p_file) || (NULL == p_tags))
    {
        goto cleanup;
    }
    ctx.p_file = p_file;
    if (false == span_alloc(&riff_header, AVI_LIST_HEADER_SIZE))
    {
        goto cleanup;
    }
    if (false == file_read_at(p_file, 0u, &riff_header))
    {
        goto cleanup;
    }
    if ((AVI_ID_RIFF != le_read_u32(riff_header.p_data)) || (AVI_TYPE_AVI != le_read_u32(&riff_header.p_data[8])))
    {
        goto cleanup;
    }
    riff_end = 8ull + le_read_u32(&riff_header.p_data[4]);
    if (riff_end > p_file->size)
    {
        riff_end = p_file->size;
    }
    top_range.start = AVI_LIST_HEADER_SIZE;
    top_range.end = riff_end;
    top_range.parent_type = AVI_TYPE_AVI;
    if (false == avi_find_top_info(&ctx, &top_range, &info_chunk))
    {
        goto cleanup;
    }
    ok = true;
    if (false == info_chunk.valid)
    {
        goto cleanup;
    }
    if (false == avi_collect_info(&ctx, &info_chunk, &info_set))
    {
        ok = false;
        goto cleanup;
    }
    for (index = 0u; index < info_set.count; index++)
    {
        p_key = meta_key_by_avi(info_set.p_entries[index].fourcc);
        if ((NULL == p_key) || (NULL != tag_set_get(p_tags, p_key)))
        {
            continue;
        }
        text.p_data = info_set.p_entries[index].p_text;
        text.size = info_set.p_entries[index].size;
        sb_ansi_span(&builder, &text);
        if (false == tag_set_add(p_tags, p_key, sb_take(&builder)))
        {
            ok = false;
            goto cleanup;
        }
    }

cleanup:
    sb_free(&builder);
    info_set_free(&info_set);
    span_free(&riff_header);

    return ok;
}

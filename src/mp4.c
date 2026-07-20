#include "mp4.h"

#define MP4_BOX_HEADER_SIZE (8u)
#define MP4_LARGE_HEADER_SIZE (16u)
#define MP4_FULLBOX_HEADER_SIZE (4u)
#define MP4_DETAIL_READ_MAX (512u)
#define MP4_MOOV_LOAD_MAX (268435456u)
#define MP4_META_CHILD_SKIP (12u)
#define MP4_HDLR_BOX_SIZE (33u)
#define MP4_META_NEW_BOX_SIZE (45u)
#define MP4_EMPTY_BOX_SIZE (8u)
#define MP4_ILST_ITEM_OVERHEAD (24u)
#define MP4_DATA_VALUE_OFFSET (8u)
#define MP4_DATA_TYPE_MASK (0x00FFFFFFu)
#define MP4_DATA_TYPE_BINARY (0u)
#define MP4_DATA_TYPE_UTF8 (1u)
#define MP4_DATA_TYPE_JPEG (13u)
#define MP4_DATA_TYPE_PNG (14u)
#define MP4_DATA_TYPE_INT_SIGNED (21u)
#define MP4_DATA_TYPE_INT_UNSIGNED (22u)
#define MP4_FIXED_16_16_SHIFT (16u)
#define MP4_LANGUAGE_LETTER_BITS (5u)
#define MP4_LANGUAGE_LETTER_MASK (0x1Fu)
#define MP4_LANGUAGE_LETTER_BASE (0x60u)
#define MP4_ANCESTOR_MAX (4u)
#define MP4_SIZE_FIELD_MAX (0xFFFFFFFFull)

#define MP4_TYPE_FTYP MAKE_FOURCC('f', 't', 'y', 'p')
#define MP4_TYPE_STYP MAKE_FOURCC('s', 't', 'y', 'p')
#define MP4_TYPE_MOOV MAKE_FOURCC('m', 'o', 'o', 'v')
#define MP4_TYPE_MOOF MAKE_FOURCC('m', 'o', 'o', 'f')
#define MP4_TYPE_MVEX MAKE_FOURCC('m', 'v', 'e', 'x')
#define MP4_TYPE_MVHD MAKE_FOURCC('m', 'v', 'h', 'd')
#define MP4_TYPE_TKHD MAKE_FOURCC('t', 'k', 'h', 'd')
#define MP4_TYPE_MDHD MAKE_FOURCC('m', 'd', 'h', 'd')
#define MP4_TYPE_HDLR MAKE_FOURCC('h', 'd', 'l', 'r')
#define MP4_TYPE_STSD MAKE_FOURCC('s', 't', 's', 'd')
#define MP4_TYPE_STCO MAKE_FOURCC('s', 't', 'c', 'o')
#define MP4_TYPE_CO64 MAKE_FOURCC('c', 'o', '6', '4')
#define MP4_TYPE_META MAKE_FOURCC('m', 'e', 't', 'a')
#define MP4_TYPE_UDTA MAKE_FOURCC('u', 'd', 't', 'a')
#define MP4_TYPE_ILST MAKE_FOURCC('i', 'l', 's', 't')
#define MP4_TYPE_DATA MAKE_FOURCC('d', 'a', 't', 'a')
#define MP4_TYPE_MDAT MAKE_FOURCC('m', 'd', 'a', 't')
#define MP4_TYPE_COVR MAKE_FOURCC('c', 'o', 'v', 'r')
#define MP4_TYPE_TRKN MAKE_FOURCC('t', 'r', 'k', 'n')
#define MP4_TYPE_DISK MAKE_FOURCC('d', 'i', 's', 'k')
#define MP4_TYPE_YRRC MAKE_FOURCC('y', 'r', 'r', 'c')
#define MP4_TYPE_FREE MAKE_FOURCC('f', 'r', 'e', 'e')
#define MP4_TYPE_SKIP MAKE_FOURCC('s', 'k', 'i', 'p')
#define MP4_PRINTABLE_MIN (0x20u)
#define MP4_PRINTABLE_MAX (0x7Eu)
#define MP4_UDTA_TEXT_HEADER_SIZE (6u)
#define MP4_UTF16_BOM_HIGH (0xFEu)
#define MP4_UTF16_BOM_LOW (0xFFu)

typedef struct
{
    uint64_t start;
    uint64_t end;
    uint32_t parent_type;
} box_range_t;

typedef struct
{
    uint64_t offset;
    uint64_t payload_offset;
    uint64_t end;
    uint32_t box_type;
    uint32_t parent_type;
    bool valid;
} box_info_t;

typedef struct
{
    uint64_t start;
    uint64_t end;
    uint32_t fourcc;
} box_find_t;

typedef struct
{
    uint64_t offset;
    uint64_t size;
    bool found;
} box_ref_t;

typedef struct
{
    uint64_t udta_offset;
    uint64_t meta_offset;
    uint64_t ilst_offset;
} mp4_path_t;

typedef struct
{
    uint64_t offsets[MP4_ANCESTOR_MAX];
    uint32_t count;
} mp4_ancestors_t;

typedef struct
{
    uint64_t moov_offset;
    uint64_t moov_total;
    bool moov_found;
    bool fragmented;
    bool moov_unsupported;
} mp4_layout_t;

typedef struct
{
    byte_buffer_t * p_moov;
    int64_t delta;
    uint64_t boundary;
    bool ok;
} mp4_patch_t;

typedef struct
{
    uint32_t fourcc;
    const wchar_t * p_name;
} fourcc_name_t;

static const uint32_t g_container_types[] =
{
    MAKE_FOURCC('m', 'o', 'o', 'v'), MAKE_FOURCC('t', 'r', 'a', 'k'), MAKE_FOURCC('e', 'd', 't', 's'),
    MAKE_FOURCC('m', 'd', 'i', 'a'), MAKE_FOURCC('m', 'i', 'n', 'f'), MAKE_FOURCC('d', 'i', 'n', 'f'),
    MAKE_FOURCC('s', 't', 'b', 'l'), MAKE_FOURCC('m', 'v', 'e', 'x'), MAKE_FOURCC('m', 'o', 'o', 'f'),
    MAKE_FOURCC('t', 'r', 'a', 'f'), MAKE_FOURCC('m', 'f', 'r', 'a'), MAKE_FOURCC('t', 'r', 'e', 'f'),
    MAKE_FOURCC('u', 'd', 't', 'a'), MAKE_FOURCC('i', 'l', 's', 't'),
};

static const fourcc_name_t g_codec_names[] =
{
    { MAKE_FOURCC('a', 'v', 'c', '1'), L"H.264/AVC" },
    { MAKE_FOURCC('a', 'v', 'c', '3'), L"H.264/AVC" },
    { MAKE_FOURCC('h', 'v', 'c', '1'), L"H.265/HEVC" },
    { MAKE_FOURCC('h', 'e', 'v', '1'), L"H.265/HEVC" },
    { MAKE_FOURCC('a', 'v', '0', '1'), L"AV1" },
    { MAKE_FOURCC('v', 'p', '0', '9'), L"VP9" },
    { MAKE_FOURCC('m', 'p', '4', 'a'), L"AAC (MPEG-4 Audio)" },
    { MAKE_FOURCC('a', 'c', '-', '3'), L"AC-3" },
    { MAKE_FOURCC('e', 'c', '-', '3'), L"E-AC-3" },
    { MAKE_FOURCC('O', 'p', 'u', 's'), L"Opus" },
    { MAKE_FOURCC('m', 'p', '4', 'v'), L"MPEG-4 Visual" },
    { MAKE_FOURCC('t', 'x', '3', 'g'), L"Timed Text" },
};

static const fourcc_name_t g_ilst_extra_names[] =
{
    { MAKE_FOURCC(0xA9, 'w', 'r', 't'), L"composer" },
    { MAKE_FOURCC(0xA9, 'l', 'y', 'r'), L"lyrics" },
    { MAKE_FOURCC('a', 'A', 'R', 'T'), L"album artist" },
    { MAKE_FOURCC('t', 'r', 'k', 'n'), L"track number" },
    { MAKE_FOURCC('d', 'i', 's', 'k'), L"disc number" },
    { MAKE_FOURCC('l', 'd', 'e', 's'), L"long description" },
    { MAKE_FOURCC('c', 'o', 'v', 'r'), L"cover art" },
    { MAKE_FOURCC('t', 'v', 's', 'h'), L"TV show" },
};

static const fourcc_name_t g_handler_names[] =
{
    { MAKE_FOURCC('v', 'i', 'd', 'e'), L"video" },
    { MAKE_FOURCC('s', 'o', 'u', 'n'), L"audio" },
    { MAKE_FOURCC('s', 'b', 't', 'l'), L"subtitle" },
    { MAKE_FOURCC('t', 'e', 'x', 't'), L"text/subtitle" },
    { MAKE_FOURCC('s', 'u', 'b', 'p'), L"subpicture" },
    { MAKE_FOURCC('h', 'i', 'n', 't'), L"streaming hint" },
    { MAKE_FOURCC('m', 'e', 't', 'a'), L"timed metadata" },
    { MAKE_FOURCC('m', 'd', 'i', 'r'), L"iTunes metadata" },
    { MAKE_FOURCC('a', 'u', 'x', 'v'), L"auxiliary video" },
};

static const uint32_t g_udta_text_types[] =
{
    MAKE_FOURCC('t', 'i', 't', 'l'), MAKE_FOURCC('d', 's', 'c', 'p'), MAKE_FOURCC('a', 'u', 't', 'h'),
    MAKE_FOURCC('p', 'e', 'r', 'f'), MAKE_FOURCC('a', 'l', 'b', 'm'), MAKE_FOURCC('c', 'p', 'r', 't'),
    MAKE_FOURCC('g', 'n', 'r', 'e'),
};

static const fourcc_name_t g_udta_text_names[] =
{
    { MAKE_FOURCC('t', 'i', 't', 'l'), L"title (3GP)" },
    { MAKE_FOURCC('d', 's', 'c', 'p'), L"description (3GP)" },
    { MAKE_FOURCC('a', 'u', 't', 'h'), L"author (3GP)" },
    { MAKE_FOURCC('p', 'e', 'r', 'f'), L"performer (3GP)" },
    { MAKE_FOURCC('a', 'l', 'b', 'm'), L"album (3GP)" },
    { MAKE_FOURCC('c', 'p', 'r', 't'), L"copyright" },
    { MAKE_FOURCC('g', 'n', 'r', 'e'), L"genre (3GP)" },
};

static const uint32_t g_detail_types[] =
{
    MAKE_FOURCC('f', 't', 'y', 'p'), MAKE_FOURCC('m', 'v', 'h', 'd'), MAKE_FOURCC('t', 'k', 'h', 'd'),
    MAKE_FOURCC('m', 'd', 'h', 'd'), MAKE_FOURCC('h', 'd', 'l', 'r'), MAKE_FOURCC('s', 't', 's', 'd'),
    MAKE_FOURCC('d', 'a', 't', 'a'), MAKE_FOURCC('f', 'r', 'e', 'e'), MAKE_FOURCC('s', 'k', 'i', 'p'),
};

static const wchar_t * mp4_name_lookup(const fourcc_name_t * p_table, uint32_t count, uint32_t fourcc)
{
    const wchar_t * p_name = NULL;
    uint32_t index = 0u;

    for (index = 0u; index < count; index++)
    {
        if (fourcc == p_table[index].fourcc)
        {
            p_name = p_table[index].p_name;
            goto cleanup;
        }
    }

cleanup:

    return p_name;
}

static bool mp4_fourcc_in_list(const uint32_t * p_list, uint32_t count, uint32_t fourcc)
{
    bool found = false;
    uint32_t index = 0u;

    for (index = 0u; index < count; index++)
    {
        if (fourcc == p_list[index])
        {
            found = true;
            goto cleanup;
        }
    }

cleanup:

    return found;
}

static bool mp4_is_container(uint32_t box_type)
{
    bool container = false;
    uint32_t index = 0u;

    for (index = 0u; index < (uint32_t)(sizeof(g_container_types) / sizeof(g_container_types[0])); index++)
    {
        if (box_type == g_container_types[index])
        {
            container = true;
            goto cleanup;
        }
    }

cleanup:

    return container;
}

static bool mp4_read_box_header(file_t * p_file, const box_range_t * p_range, box_info_t * p_box)
{
    bool ok = false;
    byte_span_t header = { 0 };
    uint64_t available = 0u;
    uint32_t size32 = 0u;
    uint64_t total = 0u;

    p_box->valid = false;
    p_box->offset = p_range->start;
    p_box->parent_type = p_range->parent_type;
    available = p_range->end - p_range->start;
    if (MP4_BOX_HEADER_SIZE > available)
    {
        goto cleanup;
    }
    if (false == span_alloc(&header, MP4_LARGE_HEADER_SIZE))
    {
        goto cleanup;
    }
    header.size = (available < MP4_LARGE_HEADER_SIZE) ? available : MP4_LARGE_HEADER_SIZE;
    if (false == file_read_at(p_file, p_range->start, &header))
    {
        goto cleanup;
    }
    size32 = be_read_u32(header.p_data);
    p_box->box_type = le_read_u32(&header.p_data[4]);
    p_box->payload_offset = p_range->start + MP4_BOX_HEADER_SIZE;
    if (0u == size32)
    {
        total = available;
    }
    else if (1u == size32)
    {
        if (MP4_LARGE_HEADER_SIZE > header.size)
        {
            goto cleanup;
        }
        total = be_read_u64(&header.p_data[8]);
        p_box->payload_offset = p_range->start + MP4_LARGE_HEADER_SIZE;
        if (MP4_LARGE_HEADER_SIZE > total)
        {
            goto cleanup;
        }
    }
    else
    {
        total = size32;
        if (MP4_BOX_HEADER_SIZE > total)
        {
            goto cleanup;
        }
    }
    if (total > available)
    {
        goto cleanup;
    }
    p_box->end = p_range->start + total;
    if (MP4_TYPE_META == p_box->box_type)
    {
        p_box->payload_offset += MP4_FULLBOX_HEADER_SIZE;
        if (p_box->payload_offset > p_box->end)
        {
            goto cleanup;
        }
    }
    p_box->valid = true;
    ok = true;

cleanup:
    span_free(&header);

    return ok;
}

static bool mp4_read_payload(file_t * p_file, const box_info_t * p_box, byte_span_t * p_span)
{
    bool ok = false;
    uint64_t payload_size = 0u;

    p_span->p_data = NULL;
    p_span->size = 0u;
    payload_size = p_box->end - p_box->payload_offset;
    if (0u == payload_size)
    {
        goto cleanup;
    }
    if (MP4_DETAIL_READ_MAX < payload_size)
    {
        payload_size = MP4_DETAIL_READ_MAX;
    }
    if (false == span_alloc(p_span, payload_size))
    {
        goto cleanup;
    }
    ok = file_read_at(p_file, p_box->payload_offset, p_span);
    if (false == ok)
    {
        span_free(p_span);
    }

cleanup:

    return ok;
}

static void mp4_add_line(doc_node_t * p_node, str_builder_t * p_builder)
{
    doc_node_adopt(p_node, sb_take(p_builder));
}

static void mp4_add_ftyp(doc_node_t * p_node, const byte_span_t * p_payload)
{
    str_builder_t builder = { 0 };
    uint64_t offset = 0u;

    if (8u > p_payload->size)
    {
        return;
    }
    sb_text(&builder, L"major brand: ");
    sb_fourcc(&builder, le_read_u32(p_payload->p_data));
    mp4_add_line(p_node, &builder);
    sb_text(&builder, L"minor version: ");
    sb_u64(&builder, be_read_u32(&p_payload->p_data[4]));
    mp4_add_line(p_node, &builder);
    sb_text(&builder, L"compatible: ");
    for (offset = 8u; (offset + 4u) <= p_payload->size; offset += 4u)
    {
        if (8u != offset)
        {
            sb_text(&builder, L", ");
        }
        sb_fourcc(&builder, le_read_u32(&p_payload->p_data[offset]));
    }
    mp4_add_line(p_node, &builder);
}

static void mp4_add_mvhd(doc_node_t * p_node, const byte_span_t * p_payload)
{
    str_builder_t builder = { 0 };
    uint8_t version = 0u;
    uint64_t created = 0u;
    uint64_t modified = 0u;
    uint32_t timescale = 0u;
    uint64_t duration = 0u;

    if (24u > p_payload->size)
    {
        return;
    }
    version = p_payload->p_data[0];
    if (1u == version)
    {
        if (32u > p_payload->size)
        {
            return;
        }
        created = be_read_u64(&p_payload->p_data[4]);
        modified = be_read_u64(&p_payload->p_data[12]);
        timescale = be_read_u32(&p_payload->p_data[20]);
        duration = be_read_u64(&p_payload->p_data[24]);
    }
    else
    {
        created = be_read_u32(&p_payload->p_data[4]);
        modified = be_read_u32(&p_payload->p_data[8]);
        timescale = be_read_u32(&p_payload->p_data[12]);
        duration = be_read_u32(&p_payload->p_data[16]);
    }
    sb_text(&builder, L"timescale: ");
    sb_u64(&builder, timescale);
    sb_text(&builder, L" units/sec");
    mp4_add_line(p_node, &builder);
    sb_text(&builder, L"duration: ");
    sb_u64(&builder, duration);
    if (0u != timescale)
    {
        sb_text(&builder, L" (");
        sb_duration(&builder, (duration * MILLISECONDS_PER_SECOND) / timescale);
        sb_text(&builder, L")");
    }
    mp4_add_line(p_node, &builder);
    sb_text(&builder, L"created: ");
    sb_filetime(&builder, (0u == created) ? 0u : time_1904_to_filetime(created));
    mp4_add_line(p_node, &builder);
    sb_text(&builder, L"modified: ");
    sb_filetime(&builder, (0u == modified) ? 0u : time_1904_to_filetime(modified));
    mp4_add_line(p_node, &builder);
}

static void mp4_add_tkhd(doc_node_t * p_node, const byte_span_t * p_payload)
{
    str_builder_t builder = { 0 };
    uint8_t version = 0u;
    uint32_t track_id = 0u;
    uint64_t duration = 0u;

    if (32u > p_payload->size)
    {
        return;
    }
    version = p_payload->p_data[0];
    if (1u == version)
    {
        if (36u > p_payload->size)
        {
            return;
        }
        track_id = be_read_u32(&p_payload->p_data[20]);
        duration = be_read_u64(&p_payload->p_data[28]);
    }
    else
    {
        track_id = be_read_u32(&p_payload->p_data[12]);
        duration = be_read_u32(&p_payload->p_data[20]);
    }
    sb_text(&builder, L"track id: ");
    sb_u64(&builder, track_id);
    mp4_add_line(p_node, &builder);
    sb_text(&builder, L"duration: ");
    sb_u64(&builder, duration);
    sb_text(&builder, L" (movie timescale units)");
    mp4_add_line(p_node, &builder);
    sb_text(&builder, L"dimensions: ");
    sb_u64(&builder, be_read_u32(&p_payload->p_data[p_payload->size - 8u]) >> MP4_FIXED_16_16_SHIFT);
    sb_text(&builder, L" x ");
    sb_u64(&builder, be_read_u32(&p_payload->p_data[p_payload->size - 4u]) >> MP4_FIXED_16_16_SHIFT);
    mp4_add_line(p_node, &builder);
}

static void mp4_sb_language(str_builder_t * p_builder, uint16_t packed_language)
{
    wchar_t * p_language_text = NULL;

    p_language_text = (wchar_t *)mem_alloc(4u * sizeof(wchar_t));
    if (NULL == p_language_text)
    {
        return;
    }
    p_language_text[0] = (wchar_t)(((packed_language >> (2u * MP4_LANGUAGE_LETTER_BITS)) & MP4_LANGUAGE_LETTER_MASK) + MP4_LANGUAGE_LETTER_BASE);
    p_language_text[1] = (wchar_t)(((packed_language >> MP4_LANGUAGE_LETTER_BITS) & MP4_LANGUAGE_LETTER_MASK) + MP4_LANGUAGE_LETTER_BASE);
    p_language_text[2] = (wchar_t)((packed_language & MP4_LANGUAGE_LETTER_MASK) + MP4_LANGUAGE_LETTER_BASE);
    p_language_text[3] = L'\0';
    sb_text(p_builder, p_language_text);
    mem_free(p_language_text);
}

static void mp4_add_mdhd(doc_node_t * p_node, const byte_span_t * p_payload)
{
    str_builder_t builder = { 0 };
    uint8_t version = 0u;
    uint32_t timescale = 0u;
    uint64_t duration = 0u;
    uint16_t language = 0u;

    if (22u > p_payload->size)
    {
        return;
    }
    version = p_payload->p_data[0];
    if (1u == version)
    {
        if (34u > p_payload->size)
        {
            return;
        }
        timescale = be_read_u32(&p_payload->p_data[20]);
        duration = be_read_u64(&p_payload->p_data[24]);
        language = be_read_u16(&p_payload->p_data[32]);
    }
    else
    {
        timescale = be_read_u32(&p_payload->p_data[12]);
        duration = be_read_u32(&p_payload->p_data[16]);
        language = be_read_u16(&p_payload->p_data[20]);
    }
    sb_text(&builder, L"timescale: ");
    sb_u64(&builder, timescale);
    sb_text(&builder, L" units/sec");
    mp4_add_line(p_node, &builder);
    sb_text(&builder, L"duration: ");
    sb_u64(&builder, duration);
    if (0u != timescale)
    {
        sb_text(&builder, L" (");
        sb_duration(&builder, (duration * MILLISECONDS_PER_SECOND) / timescale);
        sb_text(&builder, L")");
    }
    mp4_add_line(p_node, &builder);
    sb_text(&builder, L"language: ");
    mp4_sb_language(&builder, language);
    mp4_add_line(p_node, &builder);
}

static void mp4_add_hdlr(doc_node_t * p_node, const byte_span_t * p_payload)
{
    str_builder_t builder = { 0 };
    uint32_t handler = 0u;
    const wchar_t * p_handler_name = NULL;

    if (12u > p_payload->size)
    {
        return;
    }
    handler = le_read_u32(&p_payload->p_data[8]);
    p_handler_name = mp4_name_lookup(g_handler_names, (uint32_t)(sizeof(g_handler_names) / sizeof(g_handler_names[0])), handler);
    sb_text(&builder, L"handler: ");
    sb_fourcc(&builder, handler);
    if (NULL != p_handler_name)
    {
        sb_text(&builder, L" (");
        sb_text(&builder, p_handler_name);
        sb_text(&builder, L")");
    }
    mp4_add_line(p_node, &builder);
}

static void mp4_add_stsd(doc_node_t * p_node, const byte_span_t * p_payload)
{
    str_builder_t builder = { 0 };
    uint32_t codec = 0u;
    uint32_t index = 0u;
    const wchar_t * p_codec_name = NULL;

    if (16u > p_payload->size)
    {
        return;
    }
    codec = le_read_u32(&p_payload->p_data[12]);
    sb_text(&builder, L"entries: ");
    sb_u64(&builder, be_read_u32(&p_payload->p_data[4]));
    mp4_add_line(p_node, &builder);
    sb_text(&builder, L"codec: ");
    sb_fourcc(&builder, codec);
    for (index = 0u; index < (uint32_t)(sizeof(g_codec_names) / sizeof(g_codec_names[0])); index++)
    {
        if (codec == g_codec_names[index].fourcc)
        {
            p_codec_name = g_codec_names[index].p_name;
            break;
        }
    }
    if (NULL != p_codec_name)
    {
        sb_text(&builder, L" (");
        sb_text(&builder, p_codec_name);
        sb_text(&builder, L")");
    }
    mp4_add_line(p_node, &builder);
}

static bool mp4_sb_track_pair(const box_info_t * p_box, const byte_span_t * p_payload, str_builder_t * p_builder)
{
    bool handled = false;
    uint64_t value_size = 0u;
    uint16_t item_number = 0u;
    uint16_t item_total = 0u;

    if ((MP4_TYPE_TRKN != p_box->parent_type) && (MP4_TYPE_DISK != p_box->parent_type))
    {
        goto cleanup;
    }
    value_size = p_payload->size - MP4_DATA_VALUE_OFFSET;
    if (6u > value_size)
    {
        goto cleanup;
    }
    item_number = be_read_u16(&p_payload->p_data[MP4_DATA_VALUE_OFFSET + 2u]);
    item_total = be_read_u16(&p_payload->p_data[MP4_DATA_VALUE_OFFSET + 4u]);
    sb_u64(p_builder, item_number);
    if (0u != item_total)
    {
        sb_text(p_builder, L" of ");
        sb_u64(p_builder, item_total);
    }
    handled = true;

cleanup:

    return handled;
}

static void mp4_add_data_value(const box_info_t * p_box, doc_node_t * p_node, const byte_span_t * p_payload)
{
    str_builder_t builder = { 0 };
    uint32_t value_type = 0u;
    byte_span_t text = { 0 };
    uint64_t value_size = 0u;
    uint64_t number = 0u;
    uint64_t index = 0u;

    if (MP4_DATA_VALUE_OFFSET > p_payload->size)
    {
        return;
    }
    value_type = be_read_u32(p_payload->p_data) & MP4_DATA_TYPE_MASK;
    value_size = p_payload->size - MP4_DATA_VALUE_OFFSET;
    sb_text(&builder, L"value: ");
    if ((MP4_DATA_TYPE_BINARY == value_type) && (true == mp4_sb_track_pair(p_box, p_payload, &builder)))
    {
        mp4_add_line(p_node, &builder);

        return;
    }
    if (MP4_DATA_TYPE_UTF8 == value_type)
    {
        text.p_data = &p_payload->p_data[MP4_DATA_VALUE_OFFSET];
        text.size = value_size;
        sb_text(&builder, L"\"");
        sb_utf8_span(&builder, &text);
        sb_text(&builder, L"\"");
    }
    else if ((MP4_DATA_TYPE_INT_SIGNED == value_type) || (MP4_DATA_TYPE_INT_UNSIGNED == value_type))
    {
        for (index = 0u; (index < value_size) && (index < 8u); index++)
        {
            number = (number << 8) | p_payload->p_data[MP4_DATA_VALUE_OFFSET + index];
        }
        sb_u64(&builder, number);
    }
    else if (MP4_DATA_TYPE_JPEG == value_type)
    {
        sb_text(&builder, L"(JPEG artwork, ");
        sb_u64(&builder, value_size);
        sb_text(&builder, L" bytes)");
    }
    else if (MP4_DATA_TYPE_PNG == value_type)
    {
        sb_text(&builder, L"(PNG artwork, ");
        sb_u64(&builder, value_size);
        sb_text(&builder, L" bytes)");
    }
    else
    {
        sb_text(&builder, L"(binary, ");
        sb_u64(&builder, value_size);
        sb_text(&builder, L" bytes)");
    }
    mp4_add_line(p_node, &builder);
}

static void mp4_sb_text_auto(str_builder_t * p_builder, const byte_span_t * p_text)
{
    byte_span_t trimmed = { 0 };
    wchar_t * p_wide = NULL;
    uint64_t char_count = 0u;
    uint64_t index = 0u;
    bool big_endian = false;

    trimmed = *p_text;
    while ((0u != trimmed.size) && (0u == trimmed.p_data[trimmed.size - 1u]))
    {
        trimmed.size--;
    }
    if (2u > trimmed.size)
    {
        sb_utf8_span(p_builder, &trimmed);

        return;
    }
    big_endian = ((MP4_UTF16_BOM_HIGH == trimmed.p_data[0]) && (MP4_UTF16_BOM_LOW == trimmed.p_data[1]));
    if ((false == big_endian) && ((MP4_UTF16_BOM_LOW != trimmed.p_data[0]) || (MP4_UTF16_BOM_HIGH != trimmed.p_data[1])))
    {
        sb_utf8_span(p_builder, &trimmed);

        return;
    }
    char_count = (trimmed.size - 2u) / 2u;
    p_wide = (wchar_t *)mem_alloc((char_count + 1u) * sizeof(wchar_t));
    if (NULL == p_wide)
    {
        return;
    }
    for (index = 0u; index < char_count; index++)
    {
        if (true == big_endian)
        {
            p_wide[index] = (wchar_t)be_read_u16(&trimmed.p_data[2u + (2u * index)]);
        }
        else
        {
            p_wide[index] = (wchar_t)le_read_u16(&trimmed.p_data[2u + (2u * index)]);
        }
    }
    p_wide[char_count] = L'\0';
    sb_text(p_builder, p_wide);
    mem_free(p_wide);
}

static void mp4_add_udta_text(doc_node_t * p_node, const byte_span_t * p_payload)
{
    str_builder_t builder = { 0 };
    byte_span_t text = { 0 };

    if (MP4_UDTA_TEXT_HEADER_SIZE > p_payload->size)
    {
        return;
    }
    sb_text(&builder, L"language: ");
    mp4_sb_language(&builder, be_read_u16(&p_payload->p_data[4]));
    mp4_add_line(p_node, &builder);
    sb_text(&builder, L"text: \"");
    text.p_data = &p_payload->p_data[MP4_UDTA_TEXT_HEADER_SIZE];
    text.size = p_payload->size - MP4_UDTA_TEXT_HEADER_SIZE;
    mp4_sb_text_auto(&builder, &text);
    sb_text(&builder, L"\"");
    mp4_add_line(p_node, &builder);
}

static void mp4_add_yrrc(doc_node_t * p_node, const byte_span_t * p_payload)
{
    str_builder_t builder = { 0 };

    if (MP4_UDTA_TEXT_HEADER_SIZE > p_payload->size)
    {
        return;
    }
    sb_text(&builder, L"recording year: ");
    sb_u64(&builder, be_read_u16(&p_payload->p_data[4]));
    mp4_add_line(p_node, &builder);
}

static void mp4_add_free_preview(const box_info_t * p_box, doc_node_t * p_node, const byte_span_t * p_payload)
{
    str_builder_t builder = { 0 };
    wchar_t * p_preview = NULL;
    uint64_t printable_count = 0u;
    uint64_t index = 0u;
    uint64_t total_size = 0u;

    total_size = p_box->end - p_box->payload_offset;
    for (index = 0u; index < p_payload->size; index++)
    {
        if ((MP4_PRINTABLE_MIN <= p_payload->p_data[index]) && (MP4_PRINTABLE_MAX >= p_payload->p_data[index]))
        {
            printable_count++;
        }
    }
    if (0u == printable_count)
    {
        sb_text(&builder, L"(");
        sb_u64(&builder, total_size);
        sb_text(&builder, L" bytes of padding)");
        mp4_add_line(p_node, &builder);

        return;
    }
    p_preview = (wchar_t *)mem_alloc((p_payload->size + 1u) * sizeof(wchar_t));
    if (NULL == p_preview)
    {
        return;
    }
    for (index = 0u; index < p_payload->size; index++)
    {
        p_preview[index] = L'.';
        if ((MP4_PRINTABLE_MIN <= p_payload->p_data[index]) && (MP4_PRINTABLE_MAX >= p_payload->p_data[index]))
        {
            p_preview[index] = (wchar_t)p_payload->p_data[index];
        }
    }
    p_preview[p_payload->size] = L'\0';
    sb_text(&builder, L"content: \"");
    sb_text(&builder, p_preview);
    sb_text(&builder, L"\"");
    if (total_size > p_payload->size)
    {
        sb_text(&builder, L" (first ");
        sb_u64(&builder, p_payload->size);
        sb_text(&builder, L" of ");
        sb_u64(&builder, total_size);
        sb_text(&builder, L" bytes)");
    }
    mp4_add_line(p_node, &builder);
    mem_free(p_preview);
}

static bool mp4_is_udta_text_box(const box_info_t * p_box)
{
    bool match = false;

    if (MP4_TYPE_UDTA != p_box->parent_type)
    {
        goto cleanup;
    }
    match = mp4_fourcc_in_list(g_udta_text_types, (uint32_t)(sizeof(g_udta_text_types) / sizeof(g_udta_text_types[0])), p_box->box_type);

cleanup:

    return match;
}

static const wchar_t * mp4_udta_text_name(uint32_t box_type)
{
    const wchar_t * p_name = NULL;

    p_name = mp4_name_lookup(g_udta_text_names, (uint32_t)(sizeof(g_udta_text_names) / sizeof(g_udta_text_names[0])), box_type);

    return p_name;
}

static void mp4_add_detail(file_t * p_file, const box_info_t * p_box, doc_node_t * p_node)
{
    byte_span_t payload = { 0 };
    bool udta_text = false;
    bool udta_year = false;
    bool wanted = false;

    udta_text = mp4_is_udta_text_box(p_box);
    udta_year = ((MP4_TYPE_YRRC == p_box->box_type) && (MP4_TYPE_UDTA == p_box->parent_type));
    wanted = ((true == udta_text) || (true == udta_year));
    if (false == wanted)
    {
        wanted = mp4_fourcc_in_list(g_detail_types, (uint32_t)(sizeof(g_detail_types) / sizeof(g_detail_types[0])), p_box->box_type);
    }
    if (false == wanted)
    {
        return;
    }
    if (false == mp4_read_payload(p_file, p_box, &payload))
    {
        return;
    }
    if (true == udta_text)
    {
        mp4_add_udta_text(p_node, &payload);
        span_free(&payload);

        return;
    }
    if (true == udta_year)
    {
        mp4_add_yrrc(p_node, &payload);
        span_free(&payload);

        return;
    }
    switch (p_box->box_type)
    {
        case MP4_TYPE_FTYP:
            mp4_add_ftyp(p_node, &payload);
            break;
        case MP4_TYPE_MVHD:
            mp4_add_mvhd(p_node, &payload);
            break;
        case MP4_TYPE_TKHD:
            mp4_add_tkhd(p_node, &payload);
            break;
        case MP4_TYPE_MDHD:
            mp4_add_mdhd(p_node, &payload);
            break;
        case MP4_TYPE_HDLR:
            mp4_add_hdlr(p_node, &payload);
            break;
        case MP4_TYPE_STSD:
            mp4_add_stsd(p_node, &payload);
            break;
        case MP4_TYPE_DATA:
            mp4_add_data_value(p_box, p_node, &payload);
            break;
        case MP4_TYPE_FREE:
        case MP4_TYPE_SKIP:
            mp4_add_free_preview(p_box, p_node, &payload);
            break;
        default:
            break;
    }
    span_free(&payload);
}

static doc_node_t * mp4_box_node(const box_info_t * p_box, uint32_t parent_type, doc_node_t * p_parent)
{
    str_builder_t builder = { 0 };
    const meta_key_t * p_key = NULL;
    const wchar_t * p_friendly_name = NULL;

    sb_text(&builder, L"[");
    sb_fourcc(&builder, p_box->box_type);
    sb_text(&builder, L"]");
    if (MP4_TYPE_ILST == parent_type)
    {
        p_key = meta_key_by_mp4(p_box->box_type);
        p_friendly_name = (NULL != p_key) ? p_key->p_name : mp4_name_lookup(g_ilst_extra_names, (uint32_t)(sizeof(g_ilst_extra_names) / sizeof(g_ilst_extra_names[0])), p_box->box_type);
    }
    if (true == mp4_is_udta_text_box(p_box))
    {
        p_friendly_name = mp4_udta_text_name(p_box->box_type);
    }
    if (NULL != p_friendly_name)
    {
        sb_text(&builder, L" (");
        sb_text(&builder, p_friendly_name);
        sb_text(&builder, L")");
    }
    sb_text(&builder, L"  size=");
    sb_u64(&builder, p_box->end - p_box->offset);
    sb_bytes_paren(&builder, p_box->end - p_box->offset, PLATFORM_BYTES_PER_MIB);
    sb_text(&builder, L"  offset=");
    sb_u64(&builder, p_box->offset);

    return doc_node_adopt(p_parent, sb_take(&builder));
}

static bool mp4_walk(file_t * p_file, const box_range_t * p_range, doc_node_t * p_parent)
{
    bool ok = true;
    uint64_t offset = 0u;
    box_range_t cursor = { 0 };
    box_range_t child = { 0 };
    box_info_t box = { 0 };
    doc_node_t * p_node = NULL;
    bool descend = false;

    offset = p_range->start;
    while ((offset + MP4_BOX_HEADER_SIZE) <= p_range->end)
    {
        cursor.start = offset;
        cursor.end = p_range->end;
        cursor.parent_type = p_range->parent_type;
        if (false == mp4_read_box_header(p_file, &cursor, &box))
        {
            doc_node_add(p_parent, L"(invalid box header - stopping at this level)");
            ok = false;
            goto cleanup;
        }
        p_node = mp4_box_node(&box, p_range->parent_type, p_parent);
        if (NULL == p_node)
        {
            ok = false;
            goto cleanup;
        }
        mp4_add_detail(p_file, &box, p_node);
        descend = mp4_is_container(box.box_type);
        if ((MP4_TYPE_ILST == p_range->parent_type) || (MP4_TYPE_META == box.box_type))
        {
            descend = true;
        }
        if ((MP4_TYPE_DATA == box.box_type) || (MP4_TYPE_MDAT == box.box_type))
        {
            descend = false;
        }
        if ((true == descend) && (box.payload_offset < box.end))
        {
            child.start = box.payload_offset;
            child.end = box.end;
            child.parent_type = box.box_type;
            mp4_walk(p_file, &child, p_node);
        }
        offset = box.end;
    }

cleanup:

    return ok;
}

bool mp4_build_tree(file_t * p_file, doc_node_t * p_parent)
{
    bool ok = false;
    box_range_t range = { 0 };

    if ((NULL == p_file) || (NULL == p_parent))
    {
        goto cleanup;
    }
    range.start = 0u;
    range.end = p_file->size;
    range.parent_type = 0u;
    ok = mp4_walk(p_file, &range, p_parent);

cleanup:

    return ok;
}

bool mp4_view(file_t * p_file)
{
    bool ok = false;
    doc_node_t * p_root = NULL;

    p_root = doc_node_create(L"Box tree (ISO Base Media):");
    if (NULL == p_root)
    {
        goto cleanup;
    }
    ok = mp4_build_tree(p_file, p_root);
    doc_print(p_root);

cleanup:
    doc_free(p_root);

    return ok;
}

static bool mp4_scan_layout(file_t * p_file, mp4_layout_t * p_layout)
{
    bool ok = false;
    uint64_t offset = 0u;
    box_range_t cursor = { 0 };
    box_info_t box = { 0 };

    mem_zero(p_layout, sizeof(*p_layout));
    while ((offset + MP4_BOX_HEADER_SIZE) <= p_file->size)
    {
        cursor.start = offset;
        cursor.end = p_file->size;
        cursor.parent_type = 0u;
        if (false == mp4_read_box_header(p_file, &cursor, &box))
        {
            goto cleanup;
        }
        if (MP4_TYPE_MOOV == box.box_type)
        {
            p_layout->moov_found = true;
            p_layout->moov_offset = box.offset;
            p_layout->moov_total = box.end - box.offset;
            if ((box.offset + MP4_BOX_HEADER_SIZE) != box.payload_offset)
            {
                p_layout->moov_unsupported = true;
            }
        }
        if (MP4_TYPE_MOOF == box.box_type)
        {
            p_layout->fragmented = true;
        }
        offset = box.end;
    }
    ok = true;

cleanup:

    return ok;
}

static bool mp4_buffer_find(const byte_buffer_t * p_moov, const box_find_t * p_find, box_ref_t * p_out)
{
    bool ok = false;
    uint64_t offset = 0u;
    uint32_t size32 = 0u;
    uint32_t box_type = 0u;

    p_out->found = false;
    p_out->offset = 0u;
    p_out->size = 0u;
    offset = p_find->start;
    while ((offset + MP4_BOX_HEADER_SIZE) <= p_find->end)
    {
        size32 = be_read_u32(&p_moov->p_data[offset]);
        box_type = le_read_u32(&p_moov->p_data[offset + 4u]);
        if (MP4_BOX_HEADER_SIZE > size32)
        {
            goto cleanup;
        }
        if ((offset + size32) > p_find->end)
        {
            goto cleanup;
        }
        if (p_find->fourcc == box_type)
        {
            p_out->found = true;
            p_out->offset = offset;
            p_out->size = size32;
            break;
        }
        offset += size32;
    }
    ok = true;

cleanup:

    return ok;
}

static bool mp4_bump_sizes(byte_buffer_t * p_moov, const mp4_ancestors_t * p_list, int64_t delta)
{
    bool ok = false;
    uint32_t index = 0u;
    int64_t new_size = 0;

    for (index = 0u; index < p_list->count; index++)
    {
        new_size = (int64_t)be_read_u32(&p_moov->p_data[p_list->offsets[index]]) + delta;
        if (((int64_t)MP4_BOX_HEADER_SIZE > new_size) || ((int64_t)MP4_SIZE_FIELD_MAX < new_size))
        {
            goto cleanup;
        }
        be_write_u32(&p_moov->p_data[p_list->offsets[index]], (uint32_t)new_size);
    }
    ok = true;

cleanup:

    return ok;
}

static bool mp4_insert_empty_box(byte_buffer_t * p_moov, uint64_t offset, uint32_t box_type)
{
    bool ok = false;
    uint8_t * p_bytes = NULL;
    buffer_splice_t splice = { 0 };

    p_bytes = (uint8_t *)mem_alloc(MP4_EMPTY_BOX_SIZE);
    if (NULL == p_bytes)
    {
        goto cleanup;
    }
    be_write_u32(p_bytes, MP4_EMPTY_BOX_SIZE);
    le_write_u32(&p_bytes[4], box_type);
    splice.offset = offset;
    splice.remove_size = 0u;
    splice.p_insert_data = p_bytes;
    splice.insert_size = MP4_EMPTY_BOX_SIZE;
    ok = buf_splice(p_moov, &splice);

cleanup:
    mem_free(p_bytes);

    return ok;
}

static bool mp4_insert_meta_box(byte_buffer_t * p_moov, uint64_t offset)
{
    bool ok = false;
    uint8_t * p_bytes = NULL;
    buffer_splice_t splice = { 0 };

    p_bytes = (uint8_t *)mem_alloc(MP4_META_NEW_BOX_SIZE);
    if (NULL == p_bytes)
    {
        goto cleanup;
    }
    be_write_u32(p_bytes, MP4_META_NEW_BOX_SIZE);
    le_write_u32(&p_bytes[4], MP4_TYPE_META);
    be_write_u32(&p_bytes[8], 0u);
    be_write_u32(&p_bytes[12], MP4_HDLR_BOX_SIZE);
    le_write_u32(&p_bytes[16], MP4_TYPE_HDLR);
    be_write_u32(&p_bytes[20], 0u);
    be_write_u32(&p_bytes[24], 0u);
    le_write_u32(&p_bytes[28], MAKE_FOURCC('m', 'd', 'i', 'r'));
    le_write_u32(&p_bytes[32], MAKE_FOURCC('a', 'p', 'p', 'l'));
    splice.offset = offset;
    splice.remove_size = 0u;
    splice.p_insert_data = p_bytes;
    splice.insert_size = MP4_META_NEW_BOX_SIZE;
    ok = buf_splice(p_moov, &splice);

cleanup:
    mem_free(p_bytes);

    return ok;
}

static bool mp4_ensure_path(byte_buffer_t * p_moov, mp4_path_t * p_path)
{
    bool ok = false;
    box_find_t find = { 0 };
    box_ref_t ref = { 0 };
    mp4_ancestors_t ancestors = { 0 };
    uint64_t parent_end = 0u;

    find.start = MP4_BOX_HEADER_SIZE;
    find.end = p_moov->size;
    find.fourcc = MP4_TYPE_UDTA;
    if (false == mp4_buffer_find(p_moov, &find, &ref))
    {
        goto cleanup;
    }
    if (false == ref.found)
    {
        ancestors.offsets[0] = 0u;
        ancestors.count = 1u;
        p_path->udta_offset = p_moov->size;
        if (false == mp4_insert_empty_box(p_moov, p_moov->size, MP4_TYPE_UDTA))
        {
            goto cleanup;
        }
        if (false == mp4_bump_sizes(p_moov, &ancestors, MP4_EMPTY_BOX_SIZE))
        {
            goto cleanup;
        }
    }
    else
    {
        p_path->udta_offset = ref.offset;
    }
    parent_end = p_path->udta_offset + be_read_u32(&p_moov->p_data[p_path->udta_offset]);
    find.start = p_path->udta_offset + MP4_BOX_HEADER_SIZE;
    find.end = parent_end;
    find.fourcc = MP4_TYPE_META;
    if (false == mp4_buffer_find(p_moov, &find, &ref))
    {
        goto cleanup;
    }
    if (false == ref.found)
    {
        ancestors.offsets[0] = 0u;
        ancestors.offsets[1] = p_path->udta_offset;
        ancestors.count = 2u;
        p_path->meta_offset = parent_end;
        if (false == mp4_insert_meta_box(p_moov, parent_end))
        {
            goto cleanup;
        }
        if (false == mp4_bump_sizes(p_moov, &ancestors, MP4_META_NEW_BOX_SIZE))
        {
            goto cleanup;
        }
    }
    else
    {
        p_path->meta_offset = ref.offset;
    }
    parent_end = p_path->meta_offset + be_read_u32(&p_moov->p_data[p_path->meta_offset]);
    find.start = p_path->meta_offset + MP4_META_CHILD_SKIP;
    find.end = parent_end;
    find.fourcc = MP4_TYPE_ILST;
    if (false == mp4_buffer_find(p_moov, &find, &ref))
    {
        goto cleanup;
    }
    if (false == ref.found)
    {
        ancestors.offsets[0] = 0u;
        ancestors.offsets[1] = p_path->udta_offset;
        ancestors.offsets[2] = p_path->meta_offset;
        ancestors.count = 3u;
        p_path->ilst_offset = parent_end;
        if (false == mp4_insert_empty_box(p_moov, parent_end, MP4_TYPE_ILST))
        {
            goto cleanup;
        }
        if (false == mp4_bump_sizes(p_moov, &ancestors, MP4_EMPTY_BOX_SIZE))
        {
            goto cleanup;
        }
    }
    else
    {
        p_path->ilst_offset = ref.offset;
    }
    ok = true;

cleanup:

    return ok;
}

static bool mp4_build_item_bytes(const edit_item_t * p_item, byte_buffer_t * p_out)
{
    bool ok = false;
    byte_span_t utf8_value = { 0 };
    uint8_t * p_header = NULL;
    uint64_t item_total = 0u;

    if (false == wide_to_utf8(p_item->p_value, &utf8_value))
    {
        goto cleanup;
    }
    item_total = MP4_ILST_ITEM_OVERHEAD + utf8_value.size;
    if (MP4_SIZE_FIELD_MAX < item_total)
    {
        goto cleanup;
    }
    p_header = (uint8_t *)mem_alloc(MP4_ILST_ITEM_OVERHEAD);
    if (NULL == p_header)
    {
        goto cleanup;
    }
    be_write_u32(p_header, (uint32_t)item_total);
    le_write_u32(&p_header[4], p_item->p_key->mp4_atom);
    be_write_u32(&p_header[8], (uint32_t)(item_total - MP4_BOX_HEADER_SIZE));
    le_write_u32(&p_header[12], MP4_TYPE_DATA);
    be_write_u32(&p_header[16], MP4_DATA_TYPE_UTF8);
    be_write_u32(&p_header[20], 0u);
    if (false == buf_append(p_out, p_header, MP4_ILST_ITEM_OVERHEAD))
    {
        goto cleanup;
    }
    if (false == buf_append(p_out, utf8_value.p_data, utf8_value.size))
    {
        goto cleanup;
    }
    ok = true;

cleanup:
    mem_free(p_header);
    span_free(&utf8_value);

    return ok;
}

static bool mp4_apply_item(byte_buffer_t * p_moov, const mp4_path_t * p_path, const edit_item_t * p_item)
{
    bool ok = false;
    box_find_t find = { 0 };
    box_ref_t ref = { 0 };
    mp4_ancestors_t ancestors = { 0 };
    byte_buffer_t item_bytes = { 0 };
    buffer_splice_t splice = { 0 };
    int64_t delta = 0;

    ancestors.offsets[0] = 0u;
    ancestors.offsets[1] = p_path->udta_offset;
    ancestors.offsets[2] = p_path->meta_offset;
    ancestors.offsets[3] = p_path->ilst_offset;
    ancestors.count = MP4_ANCESTOR_MAX;
    find.start = p_path->ilst_offset + MP4_BOX_HEADER_SIZE;
    find.end = p_path->ilst_offset + be_read_u32(&p_moov->p_data[p_path->ilst_offset]);
    find.fourcc = p_item->p_key->mp4_atom;
    if (false == mp4_buffer_find(p_moov, &find, &ref))
    {
        goto cleanup;
    }
    if (true == p_item->remove)
    {
        if (false == ref.found)
        {
            ok = true;
            goto cleanup;
        }
        splice.offset = ref.offset;
        splice.remove_size = ref.size;
        splice.p_insert_data = NULL;
        splice.insert_size = 0u;
        if (false == buf_splice(p_moov, &splice))
        {
            goto cleanup;
        }
        ok = mp4_bump_sizes(p_moov, &ancestors, -(int64_t)ref.size);
        goto cleanup;
    }
    if (false == buf_init(&item_bytes, 0u))
    {
        goto cleanup;
    }
    if (false == mp4_build_item_bytes(p_item, &item_bytes))
    {
        goto cleanup;
    }
    if (true == ref.found)
    {
        splice.offset = ref.offset;
        splice.remove_size = ref.size;
        delta = (int64_t)item_bytes.size - (int64_t)ref.size;
    }
    else
    {
        splice.offset = find.end;
        splice.remove_size = 0u;
        delta = (int64_t)item_bytes.size;
    }
    splice.p_insert_data = item_bytes.p_data;
    splice.insert_size = item_bytes.size;
    if (false == buf_splice(p_moov, &splice))
    {
        goto cleanup;
    }
    ok = mp4_bump_sizes(p_moov, &ancestors, delta);

cleanup:
    buf_free(&item_bytes);

    return ok;
}

static void mp4_patch_chunk_table(mp4_patch_t * p_patch, uint64_t payload_start, uint64_t payload_end)
{
    uint32_t entry_count = 0u;
    uint64_t entry_offset = 0u;
    uint64_t value = 0u;
    uint32_t index = 0u;

    entry_count = be_read_u32(&p_patch->p_moov->p_data[payload_start + 4u]);
    entry_offset = payload_start + 8u;
    for (index = 0u; index < entry_count; index++)
    {
        if ((entry_offset + 4u) > payload_end)
        {
            p_patch->ok = false;

            return;
        }
        value = be_read_u32(&p_patch->p_moov->p_data[entry_offset]);
        if (value > p_patch->boundary)
        {
            value = (uint64_t)((int64_t)value + p_patch->delta);
            if (MP4_SIZE_FIELD_MAX < value)
            {
                p_patch->ok = false;

                return;
            }
            be_write_u32(&p_patch->p_moov->p_data[entry_offset], (uint32_t)value);
        }
        entry_offset += 4u;
    }
}

static void mp4_patch_chunk_table64(mp4_patch_t * p_patch, uint64_t payload_start, uint64_t payload_end)
{
    uint32_t entry_count = 0u;
    uint64_t entry_offset = 0u;
    uint64_t value = 0u;
    uint32_t index = 0u;

    entry_count = be_read_u32(&p_patch->p_moov->p_data[payload_start + 4u]);
    entry_offset = payload_start + 8u;
    for (index = 0u; index < entry_count; index++)
    {
        if ((entry_offset + 8u) > payload_end)
        {
            p_patch->ok = false;

            return;
        }
        value = be_read_u64(&p_patch->p_moov->p_data[entry_offset]);
        if (value > p_patch->boundary)
        {
            value = (uint64_t)((int64_t)value + p_patch->delta);
            be_write_u64(&p_patch->p_moov->p_data[entry_offset], value);
        }
        entry_offset += 8u;
    }
}

static void mp4_patch_walk(mp4_patch_t * p_patch, uint64_t start, uint64_t end)
{
    uint64_t offset = 0u;
    uint32_t size32 = 0u;
    uint32_t box_type = 0u;
    uint64_t payload_start = 0u;

    offset = start;
    while (((offset + MP4_BOX_HEADER_SIZE) <= end) && (true == p_patch->ok))
    {
        size32 = be_read_u32(&p_patch->p_moov->p_data[offset]);
        box_type = le_read_u32(&p_patch->p_moov->p_data[offset + 4u]);
        if ((MP4_BOX_HEADER_SIZE > size32) || ((offset + size32) > end))
        {
            p_patch->ok = false;

            return;
        }
        payload_start = offset + MP4_BOX_HEADER_SIZE;
        if (MP4_TYPE_STCO == box_type)
        {
            if ((payload_start + 8u) <= (offset + size32))
            {
                mp4_patch_chunk_table(p_patch, payload_start, offset + size32);
            }
        }
        else if (MP4_TYPE_CO64 == box_type)
        {
            if ((payload_start + 8u) <= (offset + size32))
            {
                mp4_patch_chunk_table64(p_patch, payload_start, offset + size32);
            }
        }
        else if (MP4_TYPE_META == box_type)
        {
            if ((payload_start + MP4_FULLBOX_HEADER_SIZE) <= (offset + size32))
            {
                mp4_patch_walk(p_patch, payload_start + MP4_FULLBOX_HEADER_SIZE, offset + size32);
            }
        }
        else if (true == mp4_is_container(box_type))
        {
            mp4_patch_walk(p_patch, payload_start, offset + size32);
        }
        offset += size32;
    }
}

static bool mp4_reject_mvex(const byte_buffer_t * p_moov)
{
    bool ok = false;
    box_find_t find = { 0 };
    box_ref_t ref = { 0 };

    find.start = MP4_BOX_HEADER_SIZE;
    find.end = p_moov->size;
    find.fourcc = MP4_TYPE_MVEX;
    if (false == mp4_buffer_find(p_moov, &find, &ref))
    {
        con_write_line(L"Error: could not parse the moov box contents.");
        goto cleanup;
    }
    if (true == ref.found)
    {
        con_write_line(L"Error: fragmented MP4 (mvex) files are not supported for editing.");
        goto cleanup;
    }
    ok = true;

cleanup:

    return ok;
}

static bool mp4_check_editable(file_t * p_file, const mp4_layout_t * p_layout)
{
    bool ok = false;

    (void)p_file;
    if (false == p_layout->moov_found)
    {
        con_write_line(L"Error: no moov box found; the file does not look like a complete MP4.");
        goto cleanup;
    }
    if (true == p_layout->fragmented)
    {
        con_write_line(L"Error: fragmented MP4 (moof) files are not supported for editing.");
        goto cleanup;
    }
    if (true == p_layout->moov_unsupported)
    {
        con_write_line(L"Error: moov boxes with 64-bit sizes are not supported for editing.");
        goto cleanup;
    }
    if (MP4_MOOV_LOAD_MAX < p_layout->moov_total)
    {
        con_write_line(L"Error: moov box is unreasonably large; refusing to edit.");
        goto cleanup;
    }
    ok = true;

cleanup:

    return ok;
}

bool mp4_edit(file_t * p_file, const edit_request_t * p_request, const wchar_t * p_path)
{
    bool ok = false;
    mp4_layout_t layout = { 0 };
    byte_buffer_t moov = { 0 };
    byte_span_t window = { 0 };
    mp4_path_t path = { 0 };
    mp4_patch_t patch = { 0 };
    file_t temp_file = { 0 };
    file_copy_t copy = { 0 };
    byte_span_t moov_span = { 0 };
    wchar_t * p_temp_path = NULL;
    int64_t delta = 0;
    uint32_t index = 0u;
    bool temp_created = false;

    temp_file.h_file = INVALID_HANDLE_VALUE;
    if ((NULL == p_file) || (NULL == p_request) || (NULL == p_path))
    {
        goto cleanup;
    }
    if (false == mp4_scan_layout(p_file, &layout))
    {
        con_write_line(L"Error: could not parse the top-level box structure.");
        goto cleanup;
    }
    if (false == mp4_check_editable(p_file, &layout))
    {
        goto cleanup;
    }
    if (false == buf_init(&moov, layout.moov_total))
    {
        goto cleanup;
    }
    window.p_data = moov.p_data;
    window.size = layout.moov_total;
    if (false == file_read_at(p_file, layout.moov_offset, &window))
    {
        con_write_line(L"Error: failed to read the moov box.");
        goto cleanup;
    }
    moov.size = layout.moov_total;
    if (false == mp4_reject_mvex(&moov))
    {
        goto cleanup;
    }
    if (false == mp4_ensure_path(&moov, &path))
    {
        con_write_line(L"Error: could not locate or create the udta/meta/ilst path.");
        goto cleanup;
    }
    for (index = 0u; index < p_request->count; index++)
    {
        if (false == mp4_apply_item(&moov, &path, &p_request->p_items[index]))
        {
            con_write_line(L"Error: failed to apply a metadata edit.");
            goto cleanup;
        }
    }
    delta = (int64_t)moov.size - (int64_t)layout.moov_total;
    if (0 != delta)
    {
        patch.p_moov = &moov;
        patch.delta = delta;
        patch.boundary = layout.moov_offset;
        patch.ok = true;
        mp4_patch_walk(&patch, MP4_BOX_HEADER_SIZE, moov.size);
        if (false == patch.ok)
        {
            con_write_line(L"Error: failed to patch chunk offset tables (stco/co64).");
            goto cleanup;
        }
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
    copy.p_source = p_file;
    copy.p_target = &temp_file;
    if (false == file_copy_range(&copy, 0u, layout.moov_offset))
    {
        goto cleanup;
    }
    moov_span.p_data = moov.p_data;
    moov_span.size = moov.size;
    if (false == file_append(&temp_file, &moov_span))
    {
        goto cleanup;
    }
    if (false == file_copy_range(&copy, layout.moov_offset + layout.moov_total, p_file->size - layout.moov_offset - layout.moov_total))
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
    buf_free(&moov);

    return ok;
}

static bool mp4_read_one_tag(const byte_buffer_t * p_moov, const box_ref_t * p_item, tag_set_t * p_tags)
{
    bool ok = false;
    box_find_t find = { 0 };
    box_ref_t data_ref = { 0 };
    str_builder_t builder = { 0 };
    byte_span_t text = { 0 };
    uint32_t value_type = 0u;
    const meta_key_t * p_key = NULL;

    p_key = meta_key_by_mp4(le_read_u32(&p_moov->p_data[p_item->offset + 4u]));
    if ((NULL == p_key) || (NULL != tag_set_get(p_tags, p_key)))
    {
        ok = true;
        goto cleanup;
    }
    find.start = p_item->offset + MP4_BOX_HEADER_SIZE;
    find.end = p_item->offset + p_item->size;
    find.fourcc = MP4_TYPE_DATA;
    if (false == mp4_buffer_find(p_moov, &find, &data_ref))
    {
        goto cleanup;
    }
    if ((false == data_ref.found) || ((MP4_ILST_ITEM_OVERHEAD - MP4_BOX_HEADER_SIZE) > data_ref.size))
    {
        ok = true;
        goto cleanup;
    }
    value_type = be_read_u32(&p_moov->p_data[data_ref.offset + MP4_BOX_HEADER_SIZE]) & MP4_DATA_TYPE_MASK;
    if (MP4_DATA_TYPE_UTF8 != value_type)
    {
        ok = true;
        goto cleanup;
    }
    text.p_data = &p_moov->p_data[data_ref.offset + (MP4_ILST_ITEM_OVERHEAD - MP4_BOX_HEADER_SIZE)];
    text.size = data_ref.size - (MP4_ILST_ITEM_OVERHEAD - MP4_BOX_HEADER_SIZE);
    sb_utf8_span(&builder, &text);
    ok = tag_set_add(p_tags, p_key, sb_take(&builder));

cleanup:
    sb_free(&builder);

    return ok;
}

bool mp4_read_tags(file_t * p_file, tag_set_t * p_tags)
{
    bool ok = false;
    mp4_layout_t layout = { 0 };
    byte_buffer_t moov = { 0 };
    byte_span_t window = { 0 };
    box_find_t find = { 0 };
    box_ref_t udta_ref = { 0 };
    box_ref_t meta_ref = { 0 };
    box_ref_t ilst_ref = { 0 };
    box_ref_t item_ref = { 0 };
    uint64_t offset = 0u;
    uint32_t item_size = 0u;

    if ((NULL == p_file) || (NULL == p_tags))
    {
        goto cleanup;
    }
    if (false == mp4_scan_layout(p_file, &layout))
    {
        goto cleanup;
    }
    ok = true;
    if ((false == layout.moov_found) || (true == layout.moov_unsupported) || (MP4_MOOV_LOAD_MAX < layout.moov_total))
    {
        goto cleanup;
    }
    if (false == buf_init(&moov, layout.moov_total))
    {
        ok = false;
        goto cleanup;
    }
    window.p_data = moov.p_data;
    window.size = layout.moov_total;
    if (false == file_read_at(p_file, layout.moov_offset, &window))
    {
        ok = false;
        goto cleanup;
    }
    moov.size = layout.moov_total;
    find.start = MP4_BOX_HEADER_SIZE;
    find.end = moov.size;
    find.fourcc = MP4_TYPE_UDTA;
    if ((false == mp4_buffer_find(&moov, &find, &udta_ref)) || (false == udta_ref.found))
    {
        goto cleanup;
    }
    find.start = udta_ref.offset + MP4_BOX_HEADER_SIZE;
    find.end = udta_ref.offset + udta_ref.size;
    find.fourcc = MP4_TYPE_META;
    if ((false == mp4_buffer_find(&moov, &find, &meta_ref)) || (false == meta_ref.found))
    {
        goto cleanup;
    }
    find.start = meta_ref.offset + MP4_META_CHILD_SKIP;
    find.end = meta_ref.offset + meta_ref.size;
    find.fourcc = MP4_TYPE_ILST;
    if ((false == mp4_buffer_find(&moov, &find, &ilst_ref)) || (false == ilst_ref.found))
    {
        goto cleanup;
    }
    offset = ilst_ref.offset + MP4_BOX_HEADER_SIZE;
    while ((offset + MP4_BOX_HEADER_SIZE) <= (ilst_ref.offset + ilst_ref.size))
    {
        item_size = be_read_u32(&moov.p_data[offset]);
        if ((MP4_BOX_HEADER_SIZE > item_size) || ((offset + item_size) > (ilst_ref.offset + ilst_ref.size)))
        {
            break;
        }
        item_ref.offset = offset;
        item_ref.size = item_size;
        item_ref.found = true;
        if (false == mp4_read_one_tag(&moov, &item_ref, p_tags))
        {
            ok = false;
            goto cleanup;
        }
        offset += item_size;
    }

cleanup:
    buf_free(&moov);

    return ok;
}

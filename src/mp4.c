#include "mp4.h"
#include "image.h"

#define MP4_BOX_HEADER_SIZE (8u)
#define MP4_LARGE_HEADER_SIZE (16u)
#define MP4_FULLBOX_HEADER_SIZE (4u)
#define MP4_DETAIL_READ_MAX (512u)
#define MP4_MOOV_LOAD_MAX (268435456u)
#define MP4_META_CHILD_SKIP (12u)
#define MP4_META_QT_CHILD_SKIP (8u)
#define MP4_META_HDLR_PROBE_OFFSET (12u)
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
#define MP4_PAIR_NUMBER_OFFSET (2u)
#define MP4_PAIR_TOTAL_OFFSET (4u)
#define MP4_TRKN_VALUE_SIZE (8u)
#define MP4_DISK_VALUE_SIZE (6u)
#define MP4_PAIR_VALUE_MIN (6u)
#define MP4_COVER_FILE_MAX (33554432u)
#define MP4_PADDING_RESERVE (1024u)
#define MP4_QT_ATOM_PREFIX (0xA9u)
#define MP4_QT_TEXT_HEADER_SIZE (4u)
#define MP4_QT_TEXT_LANGUAGE_OFFSET (2u)
#define MP4_3GP_TEXT_LANGUAGE_OFFSET (4u)
#define MP4_YRRC_YEAR_OFFSET (4u)
#define MP4_BOX_TYPE_OFFSET (4u)
#define MP4_LARGE_SIZE_OFFSET (8u)
#define MP4_FTYP_MIN_SIZE (8u)
#define MP4_FTYP_MINOR_VERSION_OFFSET (4u)
#define MP4_FTYP_BRANDS_OFFSET (8u)
#define MP4_MVHD_V0_MIN_SIZE (24u)
#define MP4_MVHD_V1_MIN_SIZE (32u)
#define MP4_MVHD_V0_CREATED_OFFSET (4u)
#define MP4_MVHD_V0_MODIFIED_OFFSET (8u)
#define MP4_MVHD_V0_TIMESCALE_OFFSET (12u)
#define MP4_MVHD_V0_DURATION_OFFSET (16u)
#define MP4_MVHD_V1_CREATED_OFFSET (4u)
#define MP4_MVHD_V1_MODIFIED_OFFSET (12u)
#define MP4_MVHD_V1_TIMESCALE_OFFSET (20u)
#define MP4_MVHD_V1_DURATION_OFFSET (24u)
#define MP4_TKHD_V0_MIN_SIZE (32u)
#define MP4_TKHD_V1_MIN_SIZE (36u)
#define MP4_TKHD_V0_TRACK_ID_OFFSET (12u)
#define MP4_TKHD_V0_DURATION_OFFSET (20u)
#define MP4_TKHD_V1_TRACK_ID_OFFSET (20u)
#define MP4_TKHD_V1_DURATION_OFFSET (28u)
#define MP4_TKHD_WIDTH_FROM_END (8u)
#define MP4_TKHD_HEIGHT_FROM_END (4u)
#define MP4_MDHD_V0_MIN_SIZE (22u)
#define MP4_MDHD_V1_MIN_SIZE (34u)
#define MP4_MDHD_V0_TIMESCALE_OFFSET (12u)
#define MP4_MDHD_V0_DURATION_OFFSET (16u)
#define MP4_MDHD_V0_LANGUAGE_OFFSET (20u)
#define MP4_MDHD_V1_TIMESCALE_OFFSET (20u)
#define MP4_MDHD_V1_DURATION_OFFSET (24u)
#define MP4_MDHD_V1_LANGUAGE_OFFSET (32u)
#define MP4_HDLR_MIN_SIZE (12u)
#define MP4_HDLR_TYPE_OFFSET (8u)
#define MP4_HDLR_RESERVED_WORDS (2u)
#define MP4_STSD_MIN_SIZE (16u)
#define MP4_STSD_COUNT_OFFSET (4u)
#define MP4_STSD_CODEC_OFFSET (12u)
#define MP4_LANGUAGE_LETTER_COUNT (3u)
#define MP4_INT_VALUE_MAX_BYTES (8u)
#define MP4_UTF16_BOM_SIZE (2u)
#define MP4_UTF16_CHAR_SIZE (2u)
#define MP4_TABLE_COUNT_OFFSET (4u)
#define MP4_TABLE_ENTRIES_OFFSET (8u)
#define MP4_STCO_ENTRY_SIZE (4u)
#define MP4_CO64_ENTRY_SIZE (8u)
#define MP4_HANDLER_MDIR MAKE_FOURCC('m', 'd', 'i', 'r')
#define MP4_HANDLER_APPL MAKE_FOURCC('a', 'p', 'p', 'l')

#define MP4_TYPE_FTYP MAKE_FOURCC('f', 't', 'y', 'p')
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

typedef enum
{
    MP4_STRATEGY_TRUNCATE = 0,
    MP4_STRATEGY_PAD,
    MP4_STRATEGY_REWRITE
} mp4_strategy_t;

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
    uint64_t offsets[MP4_ANCESTOR_MAX];
    uint32_t count;
} mp4_ancestors_t;

typedef struct
{
    uint64_t udta_offset;
    uint64_t meta_offset;
    uint64_t ilst_offset;
    uint64_t top_meta_offset;
    uint64_t meta_child_skip;
    mp4_ancestors_t ancestors;
    bool udta_found;
    bool udta_in_path;
    bool top_meta_found;
    bool found;
} mp4_path_t;

typedef struct
{
    uint64_t moov_offset;
    uint64_t moov_total;
    uint64_t next_offset;
    uint64_t next_total;
    bool next_is_free;
    bool moov_is_last;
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
    mp4_strategy_t strategy;
    uint64_t pad_size;
    uint64_t region_total;
    int64_t delta;
} mp4_plan_t;

typedef struct
{
    file_t * p_file;
    const mp4_layout_t * p_layout;
    const mp4_plan_t * p_plan;
    byte_buffer_t * p_moov;
} mp4_rewrite_t;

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
    { MAKE_FOURCC('a', 'l', 'a', 'c'), L"Apple Lossless" },
    { MAKE_FOURCC('f', 'L', 'a', 'C'), L"FLAC" },
    { MAKE_FOURCC('m', 'p', '4', 'v'), L"MPEG-4 Visual" },
    { MAKE_FOURCC('t', 'x', '3', 'g'), L"Timed Text" },
};

static const fourcc_name_t g_ilst_extra_names[] =
{
    { MAKE_FOURCC('l', 'd', 'e', 's'), L"long description" },
    { MAKE_FOURCC('t', 'v', 's', 'h'), L"TV show" },
    { MAKE_FOURCC('t', 'v', 'e', 'n'), L"TV episode id" },
    { MAKE_FOURCC('s', 'o', 'n', 'm'), L"sort title" },
    { MAKE_FOURCC('s', 'o', 'a', 'r'), L"sort artist" },
    { MAKE_FOURCC('c', 'p', 'i', 'l'), L"compilation flag" },
    { MAKE_FOURCC('t', 'm', 'p', 'o'), L"tempo" },
    { MAKE_FOURCC('g', 'n', 'r', 'e'), L"genre (ID3 index)" },
    { MAKE_FOURCC('-', '-', '-', '-'), L"freeform item" },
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
    { MAKE_FOURCC('a', 'u', 't', 'h'), L"author (3GP)" },
    { MAKE_FOURCC('p', 'e', 'r', 'f'), L"performer (3GP)" },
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

    container = mp4_fourcc_in_list(g_container_types, (uint32_t)(sizeof(g_container_types) / sizeof(g_container_types[0])), box_type);

    return container;
}

static bool mp4_is_qt_atom(uint32_t box_type)
{
    bool qt_atom = false;

    qt_atom = (MP4_QT_ATOM_PREFIX == (box_type & BYTE_MASK));

    return qt_atom;
}

static const meta_key_t * mp4_key_by_udta_atom(uint32_t box_type)
{
    const meta_key_t * p_key = NULL;
    uint32_t index = 0u;

    if (true == mp4_is_qt_atom(box_type))
    {
        p_key = meta_key_by_mp4(box_type);
        goto cleanup;
    }
    for (index = 0u; index < meta_key_count(); index++)
    {
        if ((0u != meta_key_at(index)->mp4_udta_atom) && (box_type == meta_key_at(index)->mp4_udta_atom))
        {
            p_key = meta_key_at(index);
            goto cleanup;
        }
    }

cleanup:

    return p_key;
}

static bool mp4_read_box_header(file_t * p_file, const box_range_t * p_range, box_info_t * p_box)
{
    bool ok = false;
    byte_span_t header = { 0 };
    uint64_t available = 0u;
    uint32_t size32 = 0u;
    uint64_t total = 0u;
    bool qt_meta = false;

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
    header.size = (MP4_LARGE_HEADER_SIZE > available) ? available : MP4_LARGE_HEADER_SIZE;
    if (false == file_read_at(p_file, p_range->start, &header))
    {
        goto cleanup;
    }
    size32 = be_read_u32(header.p_data);
    p_box->box_type = le_read_u32(&header.p_data[MP4_BOX_TYPE_OFFSET]);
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
        total = be_read_u64(&header.p_data[MP4_LARGE_SIZE_OFFSET]);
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
        qt_meta = ((MP4_LARGE_HEADER_SIZE == header.size) && (MP4_TYPE_HDLR == le_read_u32(&header.p_data[MP4_META_HDLR_PROBE_OFFSET])));
        if (false == qt_meta)
        {
            p_box->payload_offset += MP4_FULLBOX_HEADER_SIZE;
        }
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

    if (MP4_FTYP_MIN_SIZE > p_payload->size)
    {
        return;
    }
    sb_text(&builder, L"major brand: ");
    sb_fourcc(&builder, le_read_u32(p_payload->p_data));
    mp4_add_line(p_node, &builder);
    sb_text(&builder, L"minor version: ");
    sb_u64(&builder, be_read_u32(&p_payload->p_data[MP4_FTYP_MINOR_VERSION_OFFSET]));
    mp4_add_line(p_node, &builder);
    sb_text(&builder, L"compatible: ");
    for (offset = MP4_FTYP_BRANDS_OFFSET; (offset + U32_SIZE) <= p_payload->size; offset += U32_SIZE)
    {
        if (MP4_FTYP_BRANDS_OFFSET != offset)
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

    if (MP4_MVHD_V0_MIN_SIZE > p_payload->size)
    {
        return;
    }
    version = p_payload->p_data[0];
    if (1u == version)
    {
        if (MP4_MVHD_V1_MIN_SIZE > p_payload->size)
        {
            return;
        }
        created = be_read_u64(&p_payload->p_data[MP4_MVHD_V1_CREATED_OFFSET]);
        modified = be_read_u64(&p_payload->p_data[MP4_MVHD_V1_MODIFIED_OFFSET]);
        timescale = be_read_u32(&p_payload->p_data[MP4_MVHD_V1_TIMESCALE_OFFSET]);
        duration = be_read_u64(&p_payload->p_data[MP4_MVHD_V1_DURATION_OFFSET]);
    }
    else
    {
        created = be_read_u32(&p_payload->p_data[MP4_MVHD_V0_CREATED_OFFSET]);
        modified = be_read_u32(&p_payload->p_data[MP4_MVHD_V0_MODIFIED_OFFSET]);
        timescale = be_read_u32(&p_payload->p_data[MP4_MVHD_V0_TIMESCALE_OFFSET]);
        duration = be_read_u32(&p_payload->p_data[MP4_MVHD_V0_DURATION_OFFSET]);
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

    if (MP4_TKHD_V0_MIN_SIZE > p_payload->size)
    {
        return;
    }
    version = p_payload->p_data[0];
    if (1u == version)
    {
        if (MP4_TKHD_V1_MIN_SIZE > p_payload->size)
        {
            return;
        }
        track_id = be_read_u32(&p_payload->p_data[MP4_TKHD_V1_TRACK_ID_OFFSET]);
        duration = be_read_u64(&p_payload->p_data[MP4_TKHD_V1_DURATION_OFFSET]);
    }
    else
    {
        track_id = be_read_u32(&p_payload->p_data[MP4_TKHD_V0_TRACK_ID_OFFSET]);
        duration = be_read_u32(&p_payload->p_data[MP4_TKHD_V0_DURATION_OFFSET]);
    }
    sb_text(&builder, L"track id: ");
    sb_u64(&builder, track_id);
    mp4_add_line(p_node, &builder);
    sb_text(&builder, L"duration: ");
    sb_u64(&builder, duration);
    sb_text(&builder, L" (movie timescale units)");
    mp4_add_line(p_node, &builder);
    sb_text(&builder, L"dimensions: ");
    sb_u64(&builder, be_read_u32(&p_payload->p_data[p_payload->size - MP4_TKHD_WIDTH_FROM_END]) >> MP4_FIXED_16_16_SHIFT);
    sb_text(&builder, L" x ");
    sb_u64(&builder, be_read_u32(&p_payload->p_data[p_payload->size - MP4_TKHD_HEIGHT_FROM_END]) >> MP4_FIXED_16_16_SHIFT);
    mp4_add_line(p_node, &builder);
}

static void mp4_sb_language(str_builder_t * p_builder, uint16_t packed_language)
{
    uint32_t letter = 0u;
    uint32_t shift = 0u;

    for (letter = 0u; letter < MP4_LANGUAGE_LETTER_COUNT; letter++)
    {
        shift = (MP4_LANGUAGE_LETTER_COUNT - 1u - letter) * MP4_LANGUAGE_LETTER_BITS;
        sb_char(p_builder, (wchar_t)(((packed_language >> shift) & MP4_LANGUAGE_LETTER_MASK) + MP4_LANGUAGE_LETTER_BASE));
    }
}

static void mp4_add_mdhd(doc_node_t * p_node, const byte_span_t * p_payload)
{
    str_builder_t builder = { 0 };
    uint8_t version = 0u;
    uint32_t timescale = 0u;
    uint64_t duration = 0u;
    uint16_t language = 0u;

    if (MP4_MDHD_V0_MIN_SIZE > p_payload->size)
    {
        return;
    }
    version = p_payload->p_data[0];
    if (1u == version)
    {
        if (MP4_MDHD_V1_MIN_SIZE > p_payload->size)
        {
            return;
        }
        timescale = be_read_u32(&p_payload->p_data[MP4_MDHD_V1_TIMESCALE_OFFSET]);
        duration = be_read_u64(&p_payload->p_data[MP4_MDHD_V1_DURATION_OFFSET]);
        language = be_read_u16(&p_payload->p_data[MP4_MDHD_V1_LANGUAGE_OFFSET]);
    }
    else
    {
        timescale = be_read_u32(&p_payload->p_data[MP4_MDHD_V0_TIMESCALE_OFFSET]);
        duration = be_read_u32(&p_payload->p_data[MP4_MDHD_V0_DURATION_OFFSET]);
        language = be_read_u16(&p_payload->p_data[MP4_MDHD_V0_LANGUAGE_OFFSET]);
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

    if (MP4_HDLR_MIN_SIZE > p_payload->size)
    {
        return;
    }
    handler = le_read_u32(&p_payload->p_data[MP4_HDLR_TYPE_OFFSET]);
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
    const wchar_t * p_codec_name = NULL;

    if (MP4_STSD_MIN_SIZE > p_payload->size)
    {
        return;
    }
    codec = le_read_u32(&p_payload->p_data[MP4_STSD_CODEC_OFFSET]);
    sb_text(&builder, L"entries: ");
    sb_u64(&builder, be_read_u32(&p_payload->p_data[MP4_STSD_COUNT_OFFSET]));
    mp4_add_line(p_node, &builder);
    sb_text(&builder, L"codec: ");
    sb_fourcc(&builder, codec);
    p_codec_name = mp4_name_lookup(g_codec_names, (uint32_t)(sizeof(g_codec_names) / sizeof(g_codec_names[0])), codec);
    if (NULL != p_codec_name)
    {
        sb_text(&builder, L" (");
        sb_text(&builder, p_codec_name);
        sb_text(&builder, L")");
    }
    mp4_add_line(p_node, &builder);
}

static bool mp4_pair_from_value(const byte_span_t * p_value, meta_pair_t * p_pair)
{
    bool ok = false;

    mem_zero(p_pair, sizeof(*p_pair));
    if (MP4_PAIR_VALUE_MIN > p_value->size)
    {
        goto cleanup;
    }
    p_pair->number = be_read_u16(&p_value->p_data[MP4_PAIR_NUMBER_OFFSET]);
    p_pair->total = be_read_u16(&p_value->p_data[MP4_PAIR_TOTAL_OFFSET]);
    p_pair->has_total = (0u != p_pair->total);
    ok = true;

cleanup:

    return ok;
}

static bool mp4_sb_track_pair(const box_info_t * p_box, const byte_span_t * p_payload, str_builder_t * p_builder)
{
    bool handled = false;
    byte_span_t value = { 0 };
    meta_pair_t pair = { 0 };

    if ((MP4_TYPE_TRKN != p_box->parent_type) && (MP4_TYPE_DISK != p_box->parent_type))
    {
        goto cleanup;
    }
    value.p_data = &p_payload->p_data[MP4_DATA_VALUE_OFFSET];
    value.size = p_payload->size - MP4_DATA_VALUE_OFFSET;
    if (false == mp4_pair_from_value(&value, &pair))
    {
        goto cleanup;
    }
    sb_u64(p_builder, pair.number);
    if (true == pair.has_total)
    {
        sb_text(p_builder, L" of ");
        sb_u64(p_builder, pair.total);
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
        for (index = 0u; (index < value_size) && (index < MP4_INT_VALUE_MAX_BYTES); index++)
        {
            number = (number << BITS_PER_BYTE) | p_payload->p_data[MP4_DATA_VALUE_OFFSET + index];
        }
        sb_u64(&builder, number);
    }
    else if (MP4_DATA_TYPE_JPEG == value_type)
    {
        sb_text(&builder, L"(JPEG artwork, ");
        sb_u64(&builder, p_box->end - p_box->payload_offset - MP4_DATA_VALUE_OFFSET);
        sb_text(&builder, L" bytes)");
    }
    else if (MP4_DATA_TYPE_PNG == value_type)
    {
        sb_text(&builder, L"(PNG artwork, ");
        sb_u64(&builder, p_box->end - p_box->payload_offset - MP4_DATA_VALUE_OFFSET);
        sb_text(&builder, L" bytes)");
    }
    else
    {
        sb_text(&builder, L"(binary, ");
        sb_u64(&builder, p_box->end - p_box->payload_offset - MP4_DATA_VALUE_OFFSET);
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
    if (MP4_UTF16_BOM_SIZE > trimmed.size)
    {
        sb_text_span_auto(p_builder, &trimmed);

        return;
    }
    big_endian = ((MP4_UTF16_BOM_HIGH == trimmed.p_data[0]) && (MP4_UTF16_BOM_LOW == trimmed.p_data[1]));
    if ((false == big_endian) && ((MP4_UTF16_BOM_LOW != trimmed.p_data[0]) || (MP4_UTF16_BOM_HIGH != trimmed.p_data[1])))
    {
        sb_text_span_auto(p_builder, &trimmed);

        return;
    }
    char_count = (trimmed.size - MP4_UTF16_BOM_SIZE) / MP4_UTF16_CHAR_SIZE;
    p_wide = (wchar_t *)mem_alloc((char_count + 1u) * sizeof(wchar_t));
    if (NULL == p_wide)
    {
        return;
    }
    for (index = 0u; index < char_count; index++)
    {
        if (true == big_endian)
        {
            p_wide[index] = (wchar_t)be_read_u16(&trimmed.p_data[MP4_UTF16_BOM_SIZE + (MP4_UTF16_CHAR_SIZE * index)]);
        }
        else
        {
            p_wide[index] = (wchar_t)le_read_u16(&trimmed.p_data[MP4_UTF16_BOM_SIZE + (MP4_UTF16_CHAR_SIZE * index)]);
        }
    }
    p_wide[char_count] = L'\0';
    sb_text(p_builder, p_wide);
    mem_free(p_wide);
}

static bool mp4_udta_text_is_qt(const byte_span_t * p_payload)
{
    bool qt_style = false;

    if (MP4_QT_TEXT_HEADER_SIZE > p_payload->size)
    {
        goto cleanup;
    }
    qt_style = ((uint64_t)be_read_u16(p_payload->p_data) + MP4_QT_TEXT_HEADER_SIZE == p_payload->size);

cleanup:

    return qt_style;
}

static bool mp4_sb_udta_text(str_builder_t * p_builder, const byte_span_t * p_payload)
{
    bool ok = false;
    byte_span_t text = { 0 };

    if (true == mp4_udta_text_is_qt(p_payload))
    {
        text.p_data = &p_payload->p_data[MP4_QT_TEXT_HEADER_SIZE];
        text.size = p_payload->size - MP4_QT_TEXT_HEADER_SIZE;
        ok = sb_text_span_auto(p_builder, &text);
        goto cleanup;
    }
    if (MP4_UDTA_TEXT_HEADER_SIZE > p_payload->size)
    {
        goto cleanup;
    }
    text.p_data = &p_payload->p_data[MP4_UDTA_TEXT_HEADER_SIZE];
    text.size = p_payload->size - MP4_UDTA_TEXT_HEADER_SIZE;
    mp4_sb_text_auto(p_builder, &text);
    ok = true;

cleanup:

    return ok;
}

static void mp4_add_udta_text(doc_node_t * p_node, const byte_span_t * p_payload)
{
    str_builder_t builder = { 0 };
    bool qt_style = false;

    qt_style = mp4_udta_text_is_qt(p_payload);
    if ((false == qt_style) && (MP4_UDTA_TEXT_HEADER_SIZE > p_payload->size))
    {
        return;
    }
    sb_text(&builder, L"language: ");
    mp4_sb_language(&builder, be_read_u16(&p_payload->p_data[(true == qt_style) ? MP4_QT_TEXT_LANGUAGE_OFFSET : MP4_3GP_TEXT_LANGUAGE_OFFSET]));
    sb_text(&builder, (true == qt_style) ? L" (QuickTime text atom)" : L" (3GP text box)");
    mp4_add_line(p_node, &builder);
    sb_text(&builder, L"text: \"");
    mp4_sb_udta_text(&builder, p_payload);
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
    sb_u64(&builder, be_read_u16(&p_payload->p_data[MP4_YRRC_YEAR_OFFSET]));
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
    if (true == mp4_is_qt_atom(p_box->box_type))
    {
        match = true;
        goto cleanup;
    }
    match = mp4_fourcc_in_list(g_udta_text_types, (uint32_t)(sizeof(g_udta_text_types) / sizeof(g_udta_text_types[0])), p_box->box_type);

cleanup:

    return match;
}

static const wchar_t * mp4_udta_text_name(uint32_t box_type)
{
    const wchar_t * p_name = NULL;
    const meta_key_t * p_key = NULL;

    p_key = mp4_key_by_udta_atom(box_type);
    if (NULL != p_key)
    {
        p_name = p_key->p_name;
        goto cleanup;
    }
    p_name = mp4_name_lookup(g_udta_text_names, (uint32_t)(sizeof(g_udta_text_names) / sizeof(g_udta_text_names[0])), box_type);

cleanup:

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

static bool mp4_scan_layout(file_t * p_file, mp4_layout_t * p_layout)
{
    bool ok = false;
    uint64_t offset = 0u;
    box_range_t cursor = { 0 };
    box_info_t box = { 0 };
    bool previous_was_moov = false;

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
        if (true == previous_was_moov)
        {
            p_layout->next_offset = box.offset;
            p_layout->next_total = box.end - box.offset;
            p_layout->next_is_free = ((MP4_TYPE_FREE == box.box_type) || (MP4_TYPE_SKIP == box.box_type));
            previous_was_moov = false;
        }
        if ((MP4_TYPE_MOOV == box.box_type) && (false == p_layout->moov_found))
        {
            p_layout->moov_found = true;
            p_layout->moov_offset = box.offset;
            p_layout->moov_total = box.end - box.offset;
            p_layout->moov_is_last = (box.end == p_file->size);
            previous_was_moov = true;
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
        box_type = le_read_u32(&p_moov->p_data[offset + MP4_BOX_TYPE_OFFSET]);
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
    le_write_u32(&p_bytes[MP4_BOX_TYPE_OFFSET], box_type);
    splice.offset = offset;
    splice.remove_size = 0u;
    splice.p_insert_data = p_bytes;
    splice.insert_size = MP4_EMPTY_BOX_SIZE;
    ok = buf_splice(p_moov, &splice);

cleanup:
    mem_free(p_bytes);

    return ok;
}

static bool mp4_append_u32(byte_buffer_t * p_out, uint32_t value)
{
    bool ok = false;
    uint8_t * p_bytes = NULL;

    p_bytes = (uint8_t *)mem_alloc(U32_SIZE);
    if (NULL == p_bytes)
    {
        goto cleanup;
    }
    be_write_u32(p_bytes, value);
    ok = buf_append(p_out, p_bytes, U32_SIZE);

cleanup:
    mem_free(p_bytes);

    return ok;
}

static bool mp4_append_fourcc(byte_buffer_t * p_out, uint32_t fourcc)
{
    bool ok = false;
    uint8_t * p_bytes = NULL;

    p_bytes = (uint8_t *)mem_alloc(U32_SIZE);
    if (NULL == p_bytes)
    {
        goto cleanup;
    }
    le_write_u32(p_bytes, fourcc);
    ok = buf_append(p_out, p_bytes, U32_SIZE);

cleanup:
    mem_free(p_bytes);

    return ok;
}

static bool mp4_build_meta_box(byte_buffer_t * p_out)
{
    bool ok = false;
    uint32_t index = 0u;
    const uint8_t name_terminator = 0u;

    ok = mp4_append_u32(p_out, MP4_META_NEW_BOX_SIZE);
    ok = ok && mp4_append_fourcc(p_out, MP4_TYPE_META);
    ok = ok && mp4_append_u32(p_out, 0u);
    ok = ok && mp4_append_u32(p_out, MP4_HDLR_BOX_SIZE);
    ok = ok && mp4_append_fourcc(p_out, MP4_TYPE_HDLR);
    ok = ok && mp4_append_u32(p_out, 0u);
    ok = ok && mp4_append_u32(p_out, 0u);
    ok = ok && mp4_append_fourcc(p_out, MP4_HANDLER_MDIR);
    ok = ok && mp4_append_fourcc(p_out, MP4_HANDLER_APPL);
    for (index = 0u; (true == ok) && (index < MP4_HDLR_RESERVED_WORDS); index++)
    {
        ok = mp4_append_u32(p_out, 0u);
    }
    ok = ok && buf_append(p_out, &name_terminator, sizeof(name_terminator));
    ok = ok && (MP4_META_NEW_BOX_SIZE == p_out->size);

    return ok;
}

static bool mp4_insert_meta_box(byte_buffer_t * p_moov, uint64_t offset)
{
    bool ok = false;
    byte_buffer_t bytes = { 0 };
    buffer_splice_t splice = { 0 };

    if (false == buf_init(&bytes, MP4_META_NEW_BOX_SIZE))
    {
        goto cleanup;
    }
    if (false == mp4_build_meta_box(&bytes))
    {
        goto cleanup;
    }
    splice.offset = offset;
    splice.remove_size = 0u;
    splice.p_insert_data = bytes.p_data;
    splice.insert_size = bytes.size;
    ok = buf_splice(p_moov, &splice);

cleanup:
    buf_free(&bytes);

    return ok;
}

static void mp4_ancestors_push(mp4_ancestors_t * p_list, uint64_t offset)
{
    if (MP4_ANCESTOR_MAX > p_list->count)
    {
        p_list->offsets[p_list->count] = offset;
        p_list->count++;
    }
}

static uint64_t mp4_meta_child_skip(const byte_buffer_t * p_moov, uint64_t meta_offset)
{
    uint64_t skip = MP4_META_CHILD_SKIP;

    if (((meta_offset + MP4_LARGE_HEADER_SIZE) <= p_moov->size) && (MP4_TYPE_HDLR == le_read_u32(&p_moov->p_data[meta_offset + MP4_META_HDLR_PROBE_OFFSET])))
    {
        skip = MP4_META_QT_CHILD_SKIP;
    }

    return skip;
}

static bool mp4_find_ilst_in_meta(const byte_buffer_t * p_moov, mp4_path_t * p_path)
{
    bool ok = false;
    box_find_t find = { 0 };
    box_ref_t ref = { 0 };

    p_path->meta_child_skip = mp4_meta_child_skip(p_moov, p_path->meta_offset);
    find.start = p_path->meta_offset + p_path->meta_child_skip;
    find.end = p_path->meta_offset + be_read_u32(&p_moov->p_data[p_path->meta_offset]);
    find.fourcc = MP4_TYPE_ILST;
    if (false == mp4_buffer_find(p_moov, &find, &ref))
    {
        goto cleanup;
    }
    if (true == ref.found)
    {
        p_path->ilst_offset = ref.offset;
        p_path->found = true;
    }
    ok = true;

cleanup:

    return ok;
}

static void mp4_path_set_ancestors(mp4_path_t * p_path)
{
    p_path->ancestors.count = 0u;
    mp4_ancestors_push(&p_path->ancestors, 0u);
    if (true == p_path->udta_in_path)
    {
        mp4_ancestors_push(&p_path->ancestors, p_path->udta_offset);
    }
    mp4_ancestors_push(&p_path->ancestors, p_path->meta_offset);
    mp4_ancestors_push(&p_path->ancestors, p_path->ilst_offset);
}

static bool mp4_locate_ilst(const byte_buffer_t * p_moov, mp4_path_t * p_path)
{
    bool ok = false;
    box_find_t find = { 0 };
    box_ref_t udta_ref = { 0 };
    box_ref_t meta_ref = { 0 };

    mem_zero(p_path, sizeof(*p_path));
    find.start = MP4_BOX_HEADER_SIZE;
    find.end = p_moov->size;
    find.fourcc = MP4_TYPE_UDTA;
    if (false == mp4_buffer_find(p_moov, &find, &udta_ref))
    {
        goto cleanup;
    }
    if (true == udta_ref.found)
    {
        p_path->udta_found = true;
        p_path->udta_offset = udta_ref.offset;
        find.start = udta_ref.offset + MP4_BOX_HEADER_SIZE;
        find.end = udta_ref.offset + udta_ref.size;
        find.fourcc = MP4_TYPE_META;
        if (false == mp4_buffer_find(p_moov, &find, &meta_ref))
        {
            goto cleanup;
        }
        if (true == meta_ref.found)
        {
            p_path->meta_offset = meta_ref.offset;
            p_path->udta_in_path = true;
            if (false == mp4_find_ilst_in_meta(p_moov, p_path))
            {
                goto cleanup;
            }
        }
    }
    find.start = MP4_BOX_HEADER_SIZE;
    find.end = p_moov->size;
    find.fourcc = MP4_TYPE_META;
    if (false == mp4_buffer_find(p_moov, &find, &meta_ref))
    {
        goto cleanup;
    }
    if (true == meta_ref.found)
    {
        p_path->top_meta_found = true;
        p_path->top_meta_offset = meta_ref.offset;
    }
    if ((false == p_path->found) && (true == p_path->top_meta_found))
    {
        p_path->meta_offset = p_path->top_meta_offset;
        p_path->udta_in_path = false;
        if (false == mp4_find_ilst_in_meta(p_moov, p_path))
        {
            goto cleanup;
        }
    }
    if (true == p_path->found)
    {
        mp4_path_set_ancestors(p_path);
    }
    ok = true;

cleanup:

    return ok;
}

static bool mp4_create_ilst_in_top_meta(byte_buffer_t * p_moov, mp4_path_t * p_path)
{
    bool ok = false;
    mp4_ancestors_t ancestors = { 0 };
    uint64_t parent_end = 0u;

    p_path->udta_in_path = false;
    p_path->meta_offset = p_path->top_meta_offset;
    p_path->meta_child_skip = mp4_meta_child_skip(p_moov, p_path->meta_offset);
    mp4_ancestors_push(&ancestors, 0u);
    mp4_ancestors_push(&ancestors, p_path->meta_offset);
    parent_end = p_path->meta_offset + be_read_u32(&p_moov->p_data[p_path->meta_offset]);
    p_path->ilst_offset = parent_end;
    if (false == mp4_insert_empty_box(p_moov, parent_end, MP4_TYPE_ILST))
    {
        goto cleanup;
    }
    if (false == mp4_bump_sizes(p_moov, &ancestors, MP4_EMPTY_BOX_SIZE))
    {
        goto cleanup;
    }
    p_path->found = true;
    mp4_path_set_ancestors(p_path);
    ok = true;

cleanup:

    return ok;
}

static bool mp4_create_path(byte_buffer_t * p_moov, mp4_path_t * p_path)
{
    bool ok = false;
    box_find_t find = { 0 };
    box_ref_t ref = { 0 };
    mp4_ancestors_t ancestors = { 0 };
    uint64_t parent_end = 0u;

    if ((false == p_path->udta_found) && (true == p_path->top_meta_found))
    {
        ok = mp4_create_ilst_in_top_meta(p_moov, p_path);
        goto cleanup;
    }
    find.start = MP4_BOX_HEADER_SIZE;
    find.end = p_moov->size;
    find.fourcc = MP4_TYPE_UDTA;
    if (false == mp4_buffer_find(p_moov, &find, &ref))
    {
        goto cleanup;
    }
    mp4_ancestors_push(&ancestors, 0u);
    if (false == ref.found)
    {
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
    p_path->udta_found = true;
    p_path->udta_in_path = true;
    mp4_ancestors_push(&ancestors, p_path->udta_offset);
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
    p_path->meta_child_skip = mp4_meta_child_skip(p_moov, p_path->meta_offset);
    mp4_ancestors_push(&ancestors, p_path->meta_offset);
    parent_end = p_path->meta_offset + be_read_u32(&p_moov->p_data[p_path->meta_offset]);
    p_path->ilst_offset = parent_end;
    if (false == mp4_insert_empty_box(p_moov, parent_end, MP4_TYPE_ILST))
    {
        goto cleanup;
    }
    if (false == mp4_bump_sizes(p_moov, &ancestors, MP4_EMPTY_BOX_SIZE))
    {
        goto cleanup;
    }
    p_path->found = true;
    mp4_path_set_ancestors(p_path);
    ok = true;

cleanup:

    return ok;
}

static bool mp4_ensure_path(byte_buffer_t * p_moov, mp4_path_t * p_path)
{
    bool ok = false;

    if (false == mp4_locate_ilst(p_moov, p_path))
    {
        goto cleanup;
    }
    if (true == p_path->found)
    {
        ok = true;
        goto cleanup;
    }
    ok = mp4_create_path(p_moov, p_path);

cleanup:

    return ok;
}

static bool mp4_request_touches_udta_atom(const edit_request_t * p_request, uint32_t box_type)
{
    bool touches = false;
    uint32_t index = 0u;
    const meta_key_t * p_key = NULL;

    for (index = 0u; index < p_request->count; index++)
    {
        p_key = p_request->p_items[index].p_key;
        if ((true == mp4_is_qt_atom(box_type)) && (box_type == p_key->mp4_atom))
        {
            touches = true;
            goto cleanup;
        }
        if ((0u != p_key->mp4_udta_atom) && (box_type == p_key->mp4_udta_atom))
        {
            touches = true;
            goto cleanup;
        }
    }

cleanup:

    return touches;
}

static bool mp4_remove_udta_text(byte_buffer_t * p_moov, const edit_request_t * p_request)
{
    bool ok = false;
    box_find_t find = { 0 };
    box_ref_t udta_ref = { 0 };
    mp4_ancestors_t ancestors = { 0 };
    buffer_splice_t splice = { 0 };
    uint64_t offset = 0u;
    uint64_t udta_end = 0u;
    uint32_t size32 = 0u;
    uint32_t box_type = 0u;

    find.start = MP4_BOX_HEADER_SIZE;
    find.end = p_moov->size;
    find.fourcc = MP4_TYPE_UDTA;
    if (false == mp4_buffer_find(p_moov, &find, &udta_ref))
    {
        goto cleanup;
    }
    if (false == udta_ref.found)
    {
        ok = true;
        goto cleanup;
    }
    mp4_ancestors_push(&ancestors, 0u);
    mp4_ancestors_push(&ancestors, udta_ref.offset);
    offset = udta_ref.offset + MP4_BOX_HEADER_SIZE;
    udta_end = udta_ref.offset + udta_ref.size;
    while ((offset + MP4_BOX_HEADER_SIZE) <= udta_end)
    {
        size32 = be_read_u32(&p_moov->p_data[offset]);
        box_type = le_read_u32(&p_moov->p_data[offset + MP4_BOX_TYPE_OFFSET]);
        if ((MP4_BOX_HEADER_SIZE > size32) || ((offset + size32) > udta_end))
        {
            goto cleanup;
        }
        if (true == mp4_request_touches_udta_atom(p_request, box_type))
        {
            splice.offset = offset;
            splice.remove_size = size32;
            splice.p_insert_data = NULL;
            splice.insert_size = 0u;
            if (false == buf_splice(p_moov, &splice))
            {
                goto cleanup;
            }
            if (false == mp4_bump_sizes(p_moov, &ancestors, -(int64_t)size32))
            {
                goto cleanup;
            }
            udta_end -= size32;
            continue;
        }
        offset += size32;
    }
    ok = true;

cleanup:

    return ok;
}

static bool mp4_image_data_type(const byte_span_t * p_image, uint32_t * p_type)
{
    bool ok = false;
    image_info_t info = { 0 };

    if (false == image_probe(p_image, &info))
    {
        goto cleanup;
    }
    *p_type = (IMAGE_KIND_PNG == info.kind) ? MP4_DATA_TYPE_PNG : MP4_DATA_TYPE_JPEG;
    ok = true;

cleanup:

    return ok;
}

static bool mp4_item_value_bytes(const edit_item_t * p_item, byte_span_t * p_value, uint32_t * p_type)
{
    bool ok = false;
    meta_pair_t pair = { 0 };
    uint64_t value_size = 0u;

    p_value->p_data = NULL;
    p_value->size = 0u;
    if (META_KIND_PAIR == p_item->p_key->kind)
    {
        if (false == meta_pair_parse(p_item->p_value, &pair))
        {
            goto cleanup;
        }
        value_size = (MP4_TYPE_DISK == p_item->p_key->mp4_atom) ? MP4_DISK_VALUE_SIZE : MP4_TRKN_VALUE_SIZE;
        if (false == span_alloc(p_value, value_size))
        {
            goto cleanup;
        }
        be_write_u16(&p_value->p_data[MP4_PAIR_NUMBER_OFFSET], (uint16_t)pair.number);
        be_write_u16(&p_value->p_data[MP4_PAIR_TOTAL_OFFSET], (uint16_t)pair.total);
        *p_type = MP4_DATA_TYPE_BINARY;
        ok = true;
        goto cleanup;
    }
    if (META_KIND_IMAGE == p_item->p_key->kind)
    {
        if (false == file_read_whole(p_item->p_value, MP4_COVER_FILE_MAX, p_value))
        {
            con_write_line(L"Error: could not read the cover image file (it must exist and be at most 32 MB).");
            goto cleanup;
        }
        if (false == mp4_image_data_type(p_value, p_type))
        {
            con_write_line(L"Error: the cover image must be a JPEG or PNG file.");
            span_free(p_value);
            goto cleanup;
        }
        ok = true;
        goto cleanup;
    }
    if (false == wide_to_utf8(p_item->p_value, p_value))
    {
        goto cleanup;
    }
    *p_type = MP4_DATA_TYPE_UTF8;
    ok = true;

cleanup:

    return ok;
}

static bool mp4_build_item_bytes(const edit_item_t * p_item, byte_buffer_t * p_out)
{
    bool ok = false;
    byte_span_t value = { 0 };
    uint64_t item_total = 0u;
    uint32_t data_type = 0u;

    if (false == mp4_item_value_bytes(p_item, &value, &data_type))
    {
        goto cleanup;
    }
    item_total = MP4_ILST_ITEM_OVERHEAD + value.size;
    if (MP4_SIZE_FIELD_MAX < item_total)
    {
        goto cleanup;
    }
    ok = mp4_append_u32(p_out, (uint32_t)item_total);
    ok = ok && mp4_append_fourcc(p_out, p_item->p_key->mp4_atom);
    ok = ok && mp4_append_u32(p_out, (uint32_t)(item_total - MP4_BOX_HEADER_SIZE));
    ok = ok && mp4_append_fourcc(p_out, MP4_TYPE_DATA);
    ok = ok && mp4_append_u32(p_out, data_type);
    ok = ok && mp4_append_u32(p_out, 0u);
    ok = ok && buf_append(p_out, value.p_data, value.size);

cleanup:
    span_free(&value);

    return ok;
}

static bool mp4_apply_item(byte_buffer_t * p_moov, const mp4_path_t * p_path, const edit_item_t * p_item)
{
    bool ok = false;
    box_find_t find = { 0 };
    box_ref_t ref = { 0 };
    byte_buffer_t item_bytes = { 0 };
    buffer_splice_t splice = { 0 };
    int64_t delta = 0;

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
        ok = mp4_bump_sizes(p_moov, &p_path->ancestors, -(int64_t)ref.size);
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
    ok = mp4_bump_sizes(p_moov, &p_path->ancestors, delta);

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

    entry_count = be_read_u32(&p_patch->p_moov->p_data[payload_start + MP4_TABLE_COUNT_OFFSET]);
    entry_offset = payload_start + MP4_TABLE_ENTRIES_OFFSET;
    for (index = 0u; index < entry_count; index++)
    {
        if ((entry_offset + MP4_STCO_ENTRY_SIZE) > payload_end)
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
        entry_offset += MP4_STCO_ENTRY_SIZE;
    }
}

static void mp4_patch_chunk_table64(mp4_patch_t * p_patch, uint64_t payload_start, uint64_t payload_end)
{
    uint32_t entry_count = 0u;
    uint64_t entry_offset = 0u;
    uint64_t value = 0u;
    uint32_t index = 0u;

    entry_count = be_read_u32(&p_patch->p_moov->p_data[payload_start + MP4_TABLE_COUNT_OFFSET]);
    entry_offset = payload_start + MP4_TABLE_ENTRIES_OFFSET;
    for (index = 0u; index < entry_count; index++)
    {
        if ((entry_offset + MP4_CO64_ENTRY_SIZE) > payload_end)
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
        entry_offset += MP4_CO64_ENTRY_SIZE;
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
        box_type = le_read_u32(&p_patch->p_moov->p_data[offset + MP4_BOX_TYPE_OFFSET]);
        if ((MP4_BOX_HEADER_SIZE > size32) || ((offset + size32) > end))
        {
            p_patch->ok = false;

            return;
        }
        payload_start = offset + MP4_BOX_HEADER_SIZE;
        if (MP4_TYPE_STCO == box_type)
        {
            if ((payload_start + MP4_TABLE_ENTRIES_OFFSET) <= (offset + size32))
            {
                mp4_patch_chunk_table(p_patch, payload_start, offset + size32);
            }
        }
        else if (MP4_TYPE_CO64 == box_type)
        {
            if ((payload_start + MP4_TABLE_ENTRIES_OFFSET) <= (offset + size32))
            {
                mp4_patch_chunk_table64(p_patch, payload_start, offset + size32);
            }
        }
        else if (MP4_TYPE_META == box_type)
        {
            mp4_patch_walk(p_patch, offset + mp4_meta_child_skip(p_patch->p_moov, offset), offset + size32);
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

static bool mp4_check_editable(const mp4_layout_t * p_layout)
{
    bool ok = false;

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

static bool mp4_load_moov(file_t * p_file, const mp4_layout_t * p_layout, byte_buffer_t * p_moov)
{
    bool ok = false;
    byte_span_t window = { 0 };

    if (false == buf_init(p_moov, p_layout->moov_total))
    {
        goto cleanup;
    }
    window.p_data = p_moov->p_data;
    window.size = p_layout->moov_total;
    if (false == file_read_at(p_file, p_layout->moov_offset, &window))
    {
        con_write_line(L"Error: failed to read the moov box.");
        goto cleanup;
    }
    p_moov->size = p_layout->moov_total;
    ok = true;

cleanup:

    return ok;
}

static void mp4_make_plan(const mp4_layout_t * p_layout, uint64_t new_size, mp4_plan_t * p_plan)
{
    uint64_t available = 0u;
    uint64_t leftover = 0u;

    mem_zero(p_plan, sizeof(*p_plan));
    if (true == p_layout->moov_is_last)
    {
        p_plan->strategy = MP4_STRATEGY_TRUNCATE;
        p_plan->region_total = p_layout->moov_total;

        return;
    }
    available = p_layout->moov_total;
    if (true == p_layout->next_is_free)
    {
        available += p_layout->next_total;
    }
    if (new_size <= available)
    {
        leftover = available - new_size;
        if ((0u == leftover) || (MP4_EMPTY_BOX_SIZE <= leftover))
        {
            p_plan->strategy = MP4_STRATEGY_PAD;
            p_plan->pad_size = leftover;
            p_plan->region_total = available;

            return;
        }
    }
    p_plan->strategy = MP4_STRATEGY_REWRITE;
    p_plan->pad_size = MP4_PADDING_RESERVE;
    p_plan->region_total = available;
    p_plan->delta = (int64_t)(new_size + MP4_PADDING_RESERVE) - (int64_t)available;
}

static void mp4_print_plan(const mp4_layout_t * p_layout, uint64_t new_size, const mp4_plan_t * p_plan)
{
    con_write(L"moov: ");
    con_write_u64(p_layout->moov_total);
    con_write(L" -> ");
    con_write_u64(new_size);
    con_write(L" bytes; ");
    if (MP4_STRATEGY_TRUNCATE == p_plan->strategy)
    {
        con_write_line(L"in place (moov is the last box, no chunk offsets change).");
    }
    else if (MP4_STRATEGY_PAD == p_plan->strategy)
    {
        con_write(L"in place (fits in existing moov/free space, ");
        con_write_u64(p_plan->pad_size);
        con_write_line(L" bytes of padding remain).");
    }
    else
    {
        con_write(L"full rewrite (chunk offsets shift by ");
        if (0 > p_plan->delta)
        {
            con_write(L"-");
            con_write_u64((uint64_t)(-p_plan->delta));
        }
        else
        {
            con_write_u64((uint64_t)p_plan->delta);
        }
        con_write(L" bytes, ");
        con_write_u64(p_plan->pad_size);
        con_write_line(L" bytes of padding reserved for future in-place edits).");
    }
}

static bool mp4_write_free_box(file_t * p_file, uint64_t offset, uint64_t size)
{
    bool ok = false;
    byte_span_t bytes = { 0 };

    if (0u == size)
    {
        ok = true;
        goto cleanup;
    }
    if ((MP4_EMPTY_BOX_SIZE > size) || (MP4_SIZE_FIELD_MAX < size))
    {
        goto cleanup;
    }
    if (false == span_alloc(&bytes, size))
    {
        goto cleanup;
    }
    be_write_u32(bytes.p_data, (uint32_t)size);
    le_write_u32(&bytes.p_data[MP4_BOX_TYPE_OFFSET], MP4_TYPE_FREE);
    ok = file_write_at(p_file, offset, &bytes);

cleanup:
    span_free(&bytes);

    return ok;
}

static bool mp4_write_in_place(const wchar_t * p_path, const mp4_rewrite_t * p_rewrite)
{
    bool ok = false;
    file_t rw_file = { 0 };
    byte_span_t moov_span = { 0 };
    uint64_t moov_end = 0u;
    bool opened = false;

    rw_file.h_file = INVALID_HANDLE_VALUE;
    if (false == file_open(p_path, true, &rw_file))
    {
        con_write_line(L"Error: could not open the file for writing.");
        goto cleanup;
    }
    opened = true;
    moov_span.p_data = p_rewrite->p_moov->p_data;
    moov_span.size = p_rewrite->p_moov->size;
    moov_end = p_rewrite->p_layout->moov_offset + moov_span.size;
    if (false == file_write_at(&rw_file, p_rewrite->p_layout->moov_offset, &moov_span))
    {
        con_write_line(L"Error: failed to write the moov box.");
        goto cleanup;
    }
    if (MP4_STRATEGY_TRUNCATE == p_rewrite->p_plan->strategy)
    {
        if (false == file_truncate(&rw_file, moov_end))
        {
            con_write_line(L"Error: failed to set the new file length.");
            goto cleanup;
        }
    }
    else
    {
        if (false == mp4_write_free_box(&rw_file, moov_end, p_rewrite->p_plan->pad_size))
        {
            con_write_line(L"Error: failed to write the padding box.");
            goto cleanup;
        }
    }
    ok = true;

cleanup:
    if (true == opened)
    {
        file_close(&rw_file);
    }

    return ok;
}

static bool mp4_write_rewrite(const mp4_rewrite_t * p_rewrite, const wchar_t * p_temp_path)
{
    bool ok = false;
    file_t temp_file = { 0 };
    file_copy_t copy = { 0 };
    byte_span_t moov_span = { 0 };
    uint64_t region_end = 0u;

    temp_file.h_file = INVALID_HANDLE_VALUE;
    if (false == file_create(p_temp_path, &temp_file))
    {
        con_write_line(L"Error: could not create the temporary output file.");
        goto cleanup;
    }
    copy.p_source = p_rewrite->p_file;
    copy.p_target = &temp_file;
    if (false == file_copy_range(&copy, 0u, p_rewrite->p_layout->moov_offset))
    {
        goto cleanup;
    }
    moov_span.p_data = p_rewrite->p_moov->p_data;
    moov_span.size = p_rewrite->p_moov->size;
    if (false == file_append(&temp_file, &moov_span))
    {
        goto cleanup;
    }
    if (false == mp4_write_free_box(&temp_file, temp_file.size, p_rewrite->p_plan->pad_size))
    {
        goto cleanup;
    }
    region_end = p_rewrite->p_layout->moov_offset + p_rewrite->p_plan->region_total;
    if (false == file_copy_range(&copy, region_end, p_rewrite->p_file->size - region_end))
    {
        goto cleanup;
    }
    ok = true;

cleanup:
    file_close(&temp_file);

    return ok;
}

static bool mp4_commit(const wchar_t * p_path, const edit_request_t * p_request, mp4_rewrite_t * p_rewrite)
{
    bool ok = false;
    wchar_t * p_temp_path = NULL;
    mp4_patch_t patch = { 0 };
    byte_buffer_t * p_moov = NULL;
    bool temp_created = false;

    p_moov = p_rewrite->p_moov;
    if (MP4_STRATEGY_REWRITE != p_rewrite->p_plan->strategy)
    {
        file_close(p_rewrite->p_file);
        if ((true == p_request->keep_backup) && (false == file_make_backup(p_path)))
        {
            con_write_line(L"Error: could not create the backup copy.");
            goto cleanup;
        }
        if (false == mp4_write_in_place(p_path, p_rewrite))
        {
            goto cleanup;
        }
        con_write_line((MP4_STRATEGY_TRUNCATE == p_rewrite->p_plan->strategy) ? L"Updated in place: moov rewritten at the end of the file (no chunk offsets changed)." : L"Updated in place: moov rewritten into existing free space (no chunk offsets changed).");
        ok = true;
        goto cleanup;
    }
    if (0 != p_rewrite->p_plan->delta)
    {
        patch.p_moov = p_moov;
        patch.delta = p_rewrite->p_plan->delta;
        patch.boundary = p_rewrite->p_layout->moov_offset;
        patch.ok = true;
        mp4_patch_walk(&patch, MP4_BOX_HEADER_SIZE, p_moov->size);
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
    temp_created = true;
    if (false == mp4_write_rewrite(p_rewrite, p_temp_path))
    {
        goto cleanup;
    }
    file_close(p_rewrite->p_file);
    if (false == file_replace(p_temp_path, p_path, p_request->keep_backup))
    {
        con_write_line(L"Error: could not replace the original file.");
        goto cleanup;
    }
    temp_created = false;
    con_write(L"Updated: file rewritten with chunk offsets patched; ");
    con_write_u64(p_rewrite->p_plan->pad_size);
    con_write_line(L" bytes of padding reserved after moov so later edits can be applied in place.");
    ok = true;

cleanup:
    if (true == temp_created)
    {
        DeleteFileW(p_temp_path);
    }
    mem_free(p_temp_path);

    return ok;
}

bool mp4_edit(const wchar_t * p_path, const edit_request_t * p_request)
{
    bool ok = false;
    file_t input_file = { 0 };
    mp4_layout_t layout = { 0 };
    byte_buffer_t moov = { 0 };
    mp4_path_t path = { 0 };
    mp4_plan_t plan = { 0 };
    mp4_rewrite_t rewrite = { 0 };
    uint32_t index = 0u;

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
    if (false == mp4_scan_layout(&input_file, &layout))
    {
        con_write_line(L"Error: could not parse the top-level box structure.");
        goto cleanup;
    }
    if (false == mp4_check_editable(&layout))
    {
        goto cleanup;
    }
    if (false == mp4_load_moov(&input_file, &layout, &moov))
    {
        goto cleanup;
    }
    if (false == mp4_reject_mvex(&moov))
    {
        goto cleanup;
    }
    if (false == mp4_remove_udta_text(&moov, p_request))
    {
        con_write_line(L"Error: could not parse the udta box contents.");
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
    mp4_make_plan(&layout, moov.size, &plan);
    if (true == p_request->dry_run)
    {
        con_write(L"Dry run: ");
        mp4_print_plan(&layout, moov.size, &plan);
        ok = true;
        goto cleanup;
    }
    rewrite.p_file = &input_file;
    rewrite.p_layout = &layout;
    rewrite.p_plan = &plan;
    rewrite.p_moov = &moov;
    ok = mp4_commit(p_path, p_request, &rewrite);

cleanup:
    file_close(&input_file);
    buf_free(&moov);

    return ok;
}

static bool mp4_read_one_tag(const byte_buffer_t * p_moov, const box_ref_t * p_item, tag_set_t * p_tags)
{
    bool ok = false;
    box_find_t find = { 0 };
    box_ref_t data_ref = { 0 };
    str_builder_t builder = { 0 };
    byte_span_t value = { 0 };
    meta_pair_t pair = { 0 };
    uint32_t value_type = 0u;
    const meta_key_t * p_key = NULL;

    p_key = meta_key_by_mp4(le_read_u32(&p_moov->p_data[p_item->offset + MP4_BOX_TYPE_OFFSET]));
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
    value.p_data = &p_moov->p_data[data_ref.offset + (MP4_ILST_ITEM_OVERHEAD - MP4_BOX_HEADER_SIZE)];
    value.size = data_ref.size - (MP4_ILST_ITEM_OVERHEAD - MP4_BOX_HEADER_SIZE);
    ok = true;
    if (META_KIND_PAIR == p_key->kind)
    {
        if ((MP4_DATA_TYPE_BINARY == value_type) && (true == mp4_pair_from_value(&value, &pair)))
        {
            ok = tag_set_add(p_tags, p_key, meta_pair_format(&pair));
        }
        goto cleanup;
    }
    if (META_KIND_IMAGE == p_key->kind)
    {
        sb_text(&builder, (MP4_DATA_TYPE_PNG == value_type) ? L"(PNG image, " : L"(JPEG image, ");
        sb_u64(&builder, value.size);
        sb_text(&builder, L" bytes)");
        ok = tag_set_add(p_tags, p_key, sb_take(&builder));
        goto cleanup;
    }
    if (MP4_DATA_TYPE_UTF8 == value_type)
    {
        sb_utf8_span(&builder, &value);
        ok = tag_set_add(p_tags, p_key, sb_take(&builder));
    }

cleanup:
    sb_free(&builder);

    return ok;
}

static bool mp4_read_ilst_tags(const byte_buffer_t * p_moov, const mp4_path_t * p_path, tag_set_t * p_tags)
{
    bool ok = false;
    box_ref_t item_ref = { 0 };
    uint64_t offset = 0u;
    uint64_t ilst_end = 0u;
    uint32_t item_size = 0u;

    ilst_end = p_path->ilst_offset + be_read_u32(&p_moov->p_data[p_path->ilst_offset]);
    offset = p_path->ilst_offset + MP4_BOX_HEADER_SIZE;
    while ((offset + MP4_BOX_HEADER_SIZE) <= ilst_end)
    {
        item_size = be_read_u32(&p_moov->p_data[offset]);
        if ((MP4_BOX_HEADER_SIZE > item_size) || ((offset + item_size) > ilst_end))
        {
            break;
        }
        item_ref.offset = offset;
        item_ref.size = item_size;
        item_ref.found = true;
        if (false == mp4_read_one_tag(p_moov, &item_ref, p_tags))
        {
            goto cleanup;
        }
        offset += item_size;
    }
    ok = true;

cleanup:

    return ok;
}

static bool mp4_read_udta_tags(const byte_buffer_t * p_moov, const mp4_path_t * p_path, tag_set_t * p_tags)
{
    bool ok = false;
    str_builder_t builder = { 0 };
    byte_span_t payload = { 0 };
    uint64_t offset = 0u;
    uint64_t udta_end = 0u;
    uint32_t size32 = 0u;
    uint32_t box_type = 0u;
    const meta_key_t * p_key = NULL;

    if (false == p_path->udta_found)
    {
        ok = true;
        goto cleanup;
    }
    udta_end = p_path->udta_offset + be_read_u32(&p_moov->p_data[p_path->udta_offset]);
    offset = p_path->udta_offset + MP4_BOX_HEADER_SIZE;
    while ((offset + MP4_BOX_HEADER_SIZE) <= udta_end)
    {
        size32 = be_read_u32(&p_moov->p_data[offset]);
        box_type = le_read_u32(&p_moov->p_data[offset + MP4_BOX_TYPE_OFFSET]);
        if ((MP4_BOX_HEADER_SIZE > size32) || ((offset + size32) > udta_end))
        {
            break;
        }
        p_key = mp4_key_by_udta_atom(box_type);
        if ((NULL != p_key) && (META_KIND_TEXT == p_key->kind) && (NULL == tag_set_get(p_tags, p_key)))
        {
            payload.p_data = &p_moov->p_data[offset + MP4_BOX_HEADER_SIZE];
            payload.size = size32 - MP4_BOX_HEADER_SIZE;
            if (true == mp4_sb_udta_text(&builder, &payload))
            {
                if (false == tag_set_add(p_tags, p_key, sb_take(&builder)))
                {
                    goto cleanup;
                }
            }
            sb_reset(&builder);
        }
        offset += size32;
    }
    ok = true;

cleanup:
    sb_free(&builder);

    return ok;
}

bool mp4_read_tags(file_t * p_file, tag_set_t * p_tags)
{
    bool ok = false;
    mp4_layout_t layout = { 0 };
    byte_buffer_t moov = { 0 };
    mp4_path_t path = { 0 };
    str_builder_t capture = { 0 };
    bool loaded = false;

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
    con_capture_begin(&capture);
    loaded = mp4_load_moov(p_file, &layout, &moov);
    con_capture_end();
    if (false == loaded)
    {
        ok = false;
        goto cleanup;
    }
    if (false == mp4_locate_ilst(&moov, &path))
    {
        goto cleanup;
    }
    if (true == path.found)
    {
        if (false == mp4_read_ilst_tags(&moov, &path, p_tags))
        {
            ok = false;
            goto cleanup;
        }
    }
    if (false == mp4_read_udta_tags(&moov, &path, p_tags))
    {
        ok = false;
        goto cleanup;
    }

cleanup:
    con_capture_end();
    sb_free(&capture);
    buf_free(&moov);

    return ok;
}

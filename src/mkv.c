#include "mkv.h"

#define MKV_ID_MAX_BYTES (4u)
#define MKV_SIZE_MAX_BYTES (8u)
#define MKV_HEADER_READ_MAX (12u)
#define MKV_VALUE_READ_MAX (512u)
#define MKV_TAG_READ_MAX (4096u)
#define MKV_BINARY_PREVIEW_MAX (16u)
#define MKV_VOID_MIN_BYTES (2u)
#define MKV_VINT_DATA_BITS (7u)
#define MKV_MARKER_TOP_BIT (0x80u)
#define MKV_DOUBLE_PRINT_LIMIT (9000000000000000.0)
#define MKV_NS_PER_MS (1000000u)
#define MKV_DEFAULT_TIMESTAMP_SCALE (1000000u)
#define MKV_FLOAT32_BYTES (4u)
#define MKV_FLOAT64_BYTES (8u)
#define MKV_DATE_BYTES (8u)
#define MKV_UINT_MAX_BYTES (8u)
#define MKV_DOUBLE_SCALE (1000u)
#define MKV_DOUBLE_DECIMALS (3u)
#define MKV_VINT_RESERVED (2ull)

#define MKV_ID_SEGMENT (0x18538067u)
#define MKV_ID_INFO (0x1549A966u)
#define MKV_ID_CLUSTER (0x1F43B675u)
#define MKV_ID_CUES (0x1C53BB6Bu)
#define MKV_ID_TITLE (0x7BA9u)
#define MKV_ID_VOID (0xECu)
#define MKV_ID_CRC32 (0xBFu)
#define MKV_ID_SEEKHEAD (0x114D9B74u)
#define MKV_ID_SEEK (0x4DBBu)
#define MKV_ID_SEEKID (0x53ABu)
#define MKV_ID_SEEKPOSITION (0x53ACu)
#define MKV_SEEK_ENTRY_MAX (32u)
#define MKV_SEGMENT_ID_BYTES (4u)
#define MKV_INFO_ID_BYTES (4u)
#define MKV_INFO_LOAD_MAX (1048576u)
#define MKV_BITS_PER_BYTE (8u)
#define MKV_SEEKHEAD_LOAD_MAX (65536u)
#define MKV_POSITION_FIELD_BYTES (8u)
#define MKV_ID_TIMESTAMP_SCALE (0x2AD7B1u)
#define MKV_ID_DURATION (0x4489u)
#define MKV_ID_TRACK_TYPE (0x83u)
#define MKV_TRACK_TYPE_VIDEO (1u)
#define MKV_TRACK_TYPE_AUDIO (2u)
#define MKV_TRACK_TYPE_COMPLEX (3u)
#define MKV_TRACK_TYPE_LOGO (16u)
#define MKV_TRACK_TYPE_SUBTITLE (17u)
#define MKV_TRACK_TYPE_BUTTONS (18u)
#define MKV_TRACK_TYPE_CONTROL (32u)
#define MKV_TRACK_TYPE_METADATA (33u)
#define MKV_ID_TAGS (0x1254C367u)
#define MKV_ID_TAG (0x7373u)
#define MKV_ID_TARGETS (0x63C0u)
#define MKV_ID_TARGET_TYPE_VALUE (0x68CAu)
#define MKV_ID_TAG_TRACK_UID (0x63C5u)
#define MKV_ID_TAG_EDITION_UID (0x63C9u)
#define MKV_ID_TAG_CHAPTER_UID (0x63C4u)
#define MKV_ID_TAG_ATTACHMENT_UID (0x63C6u)
#define MKV_ID_SIMPLE_TAG (0x67C8u)
#define MKV_ID_TAG_NAME (0x45A3u)
#define MKV_ID_TAG_LANGUAGE (0x447Au)
#define MKV_ID_TAG_STRING (0x4487u)
#define MKV_TARGET_TYPE_GLOBAL (50u)
#define MKV_TAGS_LOAD_MAX (4194304u)
#define MKV_TOP_SCAN_ELEMENT_MAX (1000000u)

typedef enum
{
    EBML_KIND_MASTER = 0,
    EBML_KIND_UINT,
    EBML_KIND_STRING,
    EBML_KIND_UTF8,
    EBML_KIND_FLOAT,
    EBML_KIND_DATE,
    EBML_KIND_BINARY
} ebml_kind_t;

typedef struct
{
    uint32_t id;
    uint8_t kind;
    const wchar_t * p_name;
} ebml_info_t;

typedef struct
{
    uint64_t value;
    uint32_t length;
    bool valid;
    bool unknown;
} vint_t;

typedef struct
{
    uint64_t start;
    uint64_t end;
} mkv_range_t;

typedef struct
{
    uint64_t offset;
    uint64_t data_offset;
    uint64_t data_size;
    uint64_t end;
    uint32_t id;
    bool size_unknown;
    bool valid;
} mkv_element_t;

typedef struct
{
    uint32_t id;
    mkv_element_t element;
    bool found;
} mkv_find_t;

typedef struct
{
    uint32_t element_id;
    uint64_t target_offset;
    uint64_t position_field_offset;
    uint64_t position_field_size;
} mkv_seek_entry_t;

typedef struct
{
    mkv_seek_entry_t entries[MKV_SEEK_ENTRY_MAX];
    uint32_t count;
} mkv_seek_list_t;

typedef struct
{
    mkv_element_t segment;
    mkv_element_t info;
    mkv_element_t seekhead;
    mkv_element_t tags;
    uint64_t first_cluster_offset;
    bool info_found;
    bool seekhead_found;
    bool tags_found;
    bool cluster_seen;
} mkv_top_t;

typedef struct
{
    uint32_t target_id;
    uint64_t new_position;
} mkv_reloc_t;

typedef struct
{
    file_t * p_file;
    uint64_t timestamp_scale;
    uint64_t cluster_count;
    uint64_t cluster_bytes;
    mkv_seek_list_t seek_list;
    bool seek_list_checked;
    bool clusters_skipped;
} mkv_ctx_t;

typedef struct
{
    uint64_t offset;
    uint64_t available;
} mkv_slot_t;

static bool mkv_read_element(file_t * p_file, const mkv_range_t * p_range, mkv_element_t * p_element);
static bool mkv_find_child(file_t * p_file, const mkv_range_t * p_range, mkv_find_t * p_find);
static bool mkv_scan_top(file_t * p_file, mkv_top_t * p_top);
static bool mkv_collect_seek_list(file_t * p_file, const mkv_top_t * p_top, mkv_seek_list_t * p_list);
static uint32_t mkv_id_length(uint32_t id);
static bool mkv_append_id(byte_buffer_t * p_out, uint32_t id);
static bool mkv_append_size(byte_buffer_t * p_out, uint64_t value, uint32_t length);

static const ebml_info_t g_ebml_table[] =
{
    { 0x1A45DFA3u, EBML_KIND_MASTER, L"EBML Header" },
    { 0x4286u, EBML_KIND_UINT, L"EBMLVersion" },
    { 0x42F7u, EBML_KIND_UINT, L"EBMLReadVersion" },
    { 0x42F2u, EBML_KIND_UINT, L"EBMLMaxIDLength" },
    { 0x42F3u, EBML_KIND_UINT, L"EBMLMaxSizeLength" },
    { 0x4282u, EBML_KIND_STRING, L"DocType" },
    { 0x4287u, EBML_KIND_UINT, L"DocTypeVersion" },
    { 0x4285u, EBML_KIND_UINT, L"DocTypeReadVersion" },
    { 0x18538067u, EBML_KIND_MASTER, L"Segment" },
    { 0x114D9B74u, EBML_KIND_MASTER, L"SeekHead" },
    { 0x4DBBu, EBML_KIND_MASTER, L"Seek" },
    { 0x53ABu, EBML_KIND_BINARY, L"SeekID" },
    { 0x53ACu, EBML_KIND_UINT, L"SeekPosition" },
    { 0x1549A966u, EBML_KIND_MASTER, L"SegmentInfo" },
    { 0x73A4u, EBML_KIND_BINARY, L"SegmentUID" },
    { 0x2AD7B1u, EBML_KIND_UINT, L"TimestampScale" },
    { 0x4489u, EBML_KIND_FLOAT, L"Duration" },
    { 0x4461u, EBML_KIND_DATE, L"DateUTC" },
    { 0x7BA9u, EBML_KIND_UTF8, L"Title" },
    { 0x4D80u, EBML_KIND_UTF8, L"MuxingApp" },
    { 0x5741u, EBML_KIND_UTF8, L"WritingApp" },
    { 0x1654AE6Bu, EBML_KIND_MASTER, L"Tracks" },
    { 0xAEu, EBML_KIND_MASTER, L"TrackEntry" },
    { 0xD7u, EBML_KIND_UINT, L"TrackNumber" },
    { 0x73C5u, EBML_KIND_UINT, L"TrackUID" },
    { 0x83u, EBML_KIND_UINT, L"TrackType" },
    { 0x88u, EBML_KIND_UINT, L"FlagDefault" },
    { 0x9Cu, EBML_KIND_UINT, L"FlagLacing" },
    { 0x23E383u, EBML_KIND_UINT, L"DefaultDuration" },
    { 0x536Eu, EBML_KIND_UTF8, L"Name" },
    { 0x22B59Cu, EBML_KIND_STRING, L"Language" },
    { 0x86u, EBML_KIND_STRING, L"CodecID" },
    { 0x63A2u, EBML_KIND_BINARY, L"CodecPrivate" },
    { 0xE0u, EBML_KIND_MASTER, L"Video" },
    { 0xB0u, EBML_KIND_UINT, L"PixelWidth" },
    { 0xBAu, EBML_KIND_UINT, L"PixelHeight" },
    { 0x54B0u, EBML_KIND_UINT, L"DisplayWidth" },
    { 0x54BAu, EBML_KIND_UINT, L"DisplayHeight" },
    { 0xE1u, EBML_KIND_MASTER, L"Audio" },
    { 0xB5u, EBML_KIND_FLOAT, L"SamplingFrequency" },
    { 0x9Fu, EBML_KIND_UINT, L"Channels" },
    { 0x6264u, EBML_KIND_UINT, L"BitDepth" },
    { 0x1F43B675u, EBML_KIND_MASTER, L"Cluster" },
    { 0xE7u, EBML_KIND_UINT, L"Timestamp" },
    { 0xA3u, EBML_KIND_BINARY, L"SimpleBlock" },
    { 0xA0u, EBML_KIND_MASTER, L"BlockGroup" },
    { 0x1C53BB6Bu, EBML_KIND_MASTER, L"Cues" },
    { 0x1043A770u, EBML_KIND_MASTER, L"Chapters" },
    { 0x45B9u, EBML_KIND_MASTER, L"EditionEntry" },
    { 0xB6u, EBML_KIND_MASTER, L"ChapterAtom" },
    { 0x73C4u, EBML_KIND_UINT, L"ChapterUID" },
    { 0x91u, EBML_KIND_UINT, L"ChapterTimeStart" },
    { 0x80u, EBML_KIND_MASTER, L"ChapterDisplay" },
    { 0x85u, EBML_KIND_UTF8, L"ChapterString" },
    { 0x437Cu, EBML_KIND_STRING, L"ChapterLanguage" },
    { 0x1254C367u, EBML_KIND_MASTER, L"Tags" },
    { 0x7373u, EBML_KIND_MASTER, L"Tag" },
    { 0x63C0u, EBML_KIND_MASTER, L"Targets" },
    { 0x68CAu, EBML_KIND_UINT, L"TargetTypeValue" },
    { 0x67C8u, EBML_KIND_MASTER, L"SimpleTag" },
    { 0x45A3u, EBML_KIND_UTF8, L"TagName" },
    { 0x4487u, EBML_KIND_UTF8, L"TagString" },
    { 0x447Au, EBML_KIND_STRING, L"TagLanguage" },
    { 0x1941A469u, EBML_KIND_MASTER, L"Attachments" },
    { 0x61A7u, EBML_KIND_MASTER, L"AttachedFile" },
    { 0x466Eu, EBML_KIND_UTF8, L"FileName" },
    { 0x4660u, EBML_KIND_STRING, L"FileMimeType" },
    { 0x465Cu, EBML_KIND_BINARY, L"FileData" },
    { 0x46AEu, EBML_KIND_UINT, L"FileUID" },
    { 0xECu, EBML_KIND_BINARY, L"Void" },
    { 0xBFu, EBML_KIND_BINARY, L"CRC-32" },
};

static const ebml_info_t * mkv_lookup(uint32_t id)
{
    const ebml_info_t * p_info = NULL;
    uint32_t index = 0u;

    for (index = 0u; index < (uint32_t)(sizeof(g_ebml_table) / sizeof(g_ebml_table[0])); index++)
    {
        if (id == g_ebml_table[index].id)
        {
            p_info = &g_ebml_table[index];
            goto cleanup;
        }
    }

cleanup:

    return p_info;
}

static uint32_t mkv_vint_length(uint8_t first_byte)
{
    uint32_t length = 0u;
    uint8_t mask = MKV_MARKER_TOP_BIT;

    while ((0u != mask) && (0u == (first_byte & mask)))
    {
        length++;
        mask >>= 1;
    }
    length++;

    return length;
}

static void mkv_parse_id(const uint8_t * p_data, uint64_t available, vint_t * p_out)
{
    uint32_t index = 0u;

    p_out->valid = false;
    p_out->value = 0u;
    p_out->unknown = false;
    if (0u == available)
    {
        return;
    }
    if (0u == p_data[0])
    {
        return;
    }
    p_out->length = mkv_vint_length(p_data[0]);
    if ((MKV_ID_MAX_BYTES < p_out->length) || (available < p_out->length))
    {
        return;
    }
    for (index = 0u; index < p_out->length; index++)
    {
        p_out->value = (p_out->value << MKV_BITS_PER_BYTE) | p_data[index];
    }
    p_out->valid = true;
}

static void mkv_parse_size(const uint8_t * p_data, uint64_t available, vint_t * p_out)
{
    uint32_t index = 0u;
    uint64_t all_ones = 0u;

    p_out->valid = false;
    p_out->value = 0u;
    p_out->unknown = false;
    if (0u == available)
    {
        return;
    }
    if (0u == p_data[0])
    {
        return;
    }
    p_out->length = mkv_vint_length(p_data[0]);
    if ((MKV_SIZE_MAX_BYTES < p_out->length) || (available < p_out->length))
    {
        return;
    }
    p_out->value = (uint64_t)(p_data[0] & (uint8_t)(BYTE_MASK >> p_out->length));
    for (index = 1u; index < p_out->length; index++)
    {
        p_out->value = (p_out->value << MKV_BITS_PER_BYTE) | p_data[index];
    }
    all_ones = (1ull << (MKV_VINT_DATA_BITS * p_out->length)) - 1ull;
    if (all_ones == p_out->value)
    {
        p_out->unknown = true;
    }
    p_out->valid = true;
}

static bool mkv_read_element(file_t * p_file, const mkv_range_t * p_range, mkv_element_t * p_element)
{
    bool ok = false;
    byte_span_t header = { 0 };
    uint64_t available = 0u;
    vint_t id_vint = { 0 };
    vint_t size_vint = { 0 };

    p_element->valid = false;
    p_element->offset = p_range->start;
    available = p_range->end - p_range->start;
    if (MKV_VOID_MIN_BYTES > available)
    {
        goto cleanup;
    }
    if (false == span_alloc(&header, MKV_HEADER_READ_MAX))
    {
        goto cleanup;
    }
    header.size = (MKV_HEADER_READ_MAX > available) ? available : MKV_HEADER_READ_MAX;
    if (false == file_read_at(p_file, p_range->start, &header))
    {
        goto cleanup;
    }
    mkv_parse_id(header.p_data, header.size, &id_vint);
    if (false == id_vint.valid)
    {
        goto cleanup;
    }
    mkv_parse_size(&header.p_data[id_vint.length], header.size - id_vint.length, &size_vint);
    if (false == size_vint.valid)
    {
        goto cleanup;
    }
    p_element->id = (uint32_t)id_vint.value;
    p_element->data_offset = p_range->start + id_vint.length + size_vint.length;
    p_element->size_unknown = size_vint.unknown;
    if (true == size_vint.unknown)
    {
        p_element->data_size = p_range->end - p_element->data_offset;
    }
    else
    {
        p_element->data_size = size_vint.value;
    }
    p_element->end = p_element->data_offset + p_element->data_size;
    if (p_element->end > p_range->end)
    {
        goto cleanup;
    }
    p_element->valid = true;
    ok = true;

cleanup:
    span_free(&header);

    return ok;
}

static bool mkv_read_value(file_t * p_file, const mkv_element_t * p_element, byte_span_t * p_span)
{
    bool ok = false;
    uint64_t read_size = 0u;

    p_span->p_data = NULL;
    p_span->size = 0u;
    read_size = p_element->data_size;
    if (0u == read_size)
    {
        ok = true;
        goto cleanup;
    }
    if (MKV_VALUE_READ_MAX < read_size)
    {
        read_size = MKV_VALUE_READ_MAX;
    }
    if (false == span_alloc(p_span, read_size))
    {
        goto cleanup;
    }
    ok = file_read_at(p_file, p_element->data_offset, p_span);
    if (false == ok)
    {
        span_free(p_span);
    }

cleanup:

    return ok;
}

static uint64_t mkv_uint_from_span(const byte_span_t * p_span)
{
    uint64_t value = 0u;
    uint64_t index = 0u;

    for (index = 0u; (index < p_span->size) && (index < MKV_UINT_MAX_BYTES); index++)
    {
        value = (value << MKV_BITS_PER_BYTE) | p_span->p_data[index];
    }

    return value;
}

static void mkv_sb_double(str_builder_t * p_builder, double value)
{
    bool negative = false;
    uint64_t scaled = 0u;

    if (0.0 > value)
    {
        negative = true;
        value = -value;
    }
    if (MKV_DOUBLE_PRINT_LIMIT < value)
    {
        sb_text(p_builder, L"(very large)");

        return;
    }
    scaled = (uint64_t)(int64_t)((value * 1000.0) + 0.5);
    if (true == negative)
    {
        sb_text(p_builder, L"-");
    }
    sb_u64(p_builder, scaled / MKV_DOUBLE_SCALE);
    sb_text(p_builder, L".");
    sb_u64_pad(p_builder, scaled % MKV_DOUBLE_SCALE, MKV_DOUBLE_DECIMALS);
}

static void mkv_sb_hex_preview(str_builder_t * p_builder, const byte_span_t * p_span)
{
    byte_span_t preview = { 0 };

    preview.p_data = p_span->p_data;
    preview.size = (MKV_BINARY_PREVIEW_MAX > p_span->size) ? p_span->size : MKV_BINARY_PREVIEW_MAX;
    if (0u == preview.size)
    {
        return;
    }
    sb_hex_bytes(p_builder, &preview, L' ');
    if (preview.size < p_span->size)
    {
        sb_text(p_builder, L" ...");
    }
}

static double mkv_float_from_span(const byte_span_t * p_span)
{
    double value = 0.0;

    if (MKV_FLOAT32_BYTES == p_span->size)
    {
        value = f32_from_bits(be_read_u32(p_span->p_data));
    }
    else if (MKV_FLOAT64_BYTES == p_span->size)
    {
        value = f64_from_bits(be_read_u64(p_span->p_data));
    }
    else
    {
        value = 0.0;
    }

    return value;
}

static const wchar_t * mkv_track_type_name(uint64_t track_type)
{
    const wchar_t * p_name = NULL;

    if (MKV_TRACK_TYPE_VIDEO == track_type)
    {
        p_name = L"video";
    }
    else if (MKV_TRACK_TYPE_AUDIO == track_type)
    {
        p_name = L"audio";
    }
    else if (MKV_TRACK_TYPE_COMPLEX == track_type)
    {
        p_name = L"complex";
    }
    else if (MKV_TRACK_TYPE_LOGO == track_type)
    {
        p_name = L"logo";
    }
    else if (MKV_TRACK_TYPE_SUBTITLE == track_type)
    {
        p_name = L"subtitles";
    }
    else if (MKV_TRACK_TYPE_BUTTONS == track_type)
    {
        p_name = L"buttons";
    }
    else if (MKV_TRACK_TYPE_CONTROL == track_type)
    {
        p_name = L"control";
    }
    else if (MKV_TRACK_TYPE_METADATA == track_type)
    {
        p_name = L"metadata";
    }
    else
    {
        p_name = NULL;
    }

    return p_name;
}

static void mkv_sb_value(mkv_ctx_t * p_ctx, const mkv_element_t * p_element, str_builder_t * p_builder)
{
    const ebml_info_t * p_info = NULL;
    byte_span_t value = { 0 };
    uint64_t number = 0u;
    double real = 0.0;

    p_info = mkv_lookup(p_element->id);
    if (NULL == p_info)
    {
        return;
    }
    if (false == mkv_read_value(p_ctx->p_file, p_element, &value))
    {
        return;
    }
    sb_text(p_builder, L"  value: ");
    switch (p_info->kind)
    {
        case EBML_KIND_UINT:
            number = mkv_uint_from_span(&value);
            sb_u64(p_builder, number);
            if (MKV_ID_TIMESTAMP_SCALE == p_element->id)
            {
                p_ctx->timestamp_scale = (0u == number) ? MKV_DEFAULT_TIMESTAMP_SCALE : number;
                sb_text(p_builder, L" ns/tick");
            }
            if ((MKV_ID_TRACK_TYPE == p_element->id) && (NULL != mkv_track_type_name(number)))
            {
                sb_text(p_builder, L" (");
                sb_text(p_builder, mkv_track_type_name(number));
                sb_text(p_builder, L")");
            }
            break;
        case EBML_KIND_FLOAT:
            real = mkv_float_from_span(&value);
            mkv_sb_double(p_builder, real);
            if (MKV_ID_DURATION == p_element->id)
            {
                sb_text(p_builder, L" ticks (");
                sb_duration(p_builder, (uint64_t)(int64_t)((real * (double)p_ctx->timestamp_scale) / (double)MKV_NS_PER_MS));
                sb_text(p_builder, L")");
            }
            break;
        case EBML_KIND_DATE:
            sb_filetime(p_builder, (MKV_DATE_BYTES == value.size) ? time_2001_ns_to_filetime((int64_t)mkv_uint_from_span(&value)) : 0u);
            break;
        case EBML_KIND_STRING:
        case EBML_KIND_UTF8:
            sb_text(p_builder, L"\"");
            sb_utf8_span(p_builder, &value);
            sb_text(p_builder, L"\"");
            break;
        default:
            sb_text(p_builder, L"(");
            sb_u64(p_builder, p_element->data_size);
            sb_text(p_builder, L" bytes) ");
            mkv_sb_hex_preview(p_builder, &value);
            break;
    }
    span_free(&value);
}

static doc_node_t * mkv_element_node(mkv_ctx_t * p_ctx, const mkv_element_t * p_element, doc_node_t * p_parent)
{
    str_builder_t builder = { 0 };
    const ebml_info_t * p_info = NULL;

    p_info = mkv_lookup(p_element->id);
    sb_text(&builder, L"[");
    if (NULL != p_info)
    {
        sb_text(&builder, p_info->p_name);
    }
    else
    {
        sb_text(&builder, L"Unknown ");
        sb_hex(&builder, p_element->id, PLATFORM_HEX_DIGITS_U32);
    }
    sb_text(&builder, L"]  size=");
    sb_u64(&builder, p_element->end - p_element->offset);
    sb_bytes_paren(&builder, p_element->end - p_element->offset, PLATFORM_BYTES_PER_MIB);
    sb_text(&builder, L"  offset=");
    sb_u64(&builder, p_element->offset);
    if (true == p_element->size_unknown)
    {
        sb_text(&builder, L"  (unknown size - runs to end)");
    }
    if ((NULL != p_info) && (EBML_KIND_MASTER != p_info->kind))
    {
        mkv_sb_value(p_ctx, p_element, &builder);
    }

    return doc_node_adopt(p_parent, sb_take(&builder));
}

static uint64_t mkv_cluster_skip_target(mkv_ctx_t * p_ctx, const mkv_element_t * p_element, const mkv_range_t * p_range)
{
    uint64_t best = 0u;
    uint64_t candidate = 0u;
    uint32_t index = 0u;
    mkv_top_t top = { 0 };
    mkv_range_t cursor = { 0 };
    mkv_element_t probe = { 0 };

    if (false == p_ctx->seek_list_checked)
    {
        p_ctx->seek_list_checked = true;
        if ((true == mkv_scan_top(p_ctx->p_file, &top)) && (true == top.seekhead_found))
        {
            mkv_collect_seek_list(p_ctx->p_file, &top, &p_ctx->seek_list);
        }
    }
    for (index = 0u; index < p_ctx->seek_list.count; index++)
    {
        if (MKV_ID_CLUSTER == p_ctx->seek_list.entries[index].element_id)
        {
            continue;
        }
        candidate = p_ctx->seek_list.entries[index].target_offset;
        if ((candidate > p_element->offset) && ((0u == best) || (candidate < best)))
        {
            best = candidate;
        }
    }
    if ((0u == best) || (best <= p_element->end) || (best >= p_range->end))
    {
        goto no_skip;
    }
    cursor.start = best;
    cursor.end = p_range->end;
    if (false == mkv_read_element(p_ctx->p_file, &cursor, &probe))
    {
        goto no_skip;
    }

    return best;

no_skip:

    return p_element->end;
}

static bool mkv_walk(mkv_ctx_t * p_ctx, const mkv_range_t * p_range, doc_node_t * p_parent)
{
    bool ok = true;
    uint64_t offset = 0u;
    uint64_t next_offset = 0u;
    mkv_range_t cursor = { 0 };
    mkv_range_t child = { 0 };
    mkv_element_t element = { 0 };
    doc_node_t * p_node = NULL;
    const ebml_info_t * p_info = NULL;

    offset = p_range->start;
    while ((offset + MKV_VOID_MIN_BYTES) <= p_range->end)
    {
        cursor.start = offset;
        cursor.end = p_range->end;
        if (false == mkv_read_element(p_ctx->p_file, &cursor, &element))
        {
            doc_node_add(p_parent, L"(invalid element - stopping at this level)");
            ok = false;
            goto cleanup;
        }
        if (MKV_ID_CLUSTER == element.id)
        {
            p_ctx->cluster_count++;
            if (1u == p_ctx->cluster_count)
            {
                p_node = mkv_element_node(p_ctx, &element, p_parent);
                doc_node_add(p_node, L"(cluster contents and subsequent clusters are summarized at the end)");
            }
            next_offset = mkv_cluster_skip_target(p_ctx, &element, p_range);
            if (next_offset > element.end)
            {
                p_ctx->clusters_skipped = true;
            }
            p_ctx->cluster_bytes += next_offset - element.offset;
            offset = next_offset;
            continue;
        }
        p_node = mkv_element_node(p_ctx, &element, p_parent);
        if (NULL == p_node)
        {
            ok = false;
            goto cleanup;
        }
        if (MKV_ID_CUES == element.id)
        {
            doc_node_add(p_node, L"(seek index - not expanded)");
            offset = element.end;
            continue;
        }
        p_info = mkv_lookup(element.id);
        if ((NULL != p_info) && (EBML_KIND_MASTER == p_info->kind))
        {
            child.start = element.data_offset;
            child.end = element.end;
            mkv_walk(p_ctx, &child, p_node);
        }
        offset = element.end;
    }

cleanup:

    return ok;
}

bool mkv_build_tree(file_t * p_file, doc_node_t * p_parent)
{
    bool ok = false;
    mkv_ctx_t ctx = { 0 };
    mkv_range_t range = { 0 };
    str_builder_t builder = { 0 };

    if ((NULL == p_file) || (NULL == p_parent))
    {
        goto cleanup;
    }
    ctx.p_file = p_file;
    ctx.timestamp_scale = MKV_DEFAULT_TIMESTAMP_SCALE;
    range.start = 0u;
    range.end = p_file->size;
    ok = mkv_walk(&ctx, &range, p_parent);
    if ((0u != ctx.cluster_count) && (true == ctx.clusters_skipped))
    {
        sb_text(&builder, L"Cluster data: ");
        sb_u64(&builder, ctx.cluster_bytes);
        sb_text(&builder, L" bytes");
        sb_bytes_paren(&builder, ctx.cluster_bytes, PLATFORM_BYTES_PER_KIB);
        sb_text(&builder, L" of stream data (clusters not individually enumerated - skipped ahead via the SeekHead index)");
        doc_node_adopt(p_parent, sb_take(&builder));
    }
    else if (0u != ctx.cluster_count)
    {
        sb_text(&builder, L"Clusters: ");
        sb_u64(&builder, ctx.cluster_count);
        sb_text(&builder, L" totaling ");
        sb_u64(&builder, ctx.cluster_bytes);
        sb_text(&builder, L" bytes");
        sb_bytes_paren(&builder, ctx.cluster_bytes, PLATFORM_BYTES_PER_KIB);
        sb_text(&builder, L" (stream data)");
        doc_node_adopt(p_parent, sb_take(&builder));
    }

cleanup:

    return ok;
}

static bool mkv_find_child(file_t * p_file, const mkv_range_t * p_range, mkv_find_t * p_find)
{
    bool ok = false;
    uint64_t offset = 0u;
    mkv_range_t cursor = { 0 };
    mkv_element_t element = { 0 };

    p_find->found = false;
    offset = p_range->start;
    while ((offset + MKV_VOID_MIN_BYTES) <= p_range->end)
    {
        cursor.start = offset;
        cursor.end = p_range->end;
        if (false == mkv_read_element(p_file, &cursor, &element))
        {
            goto cleanup;
        }
        if (p_find->id == element.id)
        {
            p_find->element = element;
            p_find->found = true;
            break;
        }
        offset = element.end;
    }
    ok = true;

cleanup:

    return ok;
}

static uint32_t mkv_size_length_min(uint64_t value)
{
    uint32_t length = 1u;

    while ((MKV_SIZE_MAX_BYTES > length) && (value > ((1ull << (MKV_VINT_DATA_BITS * length)) - MKV_VINT_RESERVED)))
    {
        length++;
    }

    return length;
}

static void mkv_encode_size(uint8_t * p_bytes, uint64_t value, uint32_t length)
{
    uint32_t index = 0u;

    for (index = 0u; index < length; index++)
    {
        p_bytes[length - 1u - index] = (uint8_t)(value & BYTE_MASK);
        value >>= MKV_BITS_PER_BYTE;
    }
    p_bytes[0] |= (uint8_t)(MKV_MARKER_TOP_BIT >> (length - 1u));
}

static bool mkv_write_void(file_t * p_file, uint64_t offset, uint64_t total_size)
{
    bool ok = false;
    byte_span_t bytes = { 0 };
    uint32_t size_length = 0u;
    uint64_t data_size = 0u;

    if (MKV_VOID_MIN_BYTES > total_size)
    {
        goto cleanup;
    }
    size_length = 1u;
    while (MKV_SIZE_MAX_BYTES >= size_length)
    {
        data_size = total_size - 1u - size_length;
        if (data_size <= ((1ull << (MKV_VINT_DATA_BITS * size_length)) - MKV_VINT_RESERVED))
        {
            break;
        }
        size_length++;
    }
    if (MKV_SIZE_MAX_BYTES < size_length)
    {
        goto cleanup;
    }
    if (false == span_alloc(&bytes, total_size))
    {
        goto cleanup;
    }
    bytes.p_data[0] = (uint8_t)MKV_ID_VOID;
    mkv_encode_size(&bytes.p_data[1], data_size, size_length);
    ok = file_write_at(p_file, offset, &bytes);

cleanup:
    span_free(&bytes);

    return ok;
}

static bool mkv_write_title_into(file_t * p_file, const mkv_slot_t * p_slot, const byte_span_t * p_utf8)
{
    bool ok = false;
    byte_buffer_t bytes = { 0 };
    byte_span_t out_span = { 0 };
    uint32_t id_length = 0u;
    uint32_t size_length = 0u;
    uint32_t chosen_length = 0u;
    uint64_t body_size = 0u;
    uint64_t leftover = 0u;

    id_length = mkv_id_length(MKV_ID_TITLE);
    size_length = mkv_size_length_min(p_utf8->size);
    chosen_length = 0u;
    for (; size_length <= MKV_SIZE_MAX_BYTES; size_length++)
    {
        body_size = id_length + size_length + p_utf8->size;
        if (body_size == p_slot->available)
        {
            chosen_length = size_length;
            leftover = 0u;
            break;
        }
    }
    if (0u == chosen_length)
    {
        size_length = mkv_size_length_min(p_utf8->size);
        body_size = id_length + size_length + p_utf8->size;
        if (p_slot->available >= (body_size + MKV_VOID_MIN_BYTES))
        {
            chosen_length = size_length;
            leftover = p_slot->available - body_size;
        }
    }
    if (0u == chosen_length)
    {
        goto cleanup;
    }
    if (false == buf_init(&bytes, 0u))
    {
        goto cleanup;
    }
    if ((false == mkv_append_id(&bytes, MKV_ID_TITLE)) || (false == mkv_append_size(&bytes, p_utf8->size, chosen_length)) || (false == buf_append(&bytes, p_utf8->p_data, p_utf8->size)))
    {
        goto cleanup;
    }
    out_span.p_data = bytes.p_data;
    out_span.size = bytes.size;
    if (false == file_write_at(p_file, p_slot->offset, &out_span))
    {
        goto cleanup;
    }
    if (0u != leftover)
    {
        if (false == mkv_write_void(p_file, p_slot->offset + bytes.size, leftover))
        {
            goto cleanup;
        }
    }
    ok = true;

cleanup:
    buf_free(&bytes);

    return ok;
}

static bool mkv_create_title_in_void(file_t * p_file, const mkv_range_t * p_info_range, const byte_span_t * p_utf8)
{
    bool ok = false;
    uint64_t offset = 0u;
    mkv_range_t cursor = { 0 };
    mkv_element_t element = { 0 };
    mkv_slot_t slot = { 0 };

    offset = p_info_range->start;
    while ((offset + MKV_VOID_MIN_BYTES) <= p_info_range->end)
    {
        cursor.start = offset;
        cursor.end = p_info_range->end;
        if (false == mkv_read_element(p_file, &cursor, &element))
        {
            goto cleanup;
        }
        if (MKV_ID_VOID == element.id)
        {
            slot.offset = element.offset;
            slot.available = element.end - element.offset;
            if (true == mkv_write_title_into(p_file, &slot, p_utf8))
            {
                ok = true;
                goto cleanup;
            }
        }
        offset = element.end;
    }

cleanup:

    return ok;
}

static bool mkv_collect_seek_list(file_t * p_file, const mkv_top_t * p_top, mkv_seek_list_t * p_list)
{
    bool ok = false;
    uint64_t offset = 0u;
    mkv_range_t cursor = { 0 };
    mkv_range_t seek_range = { 0 };
    mkv_element_t seek = { 0 };
    mkv_find_t find_id = { 0 };
    mkv_find_t find_position = { 0 };
    byte_span_t id_value = { 0 };
    byte_span_t position_value = { 0 };
    mkv_seek_entry_t * p_entry = NULL;

    mem_zero(p_list, sizeof(*p_list));
    offset = p_top->seekhead.data_offset;
    while (((offset + MKV_VOID_MIN_BYTES) <= p_top->seekhead.end) && (MKV_SEEK_ENTRY_MAX > p_list->count))
    {
        cursor.start = offset;
        cursor.end = p_top->seekhead.end;
        if (false == mkv_read_element(p_file, &cursor, &seek))
        {
            goto cleanup;
        }
        if (MKV_ID_SEEK != seek.id)
        {
            offset = seek.end;
            continue;
        }
        seek_range.start = seek.data_offset;
        seek_range.end = seek.end;
        find_id.id = MKV_ID_SEEKID;
        find_position.id = MKV_ID_SEEKPOSITION;
        if (false == mkv_find_child(p_file, &seek_range, &find_id))
        {
            goto cleanup;
        }
        if (false == mkv_find_child(p_file, &seek_range, &find_position))
        {
            goto cleanup;
        }
        if ((true == find_id.found) && (true == find_position.found))
        {
            if (false == mkv_read_value(p_file, &find_id.element, &id_value))
            {
                goto cleanup;
            }
            if (false == mkv_read_value(p_file, &find_position.element, &position_value))
            {
                goto cleanup;
            }
            p_entry = &p_list->entries[p_list->count];
            p_entry->element_id = (uint32_t)mkv_uint_from_span(&id_value);
            p_entry->target_offset = p_top->segment.data_offset + mkv_uint_from_span(&position_value);
            p_entry->position_field_offset = find_position.element.data_offset;
            p_entry->position_field_size = find_position.element.data_size;
            p_list->count++;
            span_free(&id_value);
            span_free(&position_value);
        }
        offset = seek.end;
    }
    ok = true;

cleanup:
    span_free(&id_value);
    span_free(&position_value);

    return ok;
}

static bool mkv_find_via_seeks(file_t * p_file, const mkv_top_t * p_top, mkv_find_t * p_find)
{
    bool ok = false;
    mkv_seek_list_t * p_list = NULL;
    mkv_range_t cursor = { 0 };
    mkv_element_t element = { 0 };
    uint32_t index = 0u;

    p_find->found = false;
    p_list = (mkv_seek_list_t *)mem_alloc(sizeof(mkv_seek_list_t));
    if (NULL == p_list)
    {
        goto cleanup;
    }
    if (false == mkv_collect_seek_list(p_file, p_top, p_list))
    {
        goto cleanup;
    }
    for (index = 0u; index < p_list->count; index++)
    {
        if (p_find->id != p_list->entries[index].element_id)
        {
            continue;
        }
        cursor.start = p_list->entries[index].target_offset;
        cursor.end = p_top->segment.end;
        if (cursor.start >= cursor.end)
        {
            continue;
        }
        if (false == mkv_read_element(p_file, &cursor, &element))
        {
            continue;
        }
        if (p_find->id == element.id)
        {
            p_find->element = element;
            p_find->found = true;
            break;
        }
    }
    ok = true;

cleanup:
    mem_free(p_list);

    return ok;
}

static void mkv_scan_note_element(mkv_top_t * p_top, const mkv_element_t * p_element)
{
    if ((MKV_ID_SEEKHEAD == p_element->id) && (false == p_top->seekhead_found))
    {
        p_top->seekhead = *p_element;
        p_top->seekhead_found = true;
    }
    if ((MKV_ID_INFO == p_element->id) && (false == p_top->info_found))
    {
        p_top->info = *p_element;
        p_top->info_found = true;
    }
    if ((MKV_ID_TAGS == p_element->id) && (false == p_top->tags_found))
    {
        p_top->tags = *p_element;
        p_top->tags_found = true;
    }
    if ((MKV_ID_CLUSTER == p_element->id) && (false == p_top->cluster_seen))
    {
        p_top->first_cluster_offset = p_element->offset;
        p_top->cluster_seen = true;
    }
}

static void mkv_scan_past_clusters(file_t * p_file, mkv_top_t * p_top, uint64_t start)
{
    mkv_range_t cursor = { 0 };
    mkv_element_t element = { 0 };
    uint64_t offset = 0u;
    uint64_t element_count = 0u;

    offset = start;
    while (((offset + MKV_VOID_MIN_BYTES) <= p_top->segment.end) && (MKV_TOP_SCAN_ELEMENT_MAX > element_count))
    {
        cursor.start = offset;
        cursor.end = p_top->segment.end;
        if (false == mkv_read_element(p_file, &cursor, &element))
        {
            break;
        }
        if (true == element.size_unknown)
        {
            break;
        }
        mkv_scan_note_element(p_top, &element);
        if (true == p_top->tags_found)
        {
            break;
        }
        offset = element.end;
        element_count++;
    }
}

static bool mkv_scan_top(file_t * p_file, mkv_top_t * p_top)
{
    bool ok = false;
    mkv_range_t top_range = { 0 };
    mkv_range_t cursor = { 0 };
    mkv_find_t find = { 0 };
    mkv_element_t element = { 0 };
    uint64_t offset = 0u;

    mem_zero(p_top, sizeof(*p_top));
    top_range.start = 0u;
    top_range.end = p_file->size;
    find.id = MKV_ID_SEGMENT;
    if (false == mkv_find_child(p_file, &top_range, &find))
    {
        goto cleanup;
    }
    if (false == find.found)
    {
        goto cleanup;
    }
    p_top->segment = find.element;
    offset = p_top->segment.data_offset;
    while ((offset + MKV_VOID_MIN_BYTES) <= p_top->segment.end)
    {
        cursor.start = offset;
        cursor.end = p_top->segment.end;
        if (false == mkv_read_element(p_file, &cursor, &element))
        {
            break;
        }
        mkv_scan_note_element(p_top, &element);
        if (MKV_ID_CLUSTER == element.id)
        {
            break;
        }
        offset = element.end;
    }
    if ((false == p_top->info_found) && (true == p_top->seekhead_found))
    {
        find.id = MKV_ID_INFO;
        if ((true == mkv_find_via_seeks(p_file, p_top, &find)) && (true == find.found))
        {
            p_top->info = find.element;
            p_top->info_found = true;
        }
    }
    if ((false == p_top->tags_found) && (true == p_top->seekhead_found))
    {
        find.id = MKV_ID_TAGS;
        if ((true == mkv_find_via_seeks(p_file, p_top, &find)) && (true == find.found))
        {
            p_top->tags = find.element;
            p_top->tags_found = true;
        }
    }
    if ((false == p_top->tags_found) && (true == p_top->cluster_seen))
    {
        mkv_scan_past_clusters(p_file, p_top, p_top->first_cluster_offset);
    }
    ok = true;

cleanup:

    return ok;
}

static bool mkv_locate_info(file_t * p_file, mkv_range_t * p_info_range)
{
    bool ok = false;
    mkv_top_t top = { 0 };

    if (false == mkv_scan_top(p_file, &top))
    {
        goto cleanup;
    }
    if (false == top.info_found)
    {
        goto cleanup;
    }
    p_info_range->start = top.info.data_offset;
    p_info_range->end = top.info.end;
    ok = true;

cleanup:

    return ok;
}

static bool mkv_apply_title_edit(file_t * p_file, const mkv_range_t * p_info_range, const edit_item_t * p_item)
{
    bool ok = false;
    mkv_find_t find = { 0 };
    mkv_slot_t slot = { 0 };
    byte_span_t utf8_value = { 0 };

    find.id = MKV_ID_TITLE;
    if (false == mkv_find_child(p_file, p_info_range, &find))
    {
        con_write_line(L"Error: could not parse the SegmentInfo element.");
        goto cleanup;
    }
    if (true == p_item->remove)
    {
        if (false == find.found)
        {
            ok = true;
            goto cleanup;
        }
        ok = mkv_write_void(p_file, find.element.offset, find.element.end - find.element.offset);
        goto cleanup;
    }
    if (false == wide_to_utf8(p_item->p_value, &utf8_value))
    {
        goto cleanup;
    }
    if (true == find.found)
    {
        slot.offset = find.element.offset;
        slot.available = find.element.end - find.element.offset;
        ok = mkv_write_title_into(p_file, &slot, &utf8_value);
        if (false == ok)
        {
            ok = mkv_create_title_in_void(p_file, p_info_range, &utf8_value);
            if (true == ok)
            {
                ok = mkv_write_void(p_file, slot.offset, slot.available);
            }
        }
        goto cleanup;
    }
    ok = mkv_create_title_in_void(p_file, p_info_range, &utf8_value);

cleanup:
    span_free(&utf8_value);

    return ok;
}

static void mkv_void_crc(file_t * p_file, const mkv_range_t * p_info_range)
{
    mkv_find_t find = { 0 };

    find.id = MKV_ID_CRC32;
    if (false == mkv_find_child(p_file, p_info_range, &find))
    {
        return;
    }
    if (true == find.found)
    {
        mkv_write_void(p_file, find.element.offset, find.element.end - find.element.offset);
    }
}

static void mkv_encode_uint_padded(uint8_t * p_bytes, uint64_t value, uint32_t length)
{
    uint32_t index = 0u;

    for (index = 0u; index < length; index++)
    {
        p_bytes[length - 1u - index] = (uint8_t)(value & BYTE_MASK);
        value >>= MKV_BITS_PER_BYTE;
    }
}

static uint32_t mkv_id_length(uint32_t id)
{
    uint32_t id_length = 1u;

    while ((MKV_ID_MAX_BYTES > id_length) && (0u != (id >> (MKV_BITS_PER_BYTE * id_length))))
    {
        id_length++;
    }

    return id_length;
}

static bool mkv_append_id(byte_buffer_t * p_out, uint32_t id)
{
    bool ok = false;
    uint8_t * p_bytes = NULL;
    uint32_t id_length = 0u;
    uint32_t index = 0u;

    p_bytes = (uint8_t *)mem_alloc(MKV_ID_MAX_BYTES);
    if (NULL == p_bytes)
    {
        goto cleanup;
    }
    id_length = mkv_id_length(id);
    for (index = 0u; index < id_length; index++)
    {
        p_bytes[index] = (uint8_t)((id >> (MKV_BITS_PER_BYTE * (id_length - 1u - index))) & BYTE_MASK);
    }
    ok = buf_append(p_out, p_bytes, id_length);

cleanup:
    mem_free(p_bytes);

    return ok;
}

static bool mkv_append_size(byte_buffer_t * p_out, uint64_t value, uint32_t length)
{
    bool ok = false;
    uint8_t * p_bytes = NULL;

    p_bytes = (uint8_t *)mem_alloc(MKV_SIZE_MAX_BYTES);
    if (NULL == p_bytes)
    {
        goto cleanup;
    }
    mkv_encode_size(p_bytes, value, length);
    ok = buf_append(p_out, p_bytes, length);

cleanup:
    mem_free(p_bytes);

    return ok;
}

static bool mkv_append_element(byte_buffer_t * p_out, uint32_t id, const byte_span_t * p_payload)
{
    bool ok = false;

    ok = mkv_append_id(p_out, id);
    ok = ok && mkv_append_size(p_out, p_payload->size, mkv_size_length_min(p_payload->size));
    ok = ok && buf_append(p_out, p_payload->p_data, p_payload->size);

    return ok;
}

static bool mkv_append_uint_element(byte_buffer_t * p_out, uint32_t id, uint64_t value)
{
    bool ok = false;
    byte_span_t payload = { 0 };
    uint32_t length = 1u;

    while ((MKV_SIZE_MAX_BYTES > length) && (0u != (value >> (MKV_BITS_PER_BYTE * length))))
    {
        length++;
    }
    if (false == span_alloc(&payload, length))
    {
        goto cleanup;
    }
    mkv_encode_uint_padded(payload.p_data, value, length);
    ok = mkv_append_element(p_out, id, &payload);

cleanup:
    span_free(&payload);

    return ok;
}

static bool mkv_build_new_info(const byte_span_t * p_old_payload, const byte_span_t * p_utf8, byte_buffer_t * p_out)
{
    bool ok = false;
    uint64_t offset = 0u;
    uint64_t child_total = 0u;
    vint_t child_id = { 0 };
    vint_t child_size = { 0 };
    byte_buffer_t payload = { 0 };
    byte_span_t payload_span = { 0 };

    if (false == buf_init(&payload, p_old_payload->size + p_utf8->size + MKV_INFO_ID_BYTES + MKV_SIZE_MAX_BYTES))
    {
        goto cleanup;
    }
    while ((offset + MKV_VOID_MIN_BYTES) <= p_old_payload->size)
    {
        mkv_parse_id(&p_old_payload->p_data[offset], p_old_payload->size - offset, &child_id);
        if (false == child_id.valid)
        {
            goto cleanup;
        }
        mkv_parse_size(&p_old_payload->p_data[offset + child_id.length], p_old_payload->size - offset - child_id.length, &child_size);
        if ((false == child_size.valid) || (true == child_size.unknown))
        {
            goto cleanup;
        }
        child_total = child_id.length + child_size.length + child_size.value;
        if ((offset + child_total) > p_old_payload->size)
        {
            goto cleanup;
        }
        if ((MKV_ID_TITLE != child_id.value) && (MKV_ID_CRC32 != child_id.value))
        {
            if (false == buf_append(&payload, &p_old_payload->p_data[offset], child_total))
            {
                goto cleanup;
            }
        }
        offset += child_total;
    }
    if (offset != p_old_payload->size)
    {
        goto cleanup;
    }
    if (false == mkv_append_element(&payload, MKV_ID_TITLE, p_utf8))
    {
        goto cleanup;
    }
    payload_span.p_data = payload.p_data;
    payload_span.size = payload.size;
    ok = mkv_append_element(p_out, MKV_ID_INFO, &payload_span);

cleanup:
    buf_free(&payload);

    return ok;
}

static bool mkv_seek_positions_fit(const mkv_seek_list_t * p_list, const mkv_reloc_t * p_reloc)
{
    bool fits = false;
    bool entry_seen = false;
    uint32_t index = 0u;
    uint64_t field_size = 0u;

    for (index = 0u; index < p_list->count; index++)
    {
        if (p_reloc->target_id != p_list->entries[index].element_id)
        {
            continue;
        }
        entry_seen = true;
        field_size = p_list->entries[index].position_field_size;
        if (MKV_SIZE_MAX_BYTES <= field_size)
        {
            continue;
        }
        if (p_reloc->new_position >= (1ull << (MKV_BITS_PER_BYTE * field_size)))
        {
            goto cleanup;
        }
    }
    fits = entry_seen;

cleanup:

    return fits;
}

static bool mkv_patch_seek_positions(file_t * p_file, const mkv_seek_list_t * p_list, const mkv_reloc_t * p_reloc)
{
    bool ok = true;
    uint32_t index = 0u;
    byte_span_t field = { 0 };

    for (index = 0u; index < p_list->count; index++)
    {
        if (p_reloc->target_id != p_list->entries[index].element_id)
        {
            continue;
        }
        if (false == span_alloc(&field, p_list->entries[index].position_field_size))
        {
            ok = false;
            goto cleanup;
        }
        mkv_encode_uint_padded(field.p_data, p_reloc->new_position, (uint32_t)field.size);
        if (false == file_write_at(p_file, p_list->entries[index].position_field_offset, &field))
        {
            ok = false;
            goto cleanup;
        }
        span_free(&field);
    }

cleanup:
    span_free(&field);

    return ok;
}

typedef struct
{
    uint64_t offset;
    uint64_t total;
    uint64_t data_offset;
    uint64_t data_size;
    uint64_t id;
    bool valid;
} mem_child_t;

typedef struct
{
    const byte_span_t * p_payload;
    const mkv_reloc_t * p_reloc;
    byte_buffer_t * p_out;
    bool entry_written;
} seek_rebuild_t;

static bool mkv_mem_child(const byte_span_t * p_span, uint64_t offset, mem_child_t * p_child)
{
    bool ok = false;
    vint_t child_id = { 0 };
    vint_t child_size = { 0 };

    p_child->valid = false;
    if ((offset + MKV_VOID_MIN_BYTES) > p_span->size)
    {
        goto cleanup;
    }
    mkv_parse_id(&p_span->p_data[offset], p_span->size - offset, &child_id);
    if (false == child_id.valid)
    {
        goto cleanup;
    }
    mkv_parse_size(&p_span->p_data[offset + child_id.length], p_span->size - offset - child_id.length, &child_size);
    if ((false == child_size.valid) || (true == child_size.unknown))
    {
        goto cleanup;
    }
    p_child->offset = offset;
    p_child->id = child_id.value;
    p_child->data_offset = offset + child_id.length + child_size.length;
    p_child->data_size = child_size.value;
    p_child->total = child_id.length + child_size.length + child_size.value;
    if ((offset + p_child->total) > p_span->size)
    {
        goto cleanup;
    }
    p_child->valid = true;
    ok = true;

cleanup:

    return ok;
}

static bool mkv_seek_child_targets(const byte_span_t * p_payload, const mem_child_t * p_seek, uint32_t target_id)
{
    bool targets = false;
    byte_span_t seek_body = { 0 };
    mem_child_t child = { 0 };
    uint64_t offset = 0u;

    seek_body.p_data = &p_payload->p_data[p_seek->data_offset];
    seek_body.size = p_seek->data_size;
    while (true == mkv_mem_child(&seek_body, offset, &child))
    {
        if ((MKV_ID_SEEKID == child.id) && (MKV_INFO_ID_BYTES == child.data_size))
        {
            targets = (target_id == be_read_u32(&seek_body.p_data[child.data_offset]));
            goto cleanup;
        }
        offset += child.total;
    }

cleanup:

    return targets;
}

static bool mkv_emit_seek(seek_rebuild_t * p_rebuild)
{
    bool ok = false;
    byte_buffer_t body = { 0 };
    byte_span_t id_bytes = { 0 };
    byte_span_t position_bytes = { 0 };
    byte_span_t body_span = { 0 };

    if ((false == buf_init(&body, 0u)) || (false == span_alloc(&id_bytes, MKV_INFO_ID_BYTES)) || (false == span_alloc(&position_bytes, MKV_POSITION_FIELD_BYTES)))
    {
        goto cleanup;
    }
    be_write_u32(id_bytes.p_data, p_rebuild->p_reloc->target_id);
    mkv_encode_uint_padded(position_bytes.p_data, p_rebuild->p_reloc->new_position, MKV_POSITION_FIELD_BYTES);
    if ((false == mkv_append_element(&body, MKV_ID_SEEKID, &id_bytes)) || (false == mkv_append_element(&body, MKV_ID_SEEKPOSITION, &position_bytes)))
    {
        goto cleanup;
    }
    body_span.p_data = body.p_data;
    body_span.size = body.size;
    ok = mkv_append_element(p_rebuild->p_out, MKV_ID_SEEK, &body_span);
    p_rebuild->entry_written = ok;

cleanup:
    buf_free(&body);
    span_free(&id_bytes);
    span_free(&position_bytes);

    return ok;
}

static bool mkv_build_seek_payload(seek_rebuild_t * p_rebuild)
{
    bool ok = false;
    mem_child_t child = { 0 };
    uint64_t offset = 0u;
    bool copy_child = false;

    while (offset < p_rebuild->p_payload->size)
    {
        if (false == mkv_mem_child(p_rebuild->p_payload, offset, &child))
        {
            goto cleanup;
        }
        copy_child = ((MKV_ID_VOID != child.id) && (MKV_ID_CRC32 != child.id));
        if ((true == copy_child) && (MKV_ID_SEEK == child.id) && (true == mkv_seek_child_targets(p_rebuild->p_payload, &child, p_rebuild->p_reloc->target_id)))
        {
            if (false == mkv_emit_seek(p_rebuild))
            {
                goto cleanup;
            }
            copy_child = false;
        }
        if (true == copy_child)
        {
            if (false == buf_append(p_rebuild->p_out, &p_rebuild->p_payload->p_data[child.offset], child.total))
            {
                goto cleanup;
            }
        }
        offset += child.total;
    }
    if (false == p_rebuild->entry_written)
    {
        if (false == mkv_emit_seek(p_rebuild))
        {
            goto cleanup;
        }
    }
    ok = true;

cleanup:

    return ok;
}

static bool mkv_fit_in_span(uint64_t available, uint64_t body_size, uint64_t * p_leftover)
{
    bool fits = false;

    *p_leftover = 0u;
    if (body_size == available)
    {
        fits = true;
        goto cleanup;
    }
    if (available >= (body_size + MKV_VOID_MIN_BYTES))
    {
        *p_leftover = available - body_size;
        fits = true;
    }

cleanup:

    return fits;
}

static uint64_t mkv_span_with_trailing_void(file_t * p_file, const mkv_top_t * p_top, const mkv_element_t * p_element)
{
    uint64_t available = 0u;
    mkv_range_t cursor = { 0 };
    mkv_element_t trailing = { 0 };

    available = p_element->end - p_element->offset;
    cursor.start = p_element->end;
    cursor.end = p_top->segment.end;
    while ((cursor.start + MKV_VOID_MIN_BYTES) <= cursor.end)
    {
        if (false == mkv_read_element(p_file, &cursor, &trailing))
        {
            break;
        }
        if (MKV_ID_VOID != trailing.id)
        {
            break;
        }
        available += trailing.end - trailing.offset;
        cursor.start = trailing.end;
    }

    return available;
}

static bool mkv_rebuild_seekhead(file_t * p_file, const mkv_top_t * p_top, const mkv_reloc_t * p_reloc)
{
    bool ok = false;
    byte_span_t old_payload = { 0 };
    byte_buffer_t new_payload = { 0 };
    byte_buffer_t full_bytes = { 0 };
    byte_span_t out_span = { 0 };
    byte_span_t payload_span = { 0 };
    seek_rebuild_t rebuild = { 0 };
    uint64_t available = 0u;
    uint64_t leftover = 0u;

    if (MKV_SEEKHEAD_LOAD_MAX < p_top->seekhead.data_size)
    {
        goto cleanup;
    }
    if (false == span_alloc(&old_payload, p_top->seekhead.data_size))
    {
        goto cleanup;
    }
    if (false == file_read_at(p_file, p_top->seekhead.data_offset, &old_payload))
    {
        goto cleanup;
    }
    if (false == buf_init(&new_payload, 0u))
    {
        goto cleanup;
    }
    rebuild.p_payload = &old_payload;
    rebuild.p_reloc = p_reloc;
    rebuild.p_out = &new_payload;
    if (false == mkv_build_seek_payload(&rebuild))
    {
        goto cleanup;
    }
    if (false == buf_init(&full_bytes, 0u))
    {
        goto cleanup;
    }
    payload_span.p_data = new_payload.p_data;
    payload_span.size = new_payload.size;
    if (false == mkv_append_element(&full_bytes, MKV_ID_SEEKHEAD, &payload_span))
    {
        goto cleanup;
    }
    available = mkv_span_with_trailing_void(p_file, p_top, &p_top->seekhead);
    if (false == mkv_fit_in_span(available, full_bytes.size, &leftover))
    {
        goto cleanup;
    }
    out_span.p_data = full_bytes.p_data;
    out_span.size = full_bytes.size;
    if (false == file_write_at(p_file, p_top->seekhead.offset, &out_span))
    {
        goto cleanup;
    }
    if (0u != leftover)
    {
        if (false == mkv_write_void(p_file, p_top->seekhead.offset + full_bytes.size, leftover))
        {
            goto cleanup;
        }
    }
    ok = true;

cleanup:
    span_free(&old_payload);
    buf_free(&new_payload);
    buf_free(&full_bytes);

    return ok;
}

static bool mkv_relocate_check(file_t * p_file, const mkv_top_t * p_top)
{
    bool ok = false;

    if (false == p_top->seekhead_found)
    {
        con_write_line(L"Error: the file has no SeekHead index, so the edited element cannot be relocated to the end of the file. Remux the file (for example with mkvmerge).");
        goto cleanup;
    }
    if ((false == p_top->segment.size_unknown) && (p_top->segment.end != p_file->size))
    {
        con_write_line(L"Error: data exists after the Segment element; refusing to relocate elements.");
        goto cleanup;
    }
    ok = true;

cleanup:

    return ok;
}

typedef struct
{
    file_t * p_file;
    const mkv_top_t * p_top;
    const mkv_element_t * p_old;
    const byte_buffer_t * p_new_bytes;
    uint32_t target_id;
} mkv_relocation_t;

static bool mkv_update_segment_size(const mkv_relocation_t * p_relocation, uint64_t appended)
{
    bool ok = false;
    byte_span_t size_field = { 0 };
    uint32_t segment_size_length = 0u;
    uint64_t new_segment_size = 0u;
    const mkv_element_t * p_segment = NULL;

    p_segment = &p_relocation->p_top->segment;
    if (true == p_segment->size_unknown)
    {
        ok = true;
        goto cleanup;
    }
    segment_size_length = (uint32_t)(p_segment->data_offset - p_segment->offset - MKV_SEGMENT_ID_BYTES);
    new_segment_size = p_segment->data_size + appended;
    if ((MKV_SIZE_MAX_BYTES < segment_size_length) || (new_segment_size > ((1ull << (MKV_VINT_DATA_BITS * segment_size_length)) - MKV_VINT_RESERVED)))
    {
        con_write_line(L"Error: the Segment size field cannot hold the grown size.");
        goto cleanup;
    }
    if (false == span_alloc(&size_field, segment_size_length))
    {
        goto cleanup;
    }
    mkv_encode_size(size_field.p_data, new_segment_size, segment_size_length);
    if (false == file_write_at(p_relocation->p_file, p_segment->offset + MKV_SEGMENT_ID_BYTES, &size_field))
    {
        con_write_line(L"Error: could not update the Segment size field.");
        goto cleanup;
    }
    ok = true;

cleanup:
    span_free(&size_field);

    return ok;
}

static bool mkv_relocate_element(const mkv_relocation_t * p_relocation)
{
    bool ok = false;
    mkv_seek_list_t * p_list = NULL;
    mkv_reloc_t reloc = { 0 };
    byte_span_t out_span = { 0 };
    bool patch_in_place = false;

    if (false == mkv_relocate_check(p_relocation->p_file, p_relocation->p_top))
    {
        goto cleanup;
    }
    p_list = (mkv_seek_list_t *)mem_alloc(sizeof(mkv_seek_list_t));
    if (NULL == p_list)
    {
        goto cleanup;
    }
    if (false == mkv_collect_seek_list(p_relocation->p_file, p_relocation->p_top, p_list))
    {
        con_write_line(L"Error: could not parse the SeekHead index.");
        goto cleanup;
    }
    reloc.target_id = p_relocation->target_id;
    reloc.new_position = p_relocation->p_file->size - p_relocation->p_top->segment.data_offset;
    patch_in_place = mkv_seek_positions_fit(p_list, &reloc);
    out_span.p_data = p_relocation->p_new_bytes->p_data;
    out_span.size = p_relocation->p_new_bytes->size;
    if (false == file_append(p_relocation->p_file, &out_span))
    {
        con_write_line(L"Error: could not append the relocated element.");
        goto cleanup;
    }
    if (false == mkv_update_segment_size(p_relocation, out_span.size))
    {
        goto cleanup;
    }
    if (true == patch_in_place)
    {
        if (false == mkv_patch_seek_positions(p_relocation->p_file, p_list, &reloc))
        {
            con_write_line(L"Error: could not update the SeekHead position entry.");
            goto cleanup;
        }
    }
    else
    {
        if (false == mkv_rebuild_seekhead(p_relocation->p_file, p_relocation->p_top, &reloc))
        {
            con_write_line(L"Error: the SeekHead index cannot be enlarged to reference the relocated element (no reusable Void space next to it). Remux the file (for example with mkvmerge).");
            goto cleanup;
        }
    }
    if (NULL != p_relocation->p_old)
    {
        if (false == mkv_write_void(p_relocation->p_file, p_relocation->p_old->offset, p_relocation->p_old->end - p_relocation->p_old->offset))
        {
            con_write_line(L"Error: could not void the old element.");
            goto cleanup;
        }
    }
    ok = true;

cleanup:
    mem_free(p_list);

    return ok;
}

static bool mkv_relocate_info(file_t * p_file, const edit_item_t * p_item)
{
    bool ok = false;
    mkv_top_t top = { 0 };
    byte_span_t old_payload = { 0 };
    byte_span_t utf8_value = { 0 };
    byte_buffer_t new_info = { 0 };
    mkv_relocation_t relocation = { 0 };

    if (false == mkv_scan_top(p_file, &top))
    {
        con_write_line(L"Error: could not parse the top-level EBML structure.");
        goto cleanup;
    }
    if (false == top.info_found)
    {
        con_write_line(L"Error: could not locate the SegmentInfo element.");
        goto cleanup;
    }
    if (MKV_INFO_LOAD_MAX < top.info.data_size)
    {
        con_write_line(L"Error: the SegmentInfo element is unreasonably large; refusing to edit.");
        goto cleanup;
    }
    if (false == span_alloc(&old_payload, top.info.data_size))
    {
        goto cleanup;
    }
    if (false == file_read_at(p_file, top.info.data_offset, &old_payload))
    {
        goto cleanup;
    }
    if (false == wide_to_utf8(p_item->p_value, &utf8_value))
    {
        goto cleanup;
    }
    if (false == buf_init(&new_info, 0u))
    {
        goto cleanup;
    }
    if (false == mkv_build_new_info(&old_payload, &utf8_value, &new_info))
    {
        con_write_line(L"Error: could not rebuild the SegmentInfo element (the existing one may be corrupt).");
        goto cleanup;
    }
    relocation.p_file = p_file;
    relocation.p_top = &top;
    relocation.p_old = &top.info;
    relocation.p_new_bytes = &new_info;
    relocation.target_id = MKV_ID_INFO;
    ok = mkv_relocate_element(&relocation);

cleanup:
    span_free(&old_payload);
    span_free(&utf8_value);
    buf_free(&new_info);

    return ok;
}

static bool mkv_tag_is_global(const byte_span_t * p_tag_body)
{
    bool global = true;
    mem_child_t child = { 0 };
    mem_child_t target_child = { 0 };
    byte_span_t targets_body = { 0 };
    byte_span_t value = { 0 };
    uint64_t offset = 0u;
    uint64_t target_offset = 0u;

    while (true == mkv_mem_child(p_tag_body, offset, &child))
    {
        if (MKV_ID_TARGETS == child.id)
        {
            targets_body.p_data = &p_tag_body->p_data[child.data_offset];
            targets_body.size = child.data_size;
            target_offset = 0u;
            while (true == mkv_mem_child(&targets_body, target_offset, &target_child))
            {
                if (MKV_ID_TARGET_TYPE_VALUE == target_child.id)
                {
                    value.p_data = &targets_body.p_data[target_child.data_offset];
                    value.size = target_child.data_size;
                    if (MKV_TARGET_TYPE_GLOBAL != mkv_uint_from_span(&value))
                    {
                        global = false;
                    }
                }
                if ((MKV_ID_TAG_TRACK_UID == target_child.id) || (MKV_ID_TAG_EDITION_UID == target_child.id) || (MKV_ID_TAG_CHAPTER_UID == target_child.id) || (MKV_ID_TAG_ATTACHMENT_UID == target_child.id))
                {
                    value.p_data = &targets_body.p_data[target_child.data_offset];
                    value.size = target_child.data_size;
                    if (0u != mkv_uint_from_span(&value))
                    {
                        global = false;
                    }
                }
                target_offset += target_child.total;
            }
        }
        offset += child.total;
    }

    return global;
}

static wchar_t * mkv_simple_tag_field(const byte_span_t * p_simple_body, uint32_t field_id)
{
    wchar_t * p_text = NULL;
    mem_child_t child = { 0 };
    byte_span_t value = { 0 };
    str_builder_t builder = { 0 };
    uint64_t offset = 0u;

    while (true == mkv_mem_child(p_simple_body, offset, &child))
    {
        if (field_id == child.id)
        {
            value.p_data = &p_simple_body->p_data[child.data_offset];
            value.size = child.data_size;
            sb_utf8_span(&builder, &value);
            p_text = sb_take(&builder);
            goto cleanup;
        }
        offset += child.total;
    }

cleanup:
    sb_free(&builder);

    return p_text;
}

static bool mkv_collect_simple_tags(const byte_span_t * p_tag_body, tag_set_t * p_tags)
{
    bool ok = true;
    mem_child_t child = { 0 };
    byte_span_t simple_body = { 0 };
    wchar_t * p_name = NULL;
    wchar_t * p_value = NULL;
    const meta_key_t * p_key = NULL;
    uint64_t offset = 0u;

    while (true == mkv_mem_child(p_tag_body, offset, &child))
    {
        if (MKV_ID_SIMPLE_TAG == child.id)
        {
            simple_body.p_data = &p_tag_body->p_data[child.data_offset];
            simple_body.size = child.data_size;
            p_name = mkv_simple_tag_field(&simple_body, MKV_ID_TAG_NAME);
            p_key = meta_key_by_mkv(p_name);
            mem_free(p_name);
            if ((NULL != p_key) && (NULL == tag_set_get(p_tags, p_key)))
            {
                p_value = mkv_simple_tag_field(&simple_body, MKV_ID_TAG_STRING);
                if (NULL != p_value)
                {
                    if (false == tag_set_add(p_tags, p_key, p_value))
                    {
                        ok = false;
                        goto cleanup;
                    }
                }
            }
        }
        offset += child.total;
    }

cleanup:

    return ok;
}

static bool mkv_load_tags_payload(file_t * p_file, const mkv_top_t * p_top, byte_span_t * p_payload)
{
    bool ok = false;

    p_payload->p_data = NULL;
    p_payload->size = 0u;
    if (false == p_top->tags_found)
    {
        ok = true;
        goto cleanup;
    }
    if (MKV_TAGS_LOAD_MAX < p_top->tags.data_size)
    {
        goto cleanup;
    }
    if (0u == p_top->tags.data_size)
    {
        ok = true;
        goto cleanup;
    }
    if (false == span_alloc(p_payload, p_top->tags.data_size))
    {
        goto cleanup;
    }
    ok = file_read_at(p_file, p_top->tags.data_offset, p_payload);
    if (false == ok)
    {
        span_free(p_payload);
    }

cleanup:

    return ok;
}

static bool mkv_read_global_tags(const byte_span_t * p_tags_payload, tag_set_t * p_tags)
{
    bool ok = true;
    mem_child_t child = { 0 };
    byte_span_t tag_body = { 0 };
    uint64_t offset = 0u;

    while (true == mkv_mem_child(p_tags_payload, offset, &child))
    {
        if (MKV_ID_TAG == child.id)
        {
            tag_body.p_data = &p_tags_payload->p_data[child.data_offset];
            tag_body.size = child.data_size;
            if (true == mkv_tag_is_global(&tag_body))
            {
                if (false == mkv_collect_simple_tags(&tag_body, p_tags))
                {
                    ok = false;
                    goto cleanup;
                }
            }
        }
        offset += child.total;
    }

cleanup:

    return ok;
}

static bool mkv_item_targets_tags(const edit_item_t * p_item)
{
    bool targets = false;

    targets = ((NULL != p_item->p_key->p_mkv_tag) && (false == str_iequals(p_item->p_key->p_name, L"title")));

    return targets;
}

static bool mkv_request_names_tag(const edit_request_t * p_request, const byte_span_t * p_simple_body)
{
    bool named = false;
    wchar_t * p_name = NULL;
    uint32_t index = 0u;
    const edit_item_t * p_item = NULL;

    p_name = mkv_simple_tag_field(p_simple_body, MKV_ID_TAG_NAME);
    if (NULL == p_name)
    {
        goto cleanup;
    }
    for (index = 0u; index < p_request->count; index++)
    {
        p_item = &p_request->p_items[index];
        if ((NULL != p_item->p_key->p_mkv_tag) && (true == str_iequals(p_name, p_item->p_key->p_mkv_tag)))
        {
            named = true;
            goto cleanup;
        }
    }

cleanup:
    mem_free(p_name);

    return named;
}

static bool mkv_append_simple_tag(byte_buffer_t * p_out, const wchar_t * p_name, const wchar_t * p_value)
{
    bool ok = false;
    byte_buffer_t body = { 0 };
    byte_span_t name_utf8 = { 0 };
    byte_span_t value_utf8 = { 0 };
    byte_span_t language = { 0 };
    byte_span_t body_span = { 0 };

    if (false == buf_init(&body, 0u))
    {
        goto cleanup;
    }
    if ((false == wide_to_utf8(p_name, &name_utf8)) || (false == wide_to_utf8(p_value, &value_utf8)))
    {
        goto cleanup;
    }
    if (false == wide_to_utf8(L"und", &language))
    {
        goto cleanup;
    }
    if (false == mkv_append_element(&body, MKV_ID_TAG_NAME, &name_utf8))
    {
        goto cleanup;
    }
    if (false == mkv_append_element(&body, MKV_ID_TAG_LANGUAGE, &language))
    {
        goto cleanup;
    }
    if (false == mkv_append_element(&body, MKV_ID_TAG_STRING, &value_utf8))
    {
        goto cleanup;
    }
    body_span.p_data = body.p_data;
    body_span.size = body.size;
    ok = mkv_append_element(p_out, MKV_ID_SIMPLE_TAG, &body_span);

cleanup:
    buf_free(&body);
    span_free(&name_utf8);
    span_free(&value_utf8);
    span_free(&language);

    return ok;
}

static bool mkv_append_new_simple_tags(byte_buffer_t * p_out, const edit_request_t * p_request, bool skip_title)
{
    bool ok = true;
    uint32_t index = 0u;
    const edit_item_t * p_item = NULL;
    meta_pair_t pair = { 0 };
    wchar_t * p_number = NULL;

    for (index = 0u; index < p_request->count; index++)
    {
        p_item = &p_request->p_items[index];
        if ((true == p_item->remove) || (NULL == p_item->p_key->p_mkv_tag))
        {
            continue;
        }
        if ((true == skip_title) && (false == mkv_item_targets_tags(p_item)))
        {
            continue;
        }
        if (META_KIND_PAIR == p_item->p_key->kind)
        {
            if (false == meta_pair_parse(p_item->p_value, &pair))
            {
                ok = false;
                goto cleanup;
            }
            pair.has_total = false;
            p_number = meta_pair_format(&pair);
            ok = mkv_append_simple_tag(p_out, p_item->p_key->p_mkv_tag, p_number);
            mem_free(p_number);
            if (false == ok)
            {
                goto cleanup;
            }
            continue;
        }
        if (false == mkv_append_simple_tag(p_out, p_item->p_key->p_mkv_tag, p_item->p_value))
        {
            ok = false;
            goto cleanup;
        }
    }

cleanup:

    return ok;
}

typedef struct
{
    const byte_span_t * p_old_payload;
    const edit_request_t * p_request;
    byte_buffer_t * p_out;
    bool global_seen;
    bool title_present_in_tags;
    uint64_t content_count;
} tags_rebuild_t;

static bool mkv_rebuild_global_tag(tags_rebuild_t * p_rebuild, const byte_span_t * p_tag_body)
{
    bool ok = false;
    byte_buffer_t body = { 0 };
    byte_span_t body_span = { 0 };
    byte_span_t simple_body = { 0 };
    mem_child_t child = { 0 };
    uint64_t offset = 0u;
    uint64_t kept = 0u;
    uint64_t added = 0u;
    uint64_t before = 0u;
    wchar_t * p_name = NULL;

    if (false == buf_init(&body, 0u))
    {
        goto cleanup;
    }
    while (true == mkv_mem_child(p_tag_body, offset, &child))
    {
        if (MKV_ID_CRC32 == child.id)
        {
            offset += child.total;
            continue;
        }
        if (MKV_ID_SIMPLE_TAG == child.id)
        {
            simple_body.p_data = &p_tag_body->p_data[child.data_offset];
            simple_body.size = child.data_size;
            p_name = mkv_simple_tag_field(&simple_body, MKV_ID_TAG_NAME);
            if ((NULL != p_name) && (true == str_iequals(p_name, L"TITLE")))
            {
                p_rebuild->title_present_in_tags = true;
            }
            mem_free(p_name);
            if (true == mkv_request_names_tag(p_rebuild->p_request, &simple_body))
            {
                offset += child.total;
                continue;
            }
            kept++;
        }
        if (false == buf_append(&body, &p_tag_body->p_data[child.offset], child.total))
        {
            goto cleanup;
        }
        offset += child.total;
    }
    before = body.size;
    if (false == mkv_append_new_simple_tags(&body, p_rebuild->p_request, (false == p_rebuild->title_present_in_tags)))
    {
        goto cleanup;
    }
    added = (body.size > before) ? 1u : 0u;
    p_rebuild->content_count += kept;
    if ((0u == kept) && (0u == added))
    {
        ok = true;
        goto cleanup;
    }
    if (0u != added)
    {
        p_rebuild->content_count++;
    }
    body_span.p_data = body.p_data;
    body_span.size = body.size;
    ok = mkv_append_element(p_rebuild->p_out, MKV_ID_TAG, &body_span);

cleanup:
    buf_free(&body);

    return ok;
}

static bool mkv_append_global_tag(tags_rebuild_t * p_rebuild)
{
    bool ok = false;
    byte_buffer_t body = { 0 };
    byte_buffer_t targets = { 0 };
    byte_span_t span = { 0 };
    uint64_t before = 0u;

    if ((false == buf_init(&body, 0u)) || (false == buf_init(&targets, 0u)))
    {
        goto cleanup;
    }
    if (false == mkv_append_uint_element(&targets, MKV_ID_TARGET_TYPE_VALUE, MKV_TARGET_TYPE_GLOBAL))
    {
        goto cleanup;
    }
    span.p_data = targets.p_data;
    span.size = targets.size;
    if (false == mkv_append_element(&body, MKV_ID_TARGETS, &span))
    {
        goto cleanup;
    }
    before = body.size;
    if (false == mkv_append_new_simple_tags(&body, p_rebuild->p_request, true))
    {
        goto cleanup;
    }
    if (body.size == before)
    {
        ok = true;
        goto cleanup;
    }
    p_rebuild->content_count++;
    span.p_data = body.p_data;
    span.size = body.size;
    ok = mkv_append_element(p_rebuild->p_out, MKV_ID_TAG, &span);

cleanup:
    buf_free(&body);
    buf_free(&targets);

    return ok;
}

static bool mkv_build_new_tags(tags_rebuild_t * p_rebuild)
{
    bool ok = false;
    mem_child_t child = { 0 };
    byte_span_t tag_body = { 0 };
    uint64_t offset = 0u;

    while (offset < p_rebuild->p_old_payload->size)
    {
        if (false == mkv_mem_child(p_rebuild->p_old_payload, offset, &child))
        {
            goto cleanup;
        }
        if ((MKV_ID_CRC32 == child.id) || (MKV_ID_VOID == child.id))
        {
            offset += child.total;
            continue;
        }
        if (MKV_ID_TAG == child.id)
        {
            tag_body.p_data = &p_rebuild->p_old_payload->p_data[child.data_offset];
            tag_body.size = child.data_size;
            if ((false == p_rebuild->global_seen) && (true == mkv_tag_is_global(&tag_body)))
            {
                p_rebuild->global_seen = true;
                if (false == mkv_rebuild_global_tag(p_rebuild, &tag_body))
                {
                    goto cleanup;
                }
                offset += child.total;
                continue;
            }
            p_rebuild->content_count++;
        }
        if (false == buf_append(p_rebuild->p_out, &p_rebuild->p_old_payload->p_data[child.offset], child.total))
        {
            goto cleanup;
        }
        offset += child.total;
    }
    if (false == p_rebuild->global_seen)
    {
        if (false == mkv_append_global_tag(p_rebuild))
        {
            goto cleanup;
        }
    }
    ok = true;

cleanup:

    return ok;
}

static bool mkv_write_tags_in_place(file_t * p_file, const mkv_top_t * p_top, const byte_buffer_t * p_new_tags)
{
    bool ok = false;
    uint64_t available = 0u;
    uint64_t leftover = 0u;
    byte_span_t out_span = { 0 };

    available = mkv_span_with_trailing_void(p_file, p_top, &p_top->tags);
    if (false == mkv_fit_in_span(available, p_new_tags->size, &leftover))
    {
        goto cleanup;
    }
    out_span.p_data = p_new_tags->p_data;
    out_span.size = p_new_tags->size;
    if (false == file_write_at(p_file, p_top->tags.offset, &out_span))
    {
        goto cleanup;
    }
    if (0u != leftover)
    {
        if (false == mkv_write_void(p_file, p_top->tags.offset + p_new_tags->size, leftover))
        {
            goto cleanup;
        }
    }
    ok = true;

cleanup:

    return ok;
}

static bool mkv_apply_tags_edits(file_t * p_file, const edit_request_t * p_request, bool dry_run)
{
    bool ok = false;
    mkv_top_t top = { 0 };
    byte_span_t old_payload = { 0 };
    byte_buffer_t new_payload = { 0 };
    byte_buffer_t new_tags = { 0 };
    byte_span_t payload_span = { 0 };
    tags_rebuild_t rebuild = { 0 };
    mkv_relocation_t relocation = { 0 };
    uint64_t available = 0u;
    uint64_t leftover = 0u;

    if (false == mkv_scan_top(p_file, &top))
    {
        con_write_line(L"Error: could not parse the top-level EBML structure.");
        goto cleanup;
    }
    if (false == mkv_load_tags_payload(p_file, &top, &old_payload))
    {
        con_write_line(L"Error: could not read the Tags element (it may be corrupt or unreasonably large).");
        goto cleanup;
    }
    if ((false == buf_init(&new_payload, 0u)) || (false == buf_init(&new_tags, 0u)))
    {
        goto cleanup;
    }
    rebuild.p_old_payload = &old_payload;
    rebuild.p_request = p_request;
    rebuild.p_out = &new_payload;
    if (false == mkv_build_new_tags(&rebuild))
    {
        con_write_line(L"Error: could not rebuild the Tags element (the existing one may be corrupt).");
        goto cleanup;
    }
    if (0u == rebuild.content_count)
    {
        if (true == dry_run)
        {
            con_write_line(L"Dry run: the Tags element would be emptied and voided in place.");
            ok = true;
            goto cleanup;
        }
        if (false == top.tags_found)
        {
            con_write_line(L"Updated: no Tags element exists and the requested tags were already absent.");
            ok = true;
            goto cleanup;
        }
        ok = mkv_write_void(p_file, top.tags.offset, top.tags.end - top.tags.offset);
        if (true == ok)
        {
            con_write_line(L"Updated: all tags removed; the Tags element was voided in place.");
        }
        goto cleanup;
    }
    payload_span.p_data = new_payload.p_data;
    payload_span.size = new_payload.size;
    if (false == mkv_append_element(&new_tags, MKV_ID_TAGS, &payload_span))
    {
        goto cleanup;
    }
    if (true == top.tags_found)
    {
        available = mkv_span_with_trailing_void(p_file, &top, &top.tags);
        if (true == mkv_fit_in_span(available, new_tags.size, &leftover))
        {
            if (true == dry_run)
            {
                con_write_line(L"Dry run: the Tags element would be rewritten in place (it fits in the existing space).");
                ok = true;
                goto cleanup;
            }
            ok = mkv_write_tags_in_place(p_file, &top, &new_tags);
            if (true == ok)
            {
                con_write_line(L"Updated: Tags rewritten in place.");
            }
            goto cleanup;
        }
    }
    if (true == dry_run)
    {
        con_write_line((true == top.tags_found) ? L"Dry run: the Tags element would be relocated to the end of the file and the SeekHead updated." : L"Dry run: a new Tags element would be appended to the end of the file and the SeekHead updated.");
        ok = mkv_relocate_check(p_file, &top);
        goto cleanup;
    }
    relocation.p_file = p_file;
    relocation.p_top = &top;
    relocation.p_old = (true == top.tags_found) ? &top.tags : NULL;
    relocation.p_new_bytes = &new_tags;
    relocation.target_id = MKV_ID_TAGS;
    ok = mkv_relocate_element(&relocation);
    if (true == ok)
    {
        con_write_line((true == top.tags_found) ? L"Updated: Tags relocated to the end of the file and the SeekHead index updated." : L"Updated: Tags element appended to the end of the file and the SeekHead index updated.");
    }

cleanup:
    span_free(&old_payload);
    buf_free(&new_payload);
    buf_free(&new_tags);

    return ok;
}

static bool mkv_apply_title_edits(file_t * p_file, const edit_request_t * p_request)
{
    bool ok = false;
    mkv_range_t info_range = { 0 };
    uint32_t index = 0u;
    const edit_item_t * p_item = NULL;

    if (false == mkv_locate_info(p_file, &info_range))
    {
        con_write_line(L"Error: could not locate the SegmentInfo element.");
        goto cleanup;
    }
    mkv_void_crc(p_file, &info_range);
    for (index = 0u; index < p_request->count; index++)
    {
        p_item = &p_request->p_items[index];
        if (false == str_iequals(p_item->p_key->p_name, L"title"))
        {
            continue;
        }
        if (true == mkv_apply_title_edit(p_file, &info_range, p_item))
        {
            continue;
        }
        if (true == p_item->remove)
        {
            con_write_line(L"Error: failed to remove the title element.");
            goto cleanup;
        }
        if (false == mkv_relocate_info(p_file, p_item))
        {
            goto cleanup;
        }
        if (false == mkv_locate_info(p_file, &info_range))
        {
            con_write_line(L"Error: could not re-locate the SegmentInfo element after relocation.");
            goto cleanup;
        }
    }
    ok = true;

cleanup:

    return ok;
}

static bool mkv_title_in_tags(file_t * p_file)
{
    bool present = false;
    mkv_top_t top = { 0 };
    byte_span_t payload = { 0 };
    mem_child_t child = { 0 };
    mem_child_t simple = { 0 };
    byte_span_t tag_body = { 0 };
    byte_span_t simple_body = { 0 };
    wchar_t * p_name = NULL;
    uint64_t offset = 0u;
    uint64_t simple_offset = 0u;

    if ((false == mkv_scan_top(p_file, &top)) || (false == mkv_load_tags_payload(p_file, &top, &payload)))
    {
        goto cleanup;
    }
    while ((false == present) && (true == mkv_mem_child(&payload, offset, &child)))
    {
        if (MKV_ID_TAG == child.id)
        {
            tag_body.p_data = &payload.p_data[child.data_offset];
            tag_body.size = child.data_size;
            simple_offset = 0u;
            while ((false == present) && (true == mkv_tag_is_global(&tag_body)) && (true == mkv_mem_child(&tag_body, simple_offset, &simple)))
            {
                if (MKV_ID_SIMPLE_TAG == simple.id)
                {
                    simple_body.p_data = &tag_body.p_data[simple.data_offset];
                    simple_body.size = simple.data_size;
                    p_name = mkv_simple_tag_field(&simple_body, MKV_ID_TAG_NAME);
                    present = ((NULL != p_name) && (true == str_iequals(p_name, L"TITLE")));
                    mem_free(p_name);
                }
                simple_offset += simple.total;
            }
        }
        offset += child.total;
    }

cleanup:
    span_free(&payload);

    return present;
}

static void mkv_count_request(const edit_request_t * p_request, uint32_t * p_title_count, uint32_t * p_tag_count)
{
    uint32_t index = 0u;

    *p_title_count = 0u;
    *p_tag_count = 0u;
    for (index = 0u; index < p_request->count; index++)
    {
        if (true == str_iequals(p_request->p_items[index].p_key->p_name, L"title"))
        {
            (*p_title_count)++;
        }
        if (true == mkv_item_targets_tags(&p_request->p_items[index]))
        {
            (*p_tag_count)++;
        }
    }
}

bool mkv_edit(const wchar_t * p_path, const edit_request_t * p_request)
{
    bool ok = false;
    file_t rw_file = { 0 };
    uint32_t title_count = 0u;
    uint32_t tag_count = 0u;
    bool file_opened = false;

    rw_file.h_file = INVALID_HANDLE_VALUE;
    if ((NULL == p_path) || (NULL == p_request))
    {
        goto cleanup;
    }
    mkv_count_request(p_request, &title_count, &tag_count);
    if (true == p_request->dry_run)
    {
        if (false == file_open(p_path, false, &rw_file))
        {
            con_write_line(L"Error: could not open the file for reading.");
            goto cleanup;
        }
        file_opened = true;
        if (0u != title_count)
        {
            con_write_line(L"Dry run: the segment title would be edited in SegmentInfo (in place when it fits, otherwise SegmentInfo is relocated to the end of the file).");
        }
        ok = (0u == tag_count) ? true : mkv_apply_tags_edits(&rw_file, p_request, true);
        goto cleanup;
    }
    if ((true == p_request->keep_backup) && (false == file_make_backup(p_path)))
    {
        con_write_line(L"Error: could not create the backup copy.");
        goto cleanup;
    }
    if (false == file_open(p_path, true, &rw_file))
    {
        con_write_line(L"Error: could not open the file for writing.");
        goto cleanup;
    }
    file_opened = true;
    if (0u != title_count)
    {
        if (false == mkv_apply_title_edits(&rw_file, p_request))
        {
            goto cleanup;
        }
        con_write_line(L"Updated: segment title written in SegmentInfo.");
    }
    if ((0u != tag_count) || ((0u != title_count) && (true == mkv_title_in_tags(&rw_file))))
    {
        if (false == mkv_apply_tags_edits(&rw_file, p_request, false))
        {
            goto cleanup;
        }
    }
    ok = true;

cleanup:
    if (true == file_opened)
    {
        file_close(&rw_file);
    }

    return ok;
}

bool mkv_read_tags(file_t * p_file, tag_set_t * p_tags)
{
    bool ok = false;
    mkv_top_t top = { 0 };
    mkv_range_t info_range = { 0 };
    mkv_find_t find = { 0 };
    byte_span_t value = { 0 };
    byte_span_t tags_payload = { 0 };
    str_builder_t builder = { 0 };
    uint64_t read_size = 0u;

    if ((NULL == p_file) || (NULL == p_tags))
    {
        goto cleanup;
    }
    ok = true;
    if (false == mkv_scan_top(p_file, &top))
    {
        goto cleanup;
    }
    if (true == top.info_found)
    {
        info_range.start = top.info.data_offset;
        info_range.end = top.info.end;
        find.id = MKV_ID_TITLE;
        if ((true == mkv_find_child(p_file, &info_range, &find)) && (true == find.found))
        {
            read_size = find.element.data_size;
            if (MKV_TAG_READ_MAX < read_size)
            {
                read_size = MKV_TAG_READ_MAX;
            }
            if (0u != read_size)
            {
                if ((false == span_alloc(&value, read_size)) || (false == file_read_at(p_file, find.element.data_offset, &value)))
                {
                    ok = false;
                    goto cleanup;
                }
            }
            sb_utf8_span(&builder, &value);
            if (false == tag_set_add(p_tags, meta_key_find(L"title"), sb_take(&builder)))
            {
                ok = false;
                goto cleanup;
            }
        }
    }
    if (true == mkv_load_tags_payload(p_file, &top, &tags_payload))
    {
        ok = mkv_read_global_tags(&tags_payload, p_tags);
    }

cleanup:
    sb_free(&builder);
    span_free(&value);
    span_free(&tags_payload);

    return ok;
}

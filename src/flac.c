#include "flac.h"
#include "format.h"
#include "image.h"

#define FLAC_MARKER MAKE_FOURCC('f', 'L', 'a', 'C')
#define FLAC_MARKER_SIZE (4u)
#define FLAC_BLOCK_HEADER_SIZE (4u)
#define FLAC_BLOCK_LAST_FLAG (0x80u)
#define FLAC_BLOCK_TYPE_MASK (0x7Fu)
#define FLAC_BLOCK_STREAMINFO (0u)
#define FLAC_BLOCK_PADDING (1u)
#define FLAC_BLOCK_APPLICATION (2u)
#define FLAC_BLOCK_SEEKTABLE (3u)
#define FLAC_BLOCK_VORBIS_COMMENT (4u)
#define FLAC_BLOCK_CUESHEET (5u)
#define FLAC_BLOCK_PICTURE (6u)
#define FLAC_STREAMINFO_SIZE (34u)
#define FLAC_STREAMINFO_MIN_BLOCK_OFFSET (0u)
#define FLAC_STREAMINFO_MAX_BLOCK_OFFSET (2u)
#define FLAC_STREAMINFO_MIN_FRAME_OFFSET (4u)
#define FLAC_STREAMINFO_MAX_FRAME_OFFSET (7u)
#define FLAC_STREAMINFO_PACKED_OFFSET (10u)
#define FLAC_STREAMINFO_MD5_OFFSET (18u)
#define FLAC_SEEKPOINT_SIZE (18u)
#define FLAC_MD5_SIZE (16u)
#define FLAC_SAMPLE_RATE_BITS (20u)
#define FLAC_CHANNEL_BITS (3u)
#define FLAC_BPS_BITS (5u)
#define FLAC_TOTAL_SAMPLE_BITS (36u)
#define FLAC_PICTURE_FRONT_COVER (3u)
#define FLAC_METADATA_LOAD_MAX (134217728u)
#define FLAC_BLOCK_SIZE_MAX (0xFFFFFFu)
#define FLAC_COVER_FILE_MAX (33554432u)
#define FLAC_PADDING_RESERVE (8192u)
#define FLAC_BLOCK_LIST_INITIAL (8u)
#define FLAC_VC_LENGTH_SIZE (4u)
#define FLAC_VC_COMMENT_MAX (1048576u)
#define FLAC_DETAIL_TEXT_MAX (512u)
#define FLAC_VENDOR_TEXT L"Media Metadata Editor (vmeta)"

typedef struct
{
    uint8_t type;
    byte_span_t payload;
} flac_block_t;

typedef struct
{
    flac_block_t * p_blocks;
    uint32_t count;
    uint32_t capacity;
    uint64_t marker_offset;
    uint64_t frames_offset;
} flac_meta_t;

typedef struct
{
    uint32_t type;
    byte_span_t mime;
    byte_span_t description;
    uint32_t width;
    uint32_t height;
    uint32_t depth;
    uint32_t colors;
    byte_span_t data;
    bool valid;
} flac_picture_t;

static const wchar_t * flac_block_name(uint8_t type)
{
    const wchar_t * p_name = NULL;

    if (FLAC_BLOCK_STREAMINFO == type)
    {
        p_name = L"STREAMINFO";
    }
    else if (FLAC_BLOCK_PADDING == type)
    {
        p_name = L"PADDING";
    }
    else if (FLAC_BLOCK_APPLICATION == type)
    {
        p_name = L"APPLICATION";
    }
    else if (FLAC_BLOCK_SEEKTABLE == type)
    {
        p_name = L"SEEKTABLE";
    }
    else if (FLAC_BLOCK_VORBIS_COMMENT == type)
    {
        p_name = L"VORBIS_COMMENT";
    }
    else if (FLAC_BLOCK_CUESHEET == type)
    {
        p_name = L"CUESHEET";
    }
    else if (FLAC_BLOCK_PICTURE == type)
    {
        p_name = L"PICTURE";
    }
    else
    {
        p_name = L"(reserved)";
    }

    return p_name;
}

static bool flac_find_marker(file_t * p_file, uint64_t * p_marker_offset)
{
    bool ok = false;
    byte_span_t marker = { 0 };
    uint64_t offset = 0u;

    offset = format_id3v2_size(p_file);
    if ((offset + FLAC_MARKER_SIZE) > p_file->size)
    {
        goto cleanup;
    }
    if (false == span_alloc(&marker, FLAC_MARKER_SIZE))
    {
        goto cleanup;
    }
    if (false == file_read_at(p_file, offset, &marker))
    {
        goto cleanup;
    }
    if (FLAC_MARKER != le_read_u32(marker.p_data))
    {
        goto cleanup;
    }
    *p_marker_offset = offset;
    ok = true;

cleanup:
    span_free(&marker);

    return ok;
}

static void flac_meta_free(flac_meta_t * p_meta)
{
    uint32_t index = 0u;

    if (NULL == p_meta)
    {
        return;
    }
    for (index = 0u; index < p_meta->count; index++)
    {
        span_free(&p_meta->p_blocks[index].payload);
    }
    mem_free(p_meta->p_blocks);
    p_meta->p_blocks = NULL;
    p_meta->count = 0u;
    p_meta->capacity = 0u;
}

static bool flac_meta_add(flac_meta_t * p_meta, uint8_t type, byte_span_t * p_payload)
{
    bool ok = false;
    flac_block_t * p_grown = NULL;
    uint32_t new_capacity = 0u;

    if (p_meta->count == p_meta->capacity)
    {
        new_capacity = (0u == p_meta->capacity) ? FLAC_BLOCK_LIST_INITIAL : (p_meta->capacity * PLATFORM_GROWTH_FACTOR);
        p_grown = (flac_block_t *)mem_realloc(p_meta->p_blocks, (uint64_t)new_capacity * sizeof(flac_block_t));
        if (NULL == p_grown)
        {
            goto cleanup;
        }
        p_meta->p_blocks = p_grown;
        p_meta->capacity = new_capacity;
    }
    p_meta->p_blocks[p_meta->count].type = type;
    p_meta->p_blocks[p_meta->count].payload = *p_payload;
    p_meta->count++;
    p_payload->p_data = NULL;
    p_payload->size = 0u;
    ok = true;

cleanup:

    return ok;
}

static bool flac_load_meta(file_t * p_file, flac_meta_t * p_meta)
{
    bool ok = false;
    byte_span_t header = { 0 };
    byte_span_t payload = { 0 };
    uint64_t offset = 0u;
    uint64_t loaded = 0u;
    uint32_t length = 0u;
    uint8_t type = 0u;
    bool last = false;

    mem_zero(p_meta, sizeof(*p_meta));
    if (false == flac_find_marker(p_file, &p_meta->marker_offset))
    {
        goto cleanup;
    }
    if (false == span_alloc(&header, FLAC_BLOCK_HEADER_SIZE))
    {
        goto cleanup;
    }
    offset = p_meta->marker_offset + FLAC_MARKER_SIZE;
    while (false == last)
    {
        if ((offset + FLAC_BLOCK_HEADER_SIZE) > p_file->size)
        {
            goto cleanup;
        }
        if (false == file_read_at(p_file, offset, &header))
        {
            goto cleanup;
        }
        last = (0u != (header.p_data[0] & FLAC_BLOCK_LAST_FLAG));
        type = (uint8_t)(header.p_data[0] & FLAC_BLOCK_TYPE_MASK);
        length = be_read_u24(&header.p_data[1]);
        offset += FLAC_BLOCK_HEADER_SIZE;
        if ((offset + length) > p_file->size)
        {
            goto cleanup;
        }
        loaded += length;
        if (FLAC_METADATA_LOAD_MAX < loaded)
        {
            goto cleanup;
        }
        if (0u != length)
        {
            if (false == span_alloc(&payload, length))
            {
                goto cleanup;
            }
            if (false == file_read_at(p_file, offset, &payload))
            {
                goto cleanup;
            }
        }
        if (false == flac_meta_add(p_meta, type, &payload))
        {
            goto cleanup;
        }
        offset += length;
    }
    p_meta->frames_offset = offset;
    ok = true;

cleanup:
    span_free(&header);
    span_free(&payload);

    return ok;
}

static void flac_add_line(doc_node_t * p_node, str_builder_t * p_builder)
{
    doc_node_adopt(p_node, sb_take(p_builder));
}

static void flac_add_streaminfo(doc_node_t * p_node, const byte_span_t * p_payload)
{
    str_builder_t builder = { 0 };
    uint64_t packed = 0u;
    uint64_t sample_rate = 0u;
    uint64_t channels = 0u;
    uint64_t bits_per_sample = 0u;
    uint64_t total_samples = 0u;
    byte_span_t md5 = { 0 };

    if (FLAC_STREAMINFO_SIZE > p_payload->size)
    {
        return;
    }
    packed = be_read_u64(&p_payload->p_data[FLAC_STREAMINFO_PACKED_OFFSET]);
    sample_rate = packed >> (BITS_PER_U64 - FLAC_SAMPLE_RATE_BITS);
    channels = ((packed >> (BITS_PER_U64 - FLAC_SAMPLE_RATE_BITS - FLAC_CHANNEL_BITS)) & ((1u << FLAC_CHANNEL_BITS) - 1u)) + 1u;
    bits_per_sample = ((packed >> (BITS_PER_U64 - FLAC_SAMPLE_RATE_BITS - FLAC_CHANNEL_BITS - FLAC_BPS_BITS)) & ((1u << FLAC_BPS_BITS) - 1u)) + 1u;
    total_samples = packed & ((1ull << FLAC_TOTAL_SAMPLE_BITS) - 1ull);
    sb_text(&builder, L"block size: ");
    sb_u64(&builder, be_read_u16(&p_payload->p_data[FLAC_STREAMINFO_MIN_BLOCK_OFFSET]));
    sb_text(&builder, L" - ");
    sb_u64(&builder, be_read_u16(&p_payload->p_data[FLAC_STREAMINFO_MAX_BLOCK_OFFSET]));
    sb_text(&builder, L" samples");
    flac_add_line(p_node, &builder);
    sb_text(&builder, L"frame size: ");
    sb_u64(&builder, be_read_u24(&p_payload->p_data[FLAC_STREAMINFO_MIN_FRAME_OFFSET]));
    sb_text(&builder, L" - ");
    sb_u64(&builder, be_read_u24(&p_payload->p_data[FLAC_STREAMINFO_MAX_FRAME_OFFSET]));
    sb_text(&builder, L" bytes");
    flac_add_line(p_node, &builder);
    sb_text(&builder, L"sample rate: ");
    sb_u64(&builder, sample_rate);
    sb_text(&builder, L" Hz");
    flac_add_line(p_node, &builder);
    sb_text(&builder, L"channels: ");
    sb_u64(&builder, channels);
    flac_add_line(p_node, &builder);
    sb_text(&builder, L"bits/sample: ");
    sb_u64(&builder, bits_per_sample);
    flac_add_line(p_node, &builder);
    sb_text(&builder, L"total samples: ");
    sb_u64(&builder, total_samples);
    if ((0u != sample_rate) && (0u != total_samples))
    {
        sb_text(&builder, L" (");
        sb_duration(&builder, (total_samples * MILLISECONDS_PER_SECOND) / sample_rate);
        sb_text(&builder, L")");
    }
    flac_add_line(p_node, &builder);
    sb_text(&builder, L"md5: ");
    md5.p_data = &p_payload->p_data[FLAC_STREAMINFO_MD5_OFFSET];
    md5.size = FLAC_MD5_SIZE;
    sb_hex_bytes(&builder, &md5, L'\0');
    flac_add_line(p_node, &builder);
}

static bool flac_vc_next(const byte_span_t * p_payload, uint64_t * p_offset, byte_span_t * p_item)
{
    bool ok = false;
    uint32_t length = 0u;

    if ((*p_offset + FLAC_VC_LENGTH_SIZE) > p_payload->size)
    {
        goto cleanup;
    }
    length = le_read_u32(&p_payload->p_data[*p_offset]);
    *p_offset += FLAC_VC_LENGTH_SIZE;
    if ((FLAC_VC_COMMENT_MAX < length) || ((*p_offset + length) > p_payload->size))
    {
        goto cleanup;
    }
    p_item->p_data = &p_payload->p_data[*p_offset];
    p_item->size = length;
    *p_offset += length;
    ok = true;

cleanup:

    return ok;
}

static void flac_add_vorbis_comment(doc_node_t * p_node, const byte_span_t * p_payload)
{
    str_builder_t builder = { 0 };
    byte_span_t item = { 0 };
    uint64_t offset = 0u;
    uint32_t count = 0u;
    uint32_t index = 0u;

    if (false == flac_vc_next(p_payload, &offset, &item))
    {
        doc_node_add(p_node, L"(malformed vendor string)");

        return;
    }
    sb_text(&builder, L"vendor: \"");
    sb_utf8_span(&builder, &item);
    sb_text(&builder, L"\"");
    flac_add_line(p_node, &builder);
    if ((offset + FLAC_VC_LENGTH_SIZE) > p_payload->size)
    {
        return;
    }
    count = le_read_u32(&p_payload->p_data[offset]);
    offset += FLAC_VC_LENGTH_SIZE;
    sb_text(&builder, L"comments: ");
    sb_u64(&builder, count);
    flac_add_line(p_node, &builder);
    for (index = 0u; index < count; index++)
    {
        if (false == flac_vc_next(p_payload, &offset, &item))
        {
            doc_node_add(p_node, L"(malformed comment - stopping)");

            return;
        }
        if (FLAC_DETAIL_TEXT_MAX < item.size)
        {
            item.size = FLAC_DETAIL_TEXT_MAX;
        }
        sb_utf8_span(&builder, &item);
        flac_add_line(p_node, &builder);
    }
}

static bool flac_read_u32(const byte_span_t * p_payload, uint64_t * p_offset, uint32_t * p_value)
{
    bool ok = false;

    if ((*p_offset + U32_SIZE) > p_payload->size)
    {
        goto cleanup;
    }
    *p_value = be_read_u32(&p_payload->p_data[*p_offset]);
    *p_offset += U32_SIZE;
    ok = true;

cleanup:

    return ok;
}

static bool flac_read_prefixed(const byte_span_t * p_payload, uint64_t * p_offset, byte_span_t * p_field)
{
    bool ok = false;
    uint32_t length = 0u;

    if (false == flac_read_u32(p_payload, p_offset, &length))
    {
        goto cleanup;
    }
    if ((*p_offset + length) > p_payload->size)
    {
        goto cleanup;
    }
    p_field->p_data = &p_payload->p_data[*p_offset];
    p_field->size = length;
    *p_offset += length;
    ok = true;

cleanup:

    return ok;
}

static bool flac_parse_picture(const byte_span_t * p_payload, flac_picture_t * p_picture)
{
    bool ok = false;
    uint64_t offset = 0u;

    mem_zero(p_picture, sizeof(*p_picture));
    ok = flac_read_u32(p_payload, &offset, &p_picture->type);
    ok = ok && flac_read_prefixed(p_payload, &offset, &p_picture->mime);
    ok = ok && flac_read_prefixed(p_payload, &offset, &p_picture->description);
    ok = ok && flac_read_u32(p_payload, &offset, &p_picture->width);
    ok = ok && flac_read_u32(p_payload, &offset, &p_picture->height);
    ok = ok && flac_read_u32(p_payload, &offset, &p_picture->depth);
    ok = ok && flac_read_u32(p_payload, &offset, &p_picture->colors);
    ok = ok && flac_read_prefixed(p_payload, &offset, &p_picture->data);
    p_picture->valid = ok;

    return ok;
}

static void flac_add_picture(doc_node_t * p_node, const byte_span_t * p_payload)
{
    str_builder_t builder = { 0 };
    flac_picture_t picture = { 0 };

    if (false == flac_parse_picture(p_payload, &picture))
    {
        doc_node_add(p_node, L"(malformed picture block)");

        return;
    }
    sb_text(&builder, L"type: ");
    sb_u64(&builder, picture.type);
    if (FLAC_PICTURE_FRONT_COVER == picture.type)
    {
        sb_text(&builder, L" (front cover)");
    }
    flac_add_line(p_node, &builder);
    sb_text(&builder, L"mime: \"");
    sb_utf8_span(&builder, &picture.mime);
    sb_text(&builder, L"\"");
    flac_add_line(p_node, &builder);
    if (0u != picture.description.size)
    {
        sb_text(&builder, L"description: \"");
        sb_utf8_span(&builder, &picture.description);
        sb_text(&builder, L"\"");
        flac_add_line(p_node, &builder);
    }
    sb_text(&builder, L"dimensions: ");
    sb_u64(&builder, picture.width);
    sb_text(&builder, L" x ");
    sb_u64(&builder, picture.height);
    sb_text(&builder, L", ");
    sb_u64(&builder, picture.depth);
    sb_text(&builder, L" bpp");
    flac_add_line(p_node, &builder);
    sb_text(&builder, L"image data: ");
    sb_u64(&builder, picture.data.size);
    sb_text(&builder, L" bytes");
    flac_add_line(p_node, &builder);
}

static void flac_add_application(doc_node_t * p_node, const byte_span_t * p_payload)
{
    str_builder_t builder = { 0 };

    if (U32_SIZE > p_payload->size)
    {
        return;
    }
    sb_text(&builder, L"application id: ");
    sb_fourcc(&builder, le_read_u32(p_payload->p_data));
    flac_add_line(p_node, &builder);
}

static void flac_add_block_detail(doc_node_t * p_node, const flac_block_t * p_block)
{
    str_builder_t builder = { 0 };

    switch (p_block->type)
    {
        case FLAC_BLOCK_STREAMINFO:
            flac_add_streaminfo(p_node, &p_block->payload);
            break;
        case FLAC_BLOCK_VORBIS_COMMENT:
            flac_add_vorbis_comment(p_node, &p_block->payload);
            break;
        case FLAC_BLOCK_PICTURE:
            flac_add_picture(p_node, &p_block->payload);
            break;
        case FLAC_BLOCK_APPLICATION:
            flac_add_application(p_node, &p_block->payload);
            break;
        case FLAC_BLOCK_SEEKTABLE:
            sb_text(&builder, L"seek points: ");
            sb_u64(&builder, p_block->payload.size / FLAC_SEEKPOINT_SIZE);
            flac_add_line(p_node, &builder);
            break;
        case FLAC_BLOCK_PADDING:
            sb_text(&builder, L"(");
            sb_u64(&builder, p_block->payload.size);
            sb_text(&builder, L" bytes reserved for in-place edits)");
            flac_add_line(p_node, &builder);
            break;
        default:
            break;
    }
}

bool flac_build_tree(file_t * p_file, doc_node_t * p_parent)
{
    bool ok = false;
    flac_meta_t meta = { 0 };
    str_builder_t builder = { 0 };
    doc_node_t * p_node = NULL;
    uint64_t offset = 0u;
    uint32_t index = 0u;

    if ((NULL == p_file) || (NULL == p_parent))
    {
        goto cleanup;
    }
    if (false == flac_load_meta(p_file, &meta))
    {
        doc_node_add(p_parent, L"(invalid metadata block chain - stopping)");
        goto cleanup;
    }
    if (0u != meta.marker_offset)
    {
        sb_text(&builder, L"[ID3v2 tag]  size=");
        sb_u64(&builder, meta.marker_offset);
        sb_text(&builder, L"  offset=0  (leading ID3v2 tag - not decoded)");
        flac_add_line(p_parent, &builder);
    }
    offset = meta.marker_offset + FLAC_MARKER_SIZE;
    for (index = 0u; index < meta.count; index++)
    {
        sb_text(&builder, L"[");
        sb_text(&builder, flac_block_name(meta.p_blocks[index].type));
        sb_text(&builder, L"]  size=");
        sb_u64(&builder, meta.p_blocks[index].payload.size + FLAC_BLOCK_HEADER_SIZE);
        sb_bytes_paren(&builder, meta.p_blocks[index].payload.size + FLAC_BLOCK_HEADER_SIZE, PLATFORM_BYTES_PER_MIB);
        sb_text(&builder, L"  offset=");
        sb_u64(&builder, offset);
        p_node = doc_node_adopt(p_parent, sb_take(&builder));
        if (NULL == p_node)
        {
            goto cleanup;
        }
        flac_add_block_detail(p_node, &meta.p_blocks[index]);
        offset += FLAC_BLOCK_HEADER_SIZE + meta.p_blocks[index].payload.size;
    }
    sb_text(&builder, L"[audio frames]  size=");
    sb_u64(&builder, p_file->size - meta.frames_offset);
    sb_bytes_paren(&builder, p_file->size - meta.frames_offset, PLATFORM_BYTES_PER_MIB);
    sb_text(&builder, L"  offset=");
    sb_u64(&builder, meta.frames_offset);
    flac_add_line(p_parent, &builder);
    ok = true;

cleanup:
    sb_free(&builder);
    flac_meta_free(&meta);

    return ok;
}

static const flac_block_t * flac_find_block(const flac_meta_t * p_meta, uint8_t type)
{
    const flac_block_t * p_found = NULL;
    uint32_t index = 0u;

    for (index = 0u; index < p_meta->count; index++)
    {
        if (type == p_meta->p_blocks[index].type)
        {
            p_found = &p_meta->p_blocks[index];
            goto cleanup;
        }
    }

cleanup:

    return p_found;
}

static bool flac_field_matches(const byte_span_t * p_item, const wchar_t * p_field)
{
    bool matches = false;
    uint64_t index = 0u;
    wchar_t left = L'\0';
    wchar_t right = L'\0';

    while (index < p_item->size)
    {
        if ('=' == p_item->p_data[index])
        {
            break;
        }
        if (L'\0' == p_field[index])
        {
            goto cleanup;
        }
        left = (wchar_t)p_item->p_data[index];
        right = p_field[index];
        if ((L'a' <= left) && (L'z' >= left))
        {
            left = (wchar_t)(left - (L'a' - L'A'));
        }
        if ((L'a' <= right) && (L'z' >= right))
        {
            right = (wchar_t)(right - (L'a' - L'A'));
        }
        if (left != right)
        {
            goto cleanup;
        }
        index++;
    }
    matches = ((index < p_item->size) && ('=' == p_item->p_data[index]) && (L'\0' == p_field[index]));

cleanup:

    return matches;
}

static bool flac_item_value(const byte_span_t * p_item, byte_span_t * p_value)
{
    bool ok = false;
    uint64_t index = 0u;

    while ((index < p_item->size) && ('=' != p_item->p_data[index]))
    {
        index++;
    }
    if (index >= p_item->size)
    {
        goto cleanup;
    }
    p_value->p_data = &p_item->p_data[index + 1u];
    p_value->size = p_item->size - index - 1u;
    ok = true;

cleanup:

    return ok;
}

static const wchar_t * flac_total_field(const meta_key_t * p_key)
{
    const wchar_t * p_field = NULL;

    if (true == str_iequals(p_key->p_name, L"track"))
    {
        p_field = L"TRACKTOTAL";
    }
    else if (true == str_iequals(p_key->p_name, L"disc"))
    {
        p_field = L"DISCTOTAL";
    }
    else
    {
        p_field = NULL;
    }

    return p_field;
}

static const wchar_t * flac_total_alias(const meta_key_t * p_key)
{
    const wchar_t * p_field = NULL;

    if (true == str_iequals(p_key->p_name, L"track"))
    {
        p_field = L"TOTALTRACKS";
    }
    else if (true == str_iequals(p_key->p_name, L"disc"))
    {
        p_field = L"TOTALDISCS";
    }
    else
    {
        p_field = NULL;
    }

    return p_field;
}

typedef struct
{
    const byte_span_t * p_payload;
    tag_set_t * p_tags;
    uint32_t count;
    uint64_t comments_offset;
} flac_vc_reader_t;

static bool flac_vc_open(const byte_span_t * p_payload, flac_vc_reader_t * p_reader)
{
    bool ok = false;
    byte_span_t vendor = { 0 };
    uint64_t offset = 0u;

    mem_zero(p_reader, sizeof(*p_reader));
    p_reader->p_payload = p_payload;
    if (false == flac_vc_next(p_payload, &offset, &vendor))
    {
        goto cleanup;
    }
    if ((offset + FLAC_VC_LENGTH_SIZE) > p_payload->size)
    {
        goto cleanup;
    }
    p_reader->count = le_read_u32(&p_payload->p_data[offset]);
    p_reader->comments_offset = offset + FLAC_VC_LENGTH_SIZE;
    ok = true;

cleanup:

    return ok;
}

static bool flac_vc_find(const flac_vc_reader_t * p_reader, const wchar_t * p_field, byte_span_t * p_value)
{
    bool found = false;
    byte_span_t item = { 0 };
    uint64_t offset = 0u;
    uint32_t index = 0u;

    if (NULL == p_field)
    {
        goto cleanup;
    }
    offset = p_reader->comments_offset;
    for (index = 0u; index < p_reader->count; index++)
    {
        if (false == flac_vc_next(p_reader->p_payload, &offset, &item))
        {
            goto cleanup;
        }
        if ((true == flac_field_matches(&item, p_field)) && (true == flac_item_value(&item, p_value)))
        {
            found = true;
            goto cleanup;
        }
    }

cleanup:

    return found;
}

static bool flac_read_pair_key(const flac_vc_reader_t * p_reader, const meta_key_t * p_key)
{
    bool ok = true;
    byte_span_t number = { 0 };
    byte_span_t total = { 0 };
    str_builder_t builder = { 0 };
    meta_pair_t pair = { 0 };
    meta_pair_t total_pair = { 0 };
    wchar_t * p_text = NULL;

    if (false == flac_vc_find(p_reader, p_key->p_vorbis_field, &number))
    {
        goto cleanup;
    }
    sb_utf8_span(&builder, &number);
    p_text = sb_take(&builder);
    if (false == meta_pair_parse(p_text, &pair))
    {
        goto cleanup;
    }
    if (false == pair.has_total)
    {
        if ((true == flac_vc_find(p_reader, flac_total_field(p_key), &total)) || (true == flac_vc_find(p_reader, flac_total_alias(p_key), &total)))
        {
            mem_free(p_text);
            sb_utf8_span(&builder, &total);
            p_text = sb_take(&builder);
            if ((true == meta_pair_parse(p_text, &total_pair)) && (0u != total_pair.number))
            {
                pair.total = total_pair.number;
                pair.has_total = true;
            }
        }
    }
    ok = tag_set_add(p_reader->p_tags, p_key, meta_pair_format(&pair));

cleanup:
    mem_free(p_text);
    sb_free(&builder);

    return ok;
}

static bool flac_read_comment_keys(const byte_span_t * p_payload, tag_set_t * p_tags)
{
    bool ok = false;
    flac_vc_reader_t reader = { 0 };
    byte_span_t value = { 0 };
    str_builder_t builder = { 0 };
    uint32_t index = 0u;
    const meta_key_t * p_key = NULL;

    if (false == flac_vc_open(p_payload, &reader))
    {
        ok = true;
        goto cleanup;
    }
    reader.p_tags = p_tags;
    for (index = 0u; index < meta_key_count(); index++)
    {
        p_key = meta_key_at(index);
        if ((NULL == p_key->p_vorbis_field) || (NULL != tag_set_get(p_tags, p_key)))
        {
            continue;
        }
        if (META_KIND_PAIR == p_key->kind)
        {
            if (false == flac_read_pair_key(&reader, p_key))
            {
                goto cleanup;
            }
            continue;
        }
        if (true == flac_vc_find(&reader, p_key->p_vorbis_field, &value))
        {
            sb_utf8_span(&builder, &value);
            if (false == tag_set_add(p_tags, p_key, sb_take(&builder)))
            {
                goto cleanup;
            }
        }
    }
    ok = true;

cleanup:
    sb_free(&builder);

    return ok;
}

static bool flac_read_cover(const flac_meta_t * p_meta, tag_set_t * p_tags)
{
    bool ok = true;
    flac_picture_t picture = { 0 };
    str_builder_t builder = { 0 };
    uint32_t index = 0u;
    const meta_key_t * p_key = NULL;

    p_key = meta_key_find(L"cover");
    for (index = 0u; index < p_meta->count; index++)
    {
        if (FLAC_BLOCK_PICTURE != p_meta->p_blocks[index].type)
        {
            continue;
        }
        if ((false == flac_parse_picture(&p_meta->p_blocks[index].payload, &picture)) || (FLAC_PICTURE_FRONT_COVER != picture.type))
        {
            continue;
        }
        sb_text(&builder, L"(");
        sb_utf8_span(&builder, &picture.mime);
        sb_text(&builder, L", ");
        sb_u64(&builder, picture.data.size);
        sb_text(&builder, L" bytes)");
        ok = tag_set_add(p_tags, p_key, sb_take(&builder));
        goto cleanup;
    }

cleanup:
    sb_free(&builder);

    return ok;
}

bool flac_read_tags(file_t * p_file, tag_set_t * p_tags)
{
    bool ok = false;
    flac_meta_t meta = { 0 };
    const flac_block_t * p_comment = NULL;

    if ((NULL == p_file) || (NULL == p_tags))
    {
        goto cleanup;
    }
    if (false == flac_load_meta(p_file, &meta))
    {
        goto cleanup;
    }
    p_comment = flac_find_block(&meta, FLAC_BLOCK_VORBIS_COMMENT);
    if (NULL != p_comment)
    {
        if (false == flac_read_comment_keys(&p_comment->payload, p_tags))
        {
            goto cleanup;
        }
    }
    ok = flac_read_cover(&meta, p_tags);

cleanup:
    flac_meta_free(&meta);

    return ok;
}

static bool flac_request_drops_item(const edit_request_t * p_request, const byte_span_t * p_item)
{
    bool drops = false;
    uint32_t index = 0u;
    const meta_key_t * p_key = NULL;

    for (index = 0u; index < p_request->count; index++)
    {
        p_key = p_request->p_items[index].p_key;
        if (NULL == p_key->p_vorbis_field)
        {
            continue;
        }
        if (true == flac_field_matches(p_item, p_key->p_vorbis_field))
        {
            drops = true;
            goto cleanup;
        }
        if ((META_KIND_PAIR == p_key->kind) && ((true == flac_field_matches(p_item, flac_total_field(p_key))) || (true == flac_field_matches(p_item, flac_total_alias(p_key)))))
        {
            drops = true;
            goto cleanup;
        }
    }

cleanup:

    return drops;
}

static bool flac_vc_append_text(byte_buffer_t * p_out, const wchar_t * p_field, const wchar_t * p_value)
{
    bool ok = false;
    byte_span_t field_utf8 = { 0 };
    byte_span_t value_utf8 = { 0 };
    uint8_t * p_length = NULL;
    uint64_t total = 0u;

    if ((false == wide_to_utf8(p_field, &field_utf8)) || (false == wide_to_utf8(p_value, &value_utf8)))
    {
        goto cleanup;
    }
    total = field_utf8.size + 1u + value_utf8.size;
    if (FLAC_VC_COMMENT_MAX < total)
    {
        goto cleanup;
    }
    p_length = (uint8_t *)mem_alloc(FLAC_VC_LENGTH_SIZE);
    if (NULL == p_length)
    {
        goto cleanup;
    }
    le_write_u32(p_length, (uint32_t)total);
    if (false == buf_append(p_out, p_length, FLAC_VC_LENGTH_SIZE))
    {
        goto cleanup;
    }
    if (false == buf_append(p_out, field_utf8.p_data, field_utf8.size))
    {
        goto cleanup;
    }
    if (false == buf_append(p_out, "=", 1u))
    {
        goto cleanup;
    }
    ok = buf_append(p_out, value_utf8.p_data, value_utf8.size);

cleanup:
    mem_free(p_length);
    span_free(&field_utf8);
    span_free(&value_utf8);

    return ok;
}

static bool flac_vc_append_item(byte_buffer_t * p_out, const edit_item_t * p_item, uint32_t * p_count)
{
    bool ok = false;
    meta_pair_t pair = { 0 };
    wchar_t * p_number = NULL;
    wchar_t * p_total = NULL;
    meta_pair_t total_only = { 0 };

    if (META_KIND_PAIR != p_item->p_key->kind)
    {
        ok = flac_vc_append_text(p_out, p_item->p_key->p_vorbis_field, p_item->p_value);
        if (true == ok)
        {
            (*p_count)++;
        }
        goto cleanup;
    }
    if (false == meta_pair_parse(p_item->p_value, &pair))
    {
        goto cleanup;
    }
    total_only.number = pair.number;
    p_number = meta_pair_format(&total_only);
    if (false == flac_vc_append_text(p_out, p_item->p_key->p_vorbis_field, p_number))
    {
        goto cleanup;
    }
    (*p_count)++;
    if ((true == pair.has_total) && (0u != pair.total))
    {
        total_only.number = pair.total;
        p_total = meta_pair_format(&total_only);
        if (false == flac_vc_append_text(p_out, flac_total_field(p_item->p_key), p_total))
        {
            goto cleanup;
        }
        (*p_count)++;
    }
    ok = true;

cleanup:
    mem_free(p_number);
    mem_free(p_total);

    return ok;
}

static bool flac_build_comment_block(const byte_span_t * p_old, const edit_request_t * p_request, byte_buffer_t * p_out)
{
    bool ok = false;
    flac_vc_reader_t reader = { 0 };
    byte_span_t vendor = { 0 };
    byte_span_t vendor_utf8 = { 0 };
    byte_span_t item = { 0 };
    byte_buffer_t comments = { 0 };
    uint8_t * p_length = NULL;
    uint64_t offset = 0u;
    uint32_t index = 0u;
    uint32_t count = 0u;
    bool have_old = false;

    if ((NULL != p_old) && (true == flac_vc_open(p_old, &reader)))
    {
        have_old = true;
        offset = 0u;
        flac_vc_next(p_old, &offset, &vendor);
    }
    if (false == have_old)
    {
        if (false == wide_to_utf8(FLAC_VENDOR_TEXT, &vendor_utf8))
        {
            goto cleanup;
        }
        vendor = vendor_utf8;
    }
    p_length = (uint8_t *)mem_alloc(FLAC_VC_LENGTH_SIZE);
    if ((NULL == p_length) || (false == buf_init(&comments, 0u)))
    {
        goto cleanup;
    }
    if (true == have_old)
    {
        offset = reader.comments_offset;
        for (index = 0u; index < reader.count; index++)
        {
            if (false == flac_vc_next(p_old, &offset, &item))
            {
                break;
            }
            if (true == flac_request_drops_item(p_request, &item))
            {
                continue;
            }
            le_write_u32(p_length, (uint32_t)item.size);
            if ((false == buf_append(&comments, p_length, FLAC_VC_LENGTH_SIZE)) || (false == buf_append(&comments, item.p_data, item.size)))
            {
                goto cleanup;
            }
            count++;
        }
    }
    for (index = 0u; index < p_request->count; index++)
    {
        if ((true == p_request->p_items[index].remove) || (NULL == p_request->p_items[index].p_key->p_vorbis_field))
        {
            continue;
        }
        if (false == flac_vc_append_item(&comments, &p_request->p_items[index], &count))
        {
            goto cleanup;
        }
    }
    le_write_u32(p_length, (uint32_t)vendor.size);
    if ((false == buf_append(p_out, p_length, FLAC_VC_LENGTH_SIZE)) || (false == buf_append(p_out, vendor.p_data, vendor.size)))
    {
        goto cleanup;
    }
    le_write_u32(p_length, count);
    if (false == buf_append(p_out, p_length, FLAC_VC_LENGTH_SIZE))
    {
        goto cleanup;
    }
    ok = buf_append(p_out, comments.p_data, comments.size);

cleanup:
    mem_free(p_length);
    buf_free(&comments);
    span_free(&vendor_utf8);

    return ok;
}

static bool flac_append_u32(byte_buffer_t * p_out, uint32_t value)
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

static bool flac_append_prefixed(byte_buffer_t * p_out, const byte_span_t * p_field)
{
    bool ok = false;

    ok = flac_append_u32(p_out, (uint32_t)p_field->size);
    ok = ok && buf_append(p_out, p_field->p_data, p_field->size);

    return ok;
}

static bool flac_build_picture_block(const wchar_t * p_image_path, byte_buffer_t * p_out)
{
    bool ok = false;
    byte_span_t image = { 0 };
    byte_span_t mime_utf8 = { 0 };
    byte_span_t empty = { 0 };
    image_info_t info = { 0 };

    if (false == file_read_whole(p_image_path, FLAC_COVER_FILE_MAX, &image))
    {
        con_write_line(L"Error: could not read the cover image file (it must exist and be at most 32 MB).");
        goto cleanup;
    }
    if (false == image_probe(&image, &info))
    {
        con_write_line(L"Error: the cover image must be a JPEG or PNG file.");
        goto cleanup;
    }
    if (false == wide_to_utf8(info.p_mime_type, &mime_utf8))
    {
        goto cleanup;
    }
    ok = flac_append_u32(p_out, FLAC_PICTURE_FRONT_COVER);
    ok = ok && flac_append_prefixed(p_out, &mime_utf8);
    ok = ok && flac_append_prefixed(p_out, &empty);
    ok = ok && flac_append_u32(p_out, info.width);
    ok = ok && flac_append_u32(p_out, info.height);
    ok = ok && flac_append_u32(p_out, info.bits_per_pixel);
    ok = ok && flac_append_u32(p_out, 0u);
    ok = ok && flac_append_prefixed(p_out, &image);

cleanup:
    span_free(&image);
    span_free(&mime_utf8);

    return ok;
}

static const edit_item_t * flac_find_cover_item(const edit_request_t * p_request)
{
    const edit_item_t * p_found = NULL;
    uint32_t index = 0u;

    for (index = 0u; index < p_request->count; index++)
    {
        if (META_KIND_IMAGE == p_request->p_items[index].p_key->kind)
        {
            p_found = &p_request->p_items[index];
        }
    }

    return p_found;
}

static bool flac_request_has_comment_edits(const edit_request_t * p_request)
{
    bool has = false;
    uint32_t index = 0u;

    for (index = 0u; index < p_request->count; index++)
    {
        if (NULL != p_request->p_items[index].p_key->p_vorbis_field)
        {
            has = true;
            goto cleanup;
        }
    }

cleanup:

    return has;
}

static bool flac_block_is_front_cover(const flac_block_t * p_block)
{
    bool front = false;
    flac_picture_t picture = { 0 };

    if (FLAC_BLOCK_PICTURE == p_block->type)
    {
        front = ((true == flac_parse_picture(&p_block->payload, &picture)) && (FLAC_PICTURE_FRONT_COVER == picture.type));
    }

    return front;
}

static bool flac_append_block(byte_buffer_t * p_out, uint8_t type, const byte_span_t * p_payload)
{
    bool ok = false;
    uint8_t * p_header = NULL;

    if (FLAC_BLOCK_SIZE_MAX < p_payload->size)
    {
        con_write_line(L"Error: a metadata block would exceed the FLAC 16 MB block limit.");
        goto cleanup;
    }
    p_header = (uint8_t *)mem_alloc(FLAC_BLOCK_HEADER_SIZE);
    if (NULL == p_header)
    {
        goto cleanup;
    }
    p_header[0] = type;
    be_write_u24(&p_header[1], (uint32_t)p_payload->size);
    if (false == buf_append(p_out, p_header, FLAC_BLOCK_HEADER_SIZE))
    {
        goto cleanup;
    }
    ok = buf_append(p_out, p_payload->p_data, p_payload->size);

cleanup:
    mem_free(p_header);

    return ok;
}

typedef struct
{
    const flac_meta_t * p_meta;
    const edit_request_t * p_request;
    byte_buffer_t * p_out;
    bool comment_written;
} flac_rebuild_t;

static bool flac_emit_comment_block(flac_rebuild_t * p_rebuild, const byte_span_t * p_old)
{
    bool ok = false;
    byte_buffer_t comment = { 0 };
    byte_span_t span = { 0 };

    if (false == buf_init(&comment, 0u))
    {
        goto cleanup;
    }
    if (false == flac_build_comment_block(p_old, p_rebuild->p_request, &comment))
    {
        goto cleanup;
    }
    span.p_data = comment.p_data;
    span.size = comment.size;
    ok = flac_append_block(p_rebuild->p_out, FLAC_BLOCK_VORBIS_COMMENT, &span);
    p_rebuild->comment_written = true;

cleanup:
    buf_free(&comment);

    return ok;
}

static bool flac_emit_cover_block(flac_rebuild_t * p_rebuild, const edit_item_t * p_cover)
{
    bool ok = false;
    byte_buffer_t picture = { 0 };
    byte_span_t span = { 0 };

    if ((NULL == p_cover) || (true == p_cover->remove))
    {
        ok = true;
        goto cleanup;
    }
    if (false == buf_init(&picture, 0u))
    {
        goto cleanup;
    }
    if (false == flac_build_picture_block(p_cover->p_value, &picture))
    {
        goto cleanup;
    }
    span.p_data = picture.p_data;
    span.size = picture.size;
    ok = flac_append_block(p_rebuild->p_out, FLAC_BLOCK_PICTURE, &span);

cleanup:
    buf_free(&picture);

    return ok;
}

static bool flac_build_blocks(flac_rebuild_t * p_rebuild)
{
    bool ok = false;
    uint32_t index = 0u;
    const flac_block_t * p_block = NULL;
    const edit_item_t * p_cover = NULL;
    bool edit_comments = false;

    p_cover = flac_find_cover_item(p_rebuild->p_request);
    edit_comments = flac_request_has_comment_edits(p_rebuild->p_request);
    for (index = 0u; index < p_rebuild->p_meta->count; index++)
    {
        p_block = &p_rebuild->p_meta->p_blocks[index];
        if (FLAC_BLOCK_PADDING == p_block->type)
        {
            continue;
        }
        if ((FLAC_BLOCK_VORBIS_COMMENT == p_block->type) && (true == edit_comments))
        {
            if (true == p_rebuild->comment_written)
            {
                continue;
            }
            if (false == flac_emit_comment_block(p_rebuild, &p_block->payload))
            {
                goto cleanup;
            }
            continue;
        }
        if ((NULL != p_cover) && (true == flac_block_is_front_cover(p_block)))
        {
            continue;
        }
        if (false == flac_append_block(p_rebuild->p_out, p_block->type, &p_block->payload))
        {
            goto cleanup;
        }
        if ((0u == index) && (true == edit_comments) && (NULL == flac_find_block(p_rebuild->p_meta, FLAC_BLOCK_VORBIS_COMMENT)))
        {
            if (false == flac_emit_comment_block(p_rebuild, NULL))
            {
                goto cleanup;
            }
        }
    }
    if (false == flac_emit_cover_block(p_rebuild, p_cover))
    {
        goto cleanup;
    }
    ok = true;

cleanup:

    return ok;
}

static bool flac_append_padding(byte_buffer_t * p_out, uint64_t total_size)
{
    bool ok = false;
    byte_span_t zeros = { 0 };

    if (0u == total_size)
    {
        ok = true;
        goto cleanup;
    }
    if (FLAC_BLOCK_HEADER_SIZE > total_size)
    {
        goto cleanup;
    }
    if (FLAC_BLOCK_HEADER_SIZE < total_size)
    {
        if (false == span_alloc(&zeros, total_size - FLAC_BLOCK_HEADER_SIZE))
        {
            goto cleanup;
        }
    }
    ok = flac_append_block(p_out, FLAC_BLOCK_PADDING, &zeros);

cleanup:
    span_free(&zeros);

    return ok;
}

static void flac_mark_last_block(byte_buffer_t * p_blocks)
{
    uint64_t offset = 0u;
    uint64_t last_header = 0u;
    uint32_t length = 0u;

    while ((offset + FLAC_BLOCK_HEADER_SIZE) <= p_blocks->size)
    {
        last_header = offset;
        length = be_read_u24(&p_blocks->p_data[offset + 1u]);
        offset += FLAC_BLOCK_HEADER_SIZE + length;
    }
    p_blocks->p_data[last_header] |= FLAC_BLOCK_LAST_FLAG;
}

typedef struct
{
    file_t * p_file;
    const flac_meta_t * p_meta;
    byte_buffer_t * p_blocks;
    bool in_place;
    uint64_t padding;
} flac_plan_t;

static void flac_make_plan(flac_plan_t * p_plan)
{
    uint64_t old_region = 0u;
    uint64_t leftover = 0u;

    old_region = p_plan->p_meta->frames_offset - p_plan->p_meta->marker_offset - FLAC_MARKER_SIZE;
    p_plan->in_place = false;
    p_plan->padding = FLAC_PADDING_RESERVE;
    if (p_plan->p_blocks->size <= old_region)
    {
        leftover = old_region - p_plan->p_blocks->size;
        if ((0u == leftover) || (FLAC_BLOCK_HEADER_SIZE <= leftover))
        {
            p_plan->in_place = true;
            p_plan->padding = leftover;
        }
    }
}

static bool flac_write_in_place(const wchar_t * p_path, const flac_plan_t * p_plan)
{
    bool ok = false;
    file_t rw_file = { 0 };
    byte_span_t span = { 0 };
    bool opened = false;

    rw_file.h_file = INVALID_HANDLE_VALUE;
    if (false == file_open(p_path, true, &rw_file))
    {
        con_write_line(L"Error: could not open the file for writing.");
        goto cleanup;
    }
    opened = true;
    span.p_data = p_plan->p_blocks->p_data;
    span.size = p_plan->p_blocks->size;
    if (false == file_write_at(&rw_file, p_plan->p_meta->marker_offset + FLAC_MARKER_SIZE, &span))
    {
        con_write_line(L"Error: failed to write the metadata blocks.");
        goto cleanup;
    }
    ok = true;

cleanup:
    if (true == opened)
    {
        file_close(&rw_file);
    }

    return ok;
}

static bool flac_write_rewrite(const flac_plan_t * p_plan, const wchar_t * p_temp_path)
{
    bool ok = false;
    file_t temp_file = { 0 };
    file_copy_t copy = { 0 };
    byte_span_t span = { 0 };

    temp_file.h_file = INVALID_HANDLE_VALUE;
    if (false == file_create(p_temp_path, &temp_file))
    {
        con_write_line(L"Error: could not create the temporary output file.");
        goto cleanup;
    }
    copy.p_source = p_plan->p_file;
    copy.p_target = &temp_file;
    if (false == file_copy_range(&copy, 0u, p_plan->p_meta->marker_offset + FLAC_MARKER_SIZE))
    {
        goto cleanup;
    }
    span.p_data = p_plan->p_blocks->p_data;
    span.size = p_plan->p_blocks->size;
    if (false == file_append(&temp_file, &span))
    {
        goto cleanup;
    }
    if (false == file_copy_range(&copy, p_plan->p_meta->frames_offset, p_plan->p_file->size - p_plan->p_meta->frames_offset))
    {
        goto cleanup;
    }
    ok = true;

cleanup:
    file_close(&temp_file);

    return ok;
}

static bool flac_commit(const wchar_t * p_path, const edit_request_t * p_request, flac_plan_t * p_plan)
{
    bool ok = false;
    wchar_t * p_temp_path = NULL;
    bool temp_created = false;

    if (false == flac_append_padding(p_plan->p_blocks, p_plan->padding))
    {
        goto cleanup;
    }
    flac_mark_last_block(p_plan->p_blocks);
    if (true == p_plan->in_place)
    {
        file_close(p_plan->p_file);
        if ((true == p_request->keep_backup) && (false == file_make_backup(p_path)))
        {
            con_write_line(L"Error: could not create the backup copy.");
            goto cleanup;
        }
        if (false == flac_write_in_place(p_path, p_plan))
        {
            goto cleanup;
        }
        con_write(L"Updated in place: metadata blocks rewritten (");
        con_write_u64(p_plan->padding);
        con_write_line(L" bytes of padding remain).");
        ok = true;
        goto cleanup;
    }
    p_temp_path = str_concat(p_path, L".vmtmp");
    if (NULL == p_temp_path)
    {
        goto cleanup;
    }
    temp_created = true;
    if (false == flac_write_rewrite(p_plan, p_temp_path))
    {
        goto cleanup;
    }
    file_close(p_plan->p_file);
    if (false == file_replace(p_temp_path, p_path, p_request->keep_backup))
    {
        con_write_line(L"Error: could not replace the original file.");
        goto cleanup;
    }
    temp_created = false;
    con_write(L"Updated: file rewritten with new metadata blocks; ");
    con_write_u64(p_plan->padding);
    con_write_line(L" bytes of padding reserved so later edits can be applied in place.");
    ok = true;

cleanup:
    if (true == temp_created)
    {
        DeleteFileW(p_temp_path);
    }
    mem_free(p_temp_path);

    return ok;
}

bool flac_edit(const wchar_t * p_path, const edit_request_t * p_request)
{
    bool ok = false;
    file_t input_file = { 0 };
    flac_meta_t meta = { 0 };
    byte_buffer_t blocks = { 0 };
    flac_rebuild_t rebuild = { 0 };
    flac_plan_t plan = { 0 };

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
    if (false == flac_load_meta(&input_file, &meta))
    {
        con_write_line(L"Error: could not parse the FLAC metadata blocks.");
        goto cleanup;
    }
    if ((0u == meta.count) || (FLAC_BLOCK_STREAMINFO != meta.p_blocks[0].type))
    {
        con_write_line(L"Error: the first metadata block is not STREAMINFO; refusing to edit.");
        goto cleanup;
    }
    if (false == buf_init(&blocks, 0u))
    {
        goto cleanup;
    }
    rebuild.p_meta = &meta;
    rebuild.p_request = p_request;
    rebuild.p_out = &blocks;
    if (false == flac_build_blocks(&rebuild))
    {
        con_write_line(L"Error: failed to build the new metadata blocks.");
        goto cleanup;
    }
    plan.p_file = &input_file;
    plan.p_meta = &meta;
    plan.p_blocks = &blocks;
    flac_make_plan(&plan);
    if (true == p_request->dry_run)
    {
        con_write(L"Dry run: metadata blocks ");
        con_write_u64(meta.frames_offset - meta.marker_offset - FLAC_MARKER_SIZE);
        con_write(L" -> ");
        con_write_u64(blocks.size);
        con_write((true == plan.in_place) ? L" bytes; in place (" : L" bytes; full rewrite (");
        con_write_u64(plan.padding);
        con_write_line((true == plan.in_place) ? L" bytes of padding remain)." : L" bytes of padding reserved).");
        ok = true;
        goto cleanup;
    }
    ok = flac_commit(p_path, p_request, &plan);

cleanup:
    file_close(&input_file);
    buf_free(&blocks);
    flac_meta_free(&meta);

    return ok;
}

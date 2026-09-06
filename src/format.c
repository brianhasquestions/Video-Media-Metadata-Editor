#include "format.h"
#include "mp4.h"
#include "avi.h"
#include "mkv.h"
#include "wave.h"
#include "flac.h"

#define FORMAT_PROBE_SIZE (12u)
#define FORMAT_DEEP_PROBE_SIZE (400u)
#define FORMAT_MIN_PROBE_SIZE (4u)
#define FORMAT_BOX_TYPE_OFFSET (4u)
#define FORMAT_RIFF_TYPE_OFFSET (8u)
#define FORMAT_RIFF_HEADER_SIZE (12u)
#define FORMAT_ID3_HEADER_SIZE (10u)
#define FORMAT_ID3_MAGIC_SIZE (3u)
#define FORMAT_ID3_FLAGS_OFFSET (5u)
#define FORMAT_ID3_SIZE_OFFSET (6u)
#define FORMAT_ID3_SYNCSAFE_BYTES (4u)
#define FORMAT_ID3_FOOTER_FLAG (0x10u)
#define FORMAT_ID3_SYNCSAFE_BITS (7u)
#define FORMAT_ID3_SYNCSAFE_MASK (0x7Fu)
#define FORMAT_ID3_SCAN_MAX (268435456u)
#define FORMAT_TS_PROBE_PACKETS (3u)
#define FORMAT_ID_RIFF MAKE_FOURCC('R', 'I', 'F', 'F')
#define FORMAT_ID_RF64 MAKE_FOURCC('R', 'F', '6', '4')
#define FORMAT_ID_AVI MAKE_FOURCC('A', 'V', 'I', ' ')
#define FORMAT_ID_WAVE MAKE_FOURCC('W', 'A', 'V', 'E')
#define FORMAT_ID_WEBP MAKE_FOURCC('W', 'E', 'B', 'P')
#define FORMAT_ID_OGG MAKE_FOURCC('O', 'g', 'g', 'S')
#define FORMAT_ID_FLAC MAKE_FOURCC('f', 'L', 'a', 'C')
#define FORMAT_EBML_MAGIC (0x1A45DFA3u)
#define FORMAT_MPEG_PS_MAGIC (0x000001BAu)
#define FORMAT_TS_SYNC_BYTE (0x47u)
#define FORMAT_TS_PACKET_SIZE (188u)

static const uint32_t g_mp4_top_types[] =
{
    MAKE_FOURCC('f', 't', 'y', 'p'), MAKE_FOURCC('s', 't', 'y', 'p'), MAKE_FOURCC('m', 'o', 'o', 'v'),
    MAKE_FOURCC('m', 'd', 'a', 't'), MAKE_FOURCC('f', 'r', 'e', 'e'), MAKE_FOURCC('s', 'k', 'i', 'p'),
    MAKE_FOURCC('w', 'i', 'd', 'e'),
};

static const format_ops_t g_format_ops[] =
{
    { FORMAT_MP4,  META_FORMAT_MP4,  L"MP4/MOV (ISO Base Media)", L"mp4",  L"Box tree (ISO Base Media):",   mp4_build_tree,  mp4_read_tags,  mp4_edit  },
    { FORMAT_AVI,  META_FORMAT_AVI,  L"AVI (RIFF)",               L"avi",  L"Chunk tree (RIFF/AVI):",       avi_build_tree,  avi_read_tags,  avi_edit  },
    { FORMAT_MKV,  META_FORMAT_MKV,  L"Matroska/WebM (EBML)",     L"mkv",  L"Element tree (EBML/Matroska):", mkv_build_tree, mkv_read_tags,  mkv_edit  },
    { FORMAT_WAVE, META_FORMAT_WAVE, L"WAVE (RIFF)",              L"wave", L"Chunk tree (RIFF/WAVE):",      wave_build_tree, wave_read_tags, wave_edit },
    { FORMAT_FLAC, META_FORMAT_FLAC, L"FLAC",                     L"flac", L"Metadata blocks (FLAC):",      flac_build_tree, flac_read_tags, flac_edit },
};

static const uint8_t g_flv_magic[] = { 'F', 'L', 'V', 0x01u };
static const uint8_t g_id3_magic[FORMAT_ID3_MAGIC_SIZE] = { 'I', 'D', '3' };

static bool format_bytes_match(const byte_span_t * p_probe, const uint8_t * p_pattern, uint64_t count)
{
    bool match = false;
    uint64_t index = 0u;

    if (p_probe->size < count)
    {
        goto cleanup;
    }
    for (index = 0u; index < count; index++)
    {
        if (p_probe->p_data[index] != p_pattern[index])
        {
            goto cleanup;
        }
    }
    match = true;

cleanup:

    return match;
}

uint64_t format_id3v2_size(file_t * p_file)
{
    uint64_t skip = 0u;
    uint64_t tag_size = 0u;
    uint32_t index = 0u;
    byte_span_t header = { 0 };

    if ((NULL == p_file) || (FORMAT_ID3_HEADER_SIZE > p_file->size))
    {
        goto cleanup;
    }
    if (false == span_alloc(&header, FORMAT_ID3_HEADER_SIZE))
    {
        goto cleanup;
    }
    if (false == file_read_at(p_file, 0u, &header))
    {
        goto cleanup;
    }
    if (false == format_bytes_match(&header, g_id3_magic, FORMAT_ID3_MAGIC_SIZE))
    {
        goto cleanup;
    }
    for (index = 0u; index < FORMAT_ID3_SYNCSAFE_BYTES; index++)
    {
        tag_size = (tag_size << FORMAT_ID3_SYNCSAFE_BITS) | (uint64_t)(header.p_data[FORMAT_ID3_SIZE_OFFSET + index] & FORMAT_ID3_SYNCSAFE_MASK);
    }
    skip = FORMAT_ID3_HEADER_SIZE + tag_size;
    if (0u != (header.p_data[FORMAT_ID3_FLAGS_OFFSET] & FORMAT_ID3_FOOTER_FLAG))
    {
        skip += FORMAT_ID3_HEADER_SIZE;
    }

cleanup:
    span_free(&header);

    return skip;
}

static bool format_flac_after_id3(file_t * p_file)
{
    bool is_flac = false;
    byte_span_t marker = { 0 };
    uint64_t skip = 0u;

    skip = format_id3v2_size(p_file);
    if ((0u == skip) || (FORMAT_ID3_SCAN_MAX < skip) || ((skip + U32_SIZE) > p_file->size))
    {
        goto cleanup;
    }
    if (false == span_alloc(&marker, U32_SIZE))
    {
        goto cleanup;
    }
    if (false == file_read_at(p_file, skip, &marker))
    {
        goto cleanup;
    }
    is_flac = (FORMAT_ID_FLAC == le_read_u32(marker.p_data));

cleanup:
    span_free(&marker);

    return is_flac;
}

media_format_t format_detect(file_t * p_file)
{
    media_format_t format = FORMAT_UNKNOWN;
    byte_span_t probe = { 0 };
    uint32_t box_type = 0u;
    uint32_t riff_type = 0u;
    uint32_t index = 0u;

    if ((NULL == p_file) || (FORMAT_PROBE_SIZE > p_file->size))
    {
        goto cleanup;
    }
    if (false == span_alloc(&probe, FORMAT_PROBE_SIZE))
    {
        goto cleanup;
    }
    if (false == file_read_at(p_file, 0u, &probe))
    {
        goto cleanup;
    }
    if (FORMAT_ID_RIFF == le_read_u32(probe.p_data))
    {
        riff_type = le_read_u32(&probe.p_data[FORMAT_RIFF_TYPE_OFFSET]);
        if (FORMAT_ID_AVI == riff_type)
        {
            format = FORMAT_AVI;
        }
        else if (FORMAT_ID_WAVE == riff_type)
        {
            format = FORMAT_WAVE;
        }
        else
        {
            format = FORMAT_UNKNOWN;
        }
        goto cleanup;
    }
    if (FORMAT_EBML_MAGIC == be_read_u32(probe.p_data))
    {
        format = FORMAT_MKV;
        goto cleanup;
    }
    if (FORMAT_ID_FLAC == le_read_u32(probe.p_data))
    {
        format = FORMAT_FLAC;
        goto cleanup;
    }
    if (true == format_flac_after_id3(p_file))
    {
        format = FORMAT_FLAC;
        goto cleanup;
    }
    box_type = le_read_u32(&probe.p_data[FORMAT_BOX_TYPE_OFFSET]);
    for (index = 0u; index < (uint32_t)(sizeof(g_mp4_top_types) / sizeof(g_mp4_top_types[0])); index++)
    {
        if (box_type == g_mp4_top_types[index])
        {
            format = FORMAT_MP4;
            goto cleanup;
        }
    }

cleanup:
    span_free(&probe);

    return format;
}

const format_ops_t * format_ops(media_format_t format)
{
    const format_ops_t * p_ops = NULL;
    uint32_t index = 0u;

    for (index = 0u; index < (uint32_t)(sizeof(g_format_ops) / sizeof(g_format_ops[0])); index++)
    {
        if (format == g_format_ops[index].format)
        {
            p_ops = &g_format_ops[index];
            goto cleanup;
        }
    }

cleanup:

    return p_ops;
}

const wchar_t * format_display_name(media_format_t format)
{
    const wchar_t * p_name = NULL;
    const format_ops_t * p_ops = NULL;

    p_ops = format_ops(format);
    p_name = (NULL != p_ops) ? p_ops->p_display_name : L"Unknown";

    return p_name;
}

const wchar_t * format_supported_list(void)
{
    return L"MP4/MOV/M4A, AVI, MKV/WebM, WAVE, FLAC";
}

static const uint8_t g_asf_guid[] =
{
    0x30u, 0x26u, 0xB2u, 0x75u, 0x8Eu, 0x66u, 0xCFu, 0x11u,
    0xA6u, 0xD9u, 0x00u, 0xAAu, 0x00u, 0x62u, 0xCEu, 0x6Cu,
};

static bool format_is_transport_stream(const byte_span_t * p_probe)
{
    bool is_ts = false;
    uint32_t packet = 0u;

    if (p_probe->size <= (FORMAT_TS_PROBE_PACKETS * FORMAT_TS_PACKET_SIZE))
    {
        goto cleanup;
    }
    for (packet = 0u; packet < FORMAT_TS_PROBE_PACKETS; packet++)
    {
        if (FORMAT_TS_SYNC_BYTE != p_probe->p_data[packet * FORMAT_TS_PACKET_SIZE])
        {
            goto cleanup;
        }
    }
    is_ts = true;

cleanup:

    return is_ts;
}

const wchar_t * format_unsupported_name(file_t * p_file)
{
    const wchar_t * p_name = NULL;
    byte_span_t probe = { 0 };
    uint64_t probe_size = 0u;
    uint32_t riff_type = 0u;

    if (NULL == p_file)
    {
        goto cleanup;
    }
    probe_size = (FORMAT_DEEP_PROBE_SIZE > p_file->size) ? p_file->size : FORMAT_DEEP_PROBE_SIZE;
    if (FORMAT_MIN_PROBE_SIZE > probe_size)
    {
        goto cleanup;
    }
    if (false == span_alloc(&probe, probe_size))
    {
        goto cleanup;
    }
    if (false == file_read_at(p_file, 0u, &probe))
    {
        goto cleanup;
    }
    if (true == format_bytes_match(&probe, g_flv_magic, sizeof(g_flv_magic)))
    {
        p_name = L"FLV (Flash Video)";
        goto cleanup;
    }
    if (FORMAT_MPEG_PS_MAGIC == be_read_u32(probe.p_data))
    {
        p_name = L"MPEG program stream";
        goto cleanup;
    }
    if (true == format_is_transport_stream(&probe))
    {
        p_name = L"MPEG transport stream";
        goto cleanup;
    }
    if (true == format_bytes_match(&probe, g_asf_guid, sizeof(g_asf_guid)))
    {
        p_name = L"ASF/WMV (Windows Media)";
        goto cleanup;
    }
    if (FORMAT_ID_OGG == le_read_u32(probe.p_data))
    {
        p_name = L"Ogg";
        goto cleanup;
    }
    if (true == format_bytes_match(&probe, g_id3_magic, FORMAT_ID3_MAGIC_SIZE))
    {
        p_name = L"MP3 audio (ID3 tagged)";
        goto cleanup;
    }
    if ((FORMAT_ID_RF64 == le_read_u32(probe.p_data)) && (FORMAT_RIFF_HEADER_SIZE <= probe.size) && (FORMAT_ID_WAVE == le_read_u32(&probe.p_data[FORMAT_RIFF_TYPE_OFFSET])))
    {
        p_name = L"RF64 (64-bit WAVE) audio";
        goto cleanup;
    }
    if ((FORMAT_ID_RIFF == le_read_u32(probe.p_data)) && (FORMAT_RIFF_HEADER_SIZE <= probe.size))
    {
        riff_type = le_read_u32(&probe.p_data[FORMAT_RIFF_TYPE_OFFSET]);
        if (FORMAT_ID_WEBP == riff_type)
        {
            p_name = L"RIFF/WebP image";
        }
        else
        {
            p_name = L"RIFF (but not AVI or WAVE)";
        }
    }

cleanup:
    span_free(&probe);

    return p_name;
}

bool format_print_tree(file_t * p_file, const format_ops_t * p_ops)
{
    bool ok = false;
    doc_node_t * p_root = NULL;

    if ((NULL == p_file) || (NULL == p_ops))
    {
        goto cleanup;
    }
    p_root = doc_node_create(p_ops->p_tree_title);
    if (NULL == p_root)
    {
        goto cleanup;
    }
    ok = p_ops->build_tree(p_file, p_root);
    doc_print(p_root);

cleanup:
    doc_free(p_root);

    return ok;
}

bool format_check_request(const format_ops_t * p_ops, const edit_request_t * p_request)
{
    bool ok = false;
    uint32_t index = 0u;
    const edit_item_t * p_item = NULL;

    if ((NULL == p_ops) || (NULL == p_request))
    {
        goto cleanup;
    }
    for (index = 0u; index < p_request->count; index++)
    {
        p_item = &p_request->p_items[index];
        if (0u == (p_item->p_key->formats & p_ops->key_mask))
        {
            con_write(L"Error: the key \"");
            con_write(p_item->p_key->p_name);
            con_write(L"\" is not supported for ");
            con_write(p_ops->p_display_name);
            con_write(L" files (supported: ");
            meta_key_print_names(p_ops->key_mask);
            con_write_line(L").");
            goto cleanup;
        }
        if (false == meta_edit_validate(p_item))
        {
            goto cleanup;
        }
    }
    ok = true;

cleanup:

    return ok;
}

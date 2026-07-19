#include "format.h"

#define FORMAT_PROBE_SIZE (12u)
#define FORMAT_DEEP_PROBE_SIZE (400u)
#define FORMAT_ID_RIFF MAKE_FOURCC('R', 'I', 'F', 'F')
#define FORMAT_ID_AVI MAKE_FOURCC('A', 'V', 'I', ' ')
#define FORMAT_ID_WAVE MAKE_FOURCC('W', 'A', 'V', 'E')
#define FORMAT_ID_WEBP MAKE_FOURCC('W', 'E', 'B', 'P')
#define FORMAT_ID_OGG MAKE_FOURCC('O', 'g', 'g', 'S')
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

media_format_t format_detect(file_t * p_file)
{
    media_format_t format = FORMAT_UNKNOWN;
    byte_span_t probe = { 0 };
    uint32_t box_type = 0u;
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
    if ((FORMAT_ID_RIFF == le_read_u32(probe.p_data)) && (FORMAT_ID_AVI == le_read_u32(&probe.p_data[8])))
    {
        format = FORMAT_AVI;
        goto cleanup;
    }
    if (FORMAT_EBML_MAGIC == be_read_u32(probe.p_data))
    {
        format = FORMAT_MKV;
        goto cleanup;
    }
    box_type = le_read_u32(&probe.p_data[4]);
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

const wchar_t * format_display_name(media_format_t format)
{
    const wchar_t * p_name = NULL;

    if (FORMAT_MP4 == format)
    {
        p_name = L"MP4/MOV (ISO Base Media)";
    }
    else if (FORMAT_AVI == format)
    {
        p_name = L"AVI (RIFF)";
    }
    else if (FORMAT_MKV == format)
    {
        p_name = L"Matroska/WebM (EBML)";
    }
    else
    {
        p_name = L"Unknown";
    }

    return p_name;
}

static const uint8_t g_asf_guid[] =
{
    0x30u, 0x26u, 0xB2u, 0x75u, 0x8Eu, 0x66u, 0xCFu, 0x11u,
    0xA6u, 0xD9u, 0x00u, 0xAAu, 0x00u, 0x62u, 0xCEu, 0x6Cu,
};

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

const wchar_t * format_unsupported_name(file_t * p_file)
{
    static const uint8_t flv_magic[] = { 'F', 'L', 'V', 0x01u };
    static const uint8_t id3_magic[] = { 'I', 'D', '3' };
    const wchar_t * p_name = NULL;
    byte_span_t probe = { 0 };
    uint64_t probe_size = 0u;
    uint32_t riff_type = 0u;

    if (NULL == p_file)
    {
        goto cleanup;
    }
    probe_size = (p_file->size < FORMAT_DEEP_PROBE_SIZE) ? p_file->size : FORMAT_DEEP_PROBE_SIZE;
    if (4u > probe_size)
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
    if (true == format_bytes_match(&probe, flv_magic, sizeof(flv_magic)))
    {
        p_name = L"FLV (Flash Video)";
        goto cleanup;
    }
    if (FORMAT_MPEG_PS_MAGIC == be_read_u32(probe.p_data))
    {
        p_name = L"MPEG program stream";
        goto cleanup;
    }
    if ((probe.size > (2u * FORMAT_TS_PACKET_SIZE)) && (FORMAT_TS_SYNC_BYTE == probe.p_data[0]) && (FORMAT_TS_SYNC_BYTE == probe.p_data[FORMAT_TS_PACKET_SIZE]) && (FORMAT_TS_SYNC_BYTE == probe.p_data[2u * FORMAT_TS_PACKET_SIZE]))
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
    if (true == format_bytes_match(&probe, id3_magic, sizeof(id3_magic)))
    {
        p_name = L"MP3 audio (ID3 tagged)";
        goto cleanup;
    }
    if ((FORMAT_ID_RIFF == le_read_u32(probe.p_data)) && (12u <= probe.size))
    {
        riff_type = le_read_u32(&probe.p_data[8]);
        if (FORMAT_ID_WAVE == riff_type)
        {
            p_name = L"RIFF/WAVE audio";
        }
        else if (FORMAT_ID_WEBP == riff_type)
        {
            p_name = L"RIFF/WebP image";
        }
        else
        {
            p_name = L"RIFF (but not AVI)";
        }
    }

cleanup:
    span_free(&probe);

    return p_name;
}

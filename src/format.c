#include "format.h"

#define FORMAT_PROBE_SIZE (12u)
#define FORMAT_ID_RIFF MAKE_FOURCC('R', 'I', 'F', 'F')
#define FORMAT_ID_AVI MAKE_FOURCC('A', 'V', 'I', ' ')
#define FORMAT_EBML_MAGIC (0x1A45DFA3u)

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

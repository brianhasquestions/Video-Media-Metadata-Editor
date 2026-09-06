#include "avi.h"
#include "riff.h"

#define AVI_IDX1_ENTRY_SIZE (16u)
#define AVI_MICROSECONDS_PER_SECOND (1000000u)
#define AVI_FPS_SCALE (100u)
#define AVI_AVIH_MIN_SIZE (40u)
#define AVI_AVIH_FRAME_PERIOD_OFFSET (0u)
#define AVI_AVIH_FLAGS_OFFSET (12u)
#define AVI_AVIH_TOTAL_FRAMES_OFFSET (16u)
#define AVI_AVIH_STREAMS_OFFSET (24u)
#define AVI_AVIH_WIDTH_OFFSET (32u)
#define AVI_AVIH_HEIGHT_OFFSET (36u)
#define AVI_STRH_MIN_SIZE (36u)
#define AVI_STRH_TYPE_OFFSET (0u)
#define AVI_STRH_HANDLER_OFFSET (4u)
#define AVI_STRH_SCALE_OFFSET (20u)
#define AVI_STRH_RATE_OFFSET (24u)
#define AVI_STRH_LENGTH_OFFSET (32u)
#define AVI_STRF_VIDEO_MIN_SIZE (20u)
#define AVI_STRF_VIDEO_WIDTH_OFFSET (4u)
#define AVI_STRF_VIDEO_HEIGHT_OFFSET (8u)
#define AVI_STRF_VIDEO_BIT_COUNT_OFFSET (14u)
#define AVI_STRF_VIDEO_COMPRESSION_OFFSET (16u)
#define AVI_STRF_AUDIO_MIN_SIZE (16u)
#define AVI_STRF_AUDIO_FORMAT_OFFSET (0u)
#define AVI_STRF_AUDIO_CHANNELS_OFFSET (2u)
#define AVI_STRF_AUDIO_RATE_OFFSET (4u)
#define AVI_STRF_AUDIO_BITS_OFFSET (14u)
#define AVI_DMLH_MIN_SIZE (4u)

#define AVI_TYPE_AVI MAKE_FOURCC('A', 'V', 'I', ' ')
#define AVI_TYPE_MOVI MAKE_FOURCC('m', 'o', 'v', 'i')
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

    if (AVI_AVIH_MIN_SIZE > p_data->size)
    {
        return;
    }
    sb_text(&builder, L"frame rate: ");
    avi_sb_fps(&builder, AVI_MICROSECONDS_PER_SECOND, le_read_u32(&p_data->p_data[AVI_AVIH_FRAME_PERIOD_OFFSET]));
    sb_text(&builder, L" fps");
    riff_add_line(p_node, &builder);
    sb_text(&builder, L"total frames: ");
    sb_u64(&builder, le_read_u32(&p_data->p_data[AVI_AVIH_TOTAL_FRAMES_OFFSET]));
    riff_add_line(p_node, &builder);
    sb_text(&builder, L"streams: ");
    sb_u64(&builder, le_read_u32(&p_data->p_data[AVI_AVIH_STREAMS_OFFSET]));
    riff_add_line(p_node, &builder);
    sb_text(&builder, L"dimensions: ");
    sb_u64(&builder, le_read_u32(&p_data->p_data[AVI_AVIH_WIDTH_OFFSET]));
    sb_text(&builder, L" x ");
    sb_u64(&builder, le_read_u32(&p_data->p_data[AVI_AVIH_HEIGHT_OFFSET]));
    riff_add_line(p_node, &builder);
    sb_text(&builder, L"flags: ");
    sb_hex(&builder, le_read_u32(&p_data->p_data[AVI_AVIH_FLAGS_OFFSET]), PLATFORM_HEX_DIGITS_U32);
    riff_add_line(p_node, &builder);
}

static void avi_add_strh(riff_ctx_t * p_ctx, doc_node_t * p_node, const byte_span_t * p_data)
{
    str_builder_t builder = { 0 };
    uint32_t scale = 0u;
    uint32_t rate = 0u;

    if (AVI_STRH_MIN_SIZE > p_data->size)
    {
        return;
    }
    p_ctx->stream_type = le_read_u32(&p_data->p_data[AVI_STRH_TYPE_OFFSET]);
    scale = le_read_u32(&p_data->p_data[AVI_STRH_SCALE_OFFSET]);
    rate = le_read_u32(&p_data->p_data[AVI_STRH_RATE_OFFSET]);
    sb_text(&builder, L"stream type: ");
    sb_fourcc(&builder, p_ctx->stream_type);
    riff_add_line(p_node, &builder);
    sb_text(&builder, L"handler: ");
    sb_fourcc(&builder, le_read_u32(&p_data->p_data[AVI_STRH_HANDLER_OFFSET]));
    riff_add_line(p_node, &builder);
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
    riff_add_line(p_node, &builder);
    sb_text(&builder, L"length: ");
    sb_u64(&builder, le_read_u32(&p_data->p_data[AVI_STRH_LENGTH_OFFSET]));
    sb_text(&builder, L" units");
    riff_add_line(p_node, &builder);
}

static void avi_add_strf_video(doc_node_t * p_node, const byte_span_t * p_data)
{
    str_builder_t builder = { 0 };

    if (AVI_STRF_VIDEO_MIN_SIZE > p_data->size)
    {
        return;
    }
    sb_text(&builder, L"dimensions: ");
    sb_u64(&builder, le_read_u32(&p_data->p_data[AVI_STRF_VIDEO_WIDTH_OFFSET]));
    sb_text(&builder, L" x ");
    sb_u64(&builder, le_read_u32(&p_data->p_data[AVI_STRF_VIDEO_HEIGHT_OFFSET]));
    riff_add_line(p_node, &builder);
    sb_text(&builder, L"bit depth: ");
    sb_u64(&builder, le_read_u16(&p_data->p_data[AVI_STRF_VIDEO_BIT_COUNT_OFFSET]));
    riff_add_line(p_node, &builder);
    sb_text(&builder, L"compression: ");
    sb_fourcc(&builder, le_read_u32(&p_data->p_data[AVI_STRF_VIDEO_COMPRESSION_OFFSET]));
    riff_add_line(p_node, &builder);
}

static void avi_add_strf_audio(doc_node_t * p_node, const byte_span_t * p_data)
{
    str_builder_t builder = { 0 };
    uint16_t format_tag = 0u;
    const wchar_t * p_format_name = NULL;

    if (AVI_STRF_AUDIO_MIN_SIZE > p_data->size)
    {
        return;
    }
    format_tag = le_read_u16(&p_data->p_data[AVI_STRF_AUDIO_FORMAT_OFFSET]);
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
    sb_hex(&builder, format_tag, PLATFORM_HEX_DIGITS_U16);
    if (NULL != p_format_name)
    {
        sb_text(&builder, L" (");
        sb_text(&builder, p_format_name);
        sb_text(&builder, L")");
    }
    riff_add_line(p_node, &builder);
    sb_text(&builder, L"channels: ");
    sb_u64(&builder, le_read_u16(&p_data->p_data[AVI_STRF_AUDIO_CHANNELS_OFFSET]));
    riff_add_line(p_node, &builder);
    sb_text(&builder, L"sample rate: ");
    sb_u64(&builder, le_read_u32(&p_data->p_data[AVI_STRF_AUDIO_RATE_OFFSET]));
    sb_text(&builder, L" Hz");
    riff_add_line(p_node, &builder);
    sb_text(&builder, L"bits/sample: ");
    sb_u64(&builder, le_read_u16(&p_data->p_data[AVI_STRF_AUDIO_BITS_OFFSET]));
    riff_add_line(p_node, &builder);
}

static void avi_add_detail(riff_ctx_t * p_ctx, const riff_chunk_t * p_chunk, doc_node_t * p_node)
{
    str_builder_t builder = { 0 };
    byte_span_t data = { 0 };
    bool wanted = false;

    wanted = ((AVI_ID_AVIH == p_chunk->chunk_id) || (AVI_ID_STRH == p_chunk->chunk_id) || (AVI_ID_STRF == p_chunk->chunk_id) || (AVI_ID_DMLH == p_chunk->chunk_id) || (RIFF_TYPE_INFO == p_ctx->parent_type));
    if (AVI_ID_IDX1 == p_chunk->chunk_id)
    {
        sb_text(&builder, L"index entries: ");
        sb_u64(&builder, (p_chunk->end - p_chunk->payload_offset) / AVI_IDX1_ENTRY_SIZE);
        riff_add_line(p_node, &builder);
    }
    if (false == wanted)
    {
        return;
    }
    if (false == riff_read_chunk_data(p_ctx->p_file, p_chunk, &data))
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
        if (AVI_DMLH_MIN_SIZE <= data.size)
        {
            sb_text(&builder, L"total frames (odml): ");
            sb_u64(&builder, le_read_u32(data.p_data));
            riff_add_line(p_node, &builder);
        }
    }
    else
    {
        riff_add_info_value(p_chunk, p_node, &data);
    }
    span_free(&data);
}

bool avi_build_tree(file_t * p_file, doc_node_t * p_parent)
{
    bool ok = false;
    riff_ctx_t ctx = { 0 };
    riff_range_t range = { 0 };

    if ((NULL == p_file) || (NULL == p_parent))
    {
        goto cleanup;
    }
    ctx.p_file = p_file;
    ctx.detail = avi_add_detail;
    ctx.skip_list_type = AVI_TYPE_MOVI;
    range.start = 0u;
    range.end = p_file->size;
    range.parent_type = 0u;
    ok = riff_walk(&ctx, &range, p_parent);

cleanup:

    return ok;
}

bool avi_read_tags(file_t * p_file, tag_set_t * p_tags)
{
    bool ok = false;

    ok = riff_read_tags(p_file, AVI_TYPE_AVI, p_tags);

    return ok;
}

bool avi_edit(const wchar_t * p_path, const edit_request_t * p_request)
{
    bool ok = false;

    ok = riff_edit(p_path, AVI_TYPE_AVI, p_request);

    return ok;
}

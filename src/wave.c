#include "wave.h"
#include "riff.h"

#define WAVE_TYPE_WAVE MAKE_FOURCC('W', 'A', 'V', 'E')
#define WAVE_TYPE_ADTL MAKE_FOURCC('a', 'd', 't', 'l')
#define WAVE_ID_FMT MAKE_FOURCC('f', 'm', 't', ' ')
#define WAVE_ID_DATA MAKE_FOURCC('d', 'a', 't', 'a')
#define WAVE_ID_FACT MAKE_FOURCC('f', 'a', 'c', 't')
#define WAVE_ID_BEXT MAKE_FOURCC('b', 'e', 'x', 't')
#define WAVE_ID_CUE MAKE_FOURCC('c', 'u', 'e', ' ')
#define WAVE_ID_ID3 MAKE_FOURCC('i', 'd', '3', ' ')
#define WAVE_ID_LABL MAKE_FOURCC('l', 'a', 'b', 'l')
#define WAVE_ID_NOTE MAKE_FOURCC('n', 'o', 't', 'e')

#define WAVE_FORMAT_PCM (0x0001u)
#define WAVE_FORMAT_ADPCM (0x0002u)
#define WAVE_FORMAT_IEEE_FLOAT (0x0003u)
#define WAVE_FORMAT_ALAW (0x0006u)
#define WAVE_FORMAT_MULAW (0x0007u)
#define WAVE_FORMAT_MPEGLAYER3 (0x0055u)
#define WAVE_FORMAT_EXTENSIBLE (0xFFFEu)
#define WAVE_FMT_MIN_SIZE (16u)
#define WAVE_FMT_EXTENSIBLE_SIZE (40u)
#define WAVE_FMT_TAG_OFFSET (0u)
#define WAVE_FMT_CHANNELS_OFFSET (2u)
#define WAVE_FMT_SAMPLE_RATE_OFFSET (4u)
#define WAVE_FMT_BYTE_RATE_OFFSET (8u)
#define WAVE_FMT_BLOCK_ALIGN_OFFSET (12u)
#define WAVE_FMT_BITS_OFFSET (14u)
#define WAVE_FMT_CHANNEL_MASK_OFFSET (20u)
#define WAVE_FMT_SUBFORMAT_OFFSET (24u)
#define WAVE_FACT_MIN_SIZE (4u)
#define WAVE_BEXT_DESCRIPTION_SIZE (256u)
#define WAVE_BEXT_ORIGINATOR_SIZE (32u)
#define WAVE_BEXT_ORIGINATOR_REF_SIZE (32u)
#define WAVE_BEXT_DATE_SIZE (10u)
#define WAVE_BEXT_TIME_SIZE (8u)
#define WAVE_CUE_ID_SIZE (4u)

static const wchar_t * wave_format_name(uint16_t format_tag)
{
    const wchar_t * p_name = NULL;

    if (WAVE_FORMAT_PCM == format_tag)
    {
        p_name = L"PCM";
    }
    else if (WAVE_FORMAT_ADPCM == format_tag)
    {
        p_name = L"MS ADPCM";
    }
    else if (WAVE_FORMAT_IEEE_FLOAT == format_tag)
    {
        p_name = L"IEEE float";
    }
    else if (WAVE_FORMAT_ALAW == format_tag)
    {
        p_name = L"A-law";
    }
    else if (WAVE_FORMAT_MULAW == format_tag)
    {
        p_name = L"mu-law";
    }
    else if (WAVE_FORMAT_MPEGLAYER3 == format_tag)
    {
        p_name = L"MP3";
    }
    else if (WAVE_FORMAT_EXTENSIBLE == format_tag)
    {
        p_name = L"WAVE_FORMAT_EXTENSIBLE";
    }
    else
    {
        p_name = NULL;
    }

    return p_name;
}

static void wave_add_fmt(riff_ctx_t * p_ctx, doc_node_t * p_node, const byte_span_t * p_data)
{
    str_builder_t builder = { 0 };
    uint16_t format_tag = 0u;
    const wchar_t * p_format_name = NULL;

    if (WAVE_FMT_MIN_SIZE > p_data->size)
    {
        return;
    }
    format_tag = le_read_u16(&p_data->p_data[WAVE_FMT_TAG_OFFSET]);
    p_format_name = wave_format_name(format_tag);
    sb_text(&builder, L"format tag: ");
    sb_hex(&builder, format_tag, PLATFORM_HEX_DIGITS_U16);
    if (NULL != p_format_name)
    {
        sb_text(&builder, L" (");
        sb_text(&builder, p_format_name);
        sb_text(&builder, L")");
    }
    riff_add_line(p_node, &builder);
    if ((WAVE_FORMAT_EXTENSIBLE == format_tag) && (WAVE_FMT_EXTENSIBLE_SIZE <= p_data->size))
    {
        sb_text(&builder, L"sub-format tag: ");
        sb_hex(&builder, le_read_u16(&p_data->p_data[WAVE_FMT_SUBFORMAT_OFFSET]), PLATFORM_HEX_DIGITS_U16);
        p_format_name = wave_format_name(le_read_u16(&p_data->p_data[WAVE_FMT_SUBFORMAT_OFFSET]));
        if (NULL != p_format_name)
        {
            sb_text(&builder, L" (");
            sb_text(&builder, p_format_name);
            sb_text(&builder, L")");
        }
        riff_add_line(p_node, &builder);
        sb_text(&builder, L"channel mask: ");
        sb_hex(&builder, le_read_u32(&p_data->p_data[WAVE_FMT_CHANNEL_MASK_OFFSET]), PLATFORM_HEX_DIGITS_U32);
        riff_add_line(p_node, &builder);
    }
    sb_text(&builder, L"channels: ");
    sb_u64(&builder, le_read_u16(&p_data->p_data[WAVE_FMT_CHANNELS_OFFSET]));
    riff_add_line(p_node, &builder);
    sb_text(&builder, L"sample rate: ");
    sb_u64(&builder, le_read_u32(&p_data->p_data[WAVE_FMT_SAMPLE_RATE_OFFSET]));
    sb_text(&builder, L" Hz");
    riff_add_line(p_node, &builder);
    sb_text(&builder, L"byte rate: ");
    sb_u64(&builder, le_read_u32(&p_data->p_data[WAVE_FMT_BYTE_RATE_OFFSET]));
    sb_text(&builder, L" bytes/sec");
    riff_add_line(p_node, &builder);
    sb_text(&builder, L"block align: ");
    sb_u64(&builder, le_read_u16(&p_data->p_data[WAVE_FMT_BLOCK_ALIGN_OFFSET]));
    riff_add_line(p_node, &builder);
    sb_text(&builder, L"bits/sample: ");
    sb_u64(&builder, le_read_u16(&p_data->p_data[WAVE_FMT_BITS_OFFSET]));
    riff_add_line(p_node, &builder);
    p_ctx->byte_rate = le_read_u32(&p_data->p_data[WAVE_FMT_BYTE_RATE_OFFSET]);
}

static void wave_add_data(riff_ctx_t * p_ctx, const riff_chunk_t * p_chunk, doc_node_t * p_node)
{
    str_builder_t builder = { 0 };
    uint64_t data_size = 0u;

    data_size = p_chunk->end - p_chunk->payload_offset;
    sb_text(&builder, L"audio data: ");
    sb_u64(&builder, data_size);
    sb_text(&builder, L" bytes");
    riff_add_line(p_node, &builder);
    if (0u != p_ctx->byte_rate)
    {
        sb_text(&builder, L"duration: ");
        sb_duration(&builder, (data_size * MILLISECONDS_PER_SECOND) / p_ctx->byte_rate);
        riff_add_line(p_node, &builder);
    }
}

static void wave_add_fixed_text(doc_node_t * p_node, const wchar_t * p_label, const byte_span_t * p_field)
{
    str_builder_t builder = { 0 };

    sb_text(&builder, p_label);
    sb_text(&builder, L": \"");
    sb_text_span_auto(&builder, p_field);
    sb_text(&builder, L"\"");
    riff_add_line(p_node, &builder);
}

static void wave_add_bext(doc_node_t * p_node, const byte_span_t * p_data)
{
    byte_span_t field = { 0 };
    uint64_t offset = 0u;

    if ((WAVE_BEXT_DESCRIPTION_SIZE + WAVE_BEXT_ORIGINATOR_SIZE + WAVE_BEXT_ORIGINATOR_REF_SIZE + WAVE_BEXT_DATE_SIZE + WAVE_BEXT_TIME_SIZE) > p_data->size)
    {
        return;
    }
    field.p_data = &p_data->p_data[offset];
    field.size = WAVE_BEXT_DESCRIPTION_SIZE;
    wave_add_fixed_text(p_node, L"description", &field);
    offset += WAVE_BEXT_DESCRIPTION_SIZE;
    field.p_data = &p_data->p_data[offset];
    field.size = WAVE_BEXT_ORIGINATOR_SIZE;
    wave_add_fixed_text(p_node, L"originator", &field);
    offset += WAVE_BEXT_ORIGINATOR_SIZE;
    field.p_data = &p_data->p_data[offset];
    field.size = WAVE_BEXT_ORIGINATOR_REF_SIZE;
    wave_add_fixed_text(p_node, L"originator reference", &field);
    offset += WAVE_BEXT_ORIGINATOR_REF_SIZE;
    field.p_data = &p_data->p_data[offset];
    field.size = WAVE_BEXT_DATE_SIZE;
    wave_add_fixed_text(p_node, L"origination date", &field);
    offset += WAVE_BEXT_DATE_SIZE;
    field.p_data = &p_data->p_data[offset];
    field.size = WAVE_BEXT_TIME_SIZE;
    wave_add_fixed_text(p_node, L"origination time", &field);
}

static void wave_add_cue(doc_node_t * p_node, const byte_span_t * p_data)
{
    str_builder_t builder = { 0 };

    if (WAVE_CUE_ID_SIZE > p_data->size)
    {
        return;
    }
    sb_text(&builder, L"cue points: ");
    sb_u64(&builder, le_read_u32(p_data->p_data));
    riff_add_line(p_node, &builder);
}

static void wave_add_adtl_text(const riff_chunk_t * p_chunk, doc_node_t * p_node, const byte_span_t * p_data)
{
    str_builder_t builder = { 0 };
    byte_span_t text = { 0 };

    if (WAVE_CUE_ID_SIZE > p_data->size)
    {
        return;
    }
    sb_text(&builder, (WAVE_ID_LABL == p_chunk->chunk_id) ? L"label for cue " : L"note for cue ");
    sb_u64(&builder, le_read_u32(p_data->p_data));
    sb_text(&builder, L": \"");
    text.p_data = &p_data->p_data[WAVE_CUE_ID_SIZE];
    text.size = p_data->size - WAVE_CUE_ID_SIZE;
    sb_text_span_auto(&builder, &text);
    sb_text(&builder, L"\"");
    riff_add_line(p_node, &builder);
}

static void wave_add_detail(riff_ctx_t * p_ctx, const riff_chunk_t * p_chunk, doc_node_t * p_node)
{
    str_builder_t builder = { 0 };
    byte_span_t data = { 0 };
    bool wanted = false;

    if (WAVE_ID_DATA == p_chunk->chunk_id)
    {
        wave_add_data(p_ctx, p_chunk, p_node);

        return;
    }
    if (WAVE_ID_ID3 == p_chunk->chunk_id)
    {
        doc_node_add(p_node, L"(embedded ID3v2 tag - not decoded)");

        return;
    }
    wanted = ((WAVE_ID_FMT == p_chunk->chunk_id) || (WAVE_ID_FACT == p_chunk->chunk_id) || (WAVE_ID_BEXT == p_chunk->chunk_id) || (WAVE_ID_CUE == p_chunk->chunk_id) || (RIFF_TYPE_INFO == p_ctx->parent_type) || (WAVE_TYPE_ADTL == p_ctx->parent_type));
    if (false == wanted)
    {
        return;
    }
    if (false == riff_read_chunk_data(p_ctx->p_file, p_chunk, &data))
    {
        return;
    }
    if (WAVE_ID_FMT == p_chunk->chunk_id)
    {
        wave_add_fmt(p_ctx, p_node, &data);
    }
    else if (WAVE_ID_FACT == p_chunk->chunk_id)
    {
        if (WAVE_FACT_MIN_SIZE <= data.size)
        {
            sb_text(&builder, L"sample frames: ");
            sb_u64(&builder, le_read_u32(data.p_data));
            riff_add_line(p_node, &builder);
        }
    }
    else if (WAVE_ID_BEXT == p_chunk->chunk_id)
    {
        wave_add_bext(p_node, &data);
    }
    else if (WAVE_ID_CUE == p_chunk->chunk_id)
    {
        wave_add_cue(p_node, &data);
    }
    else if (WAVE_TYPE_ADTL == p_ctx->parent_type)
    {
        if ((WAVE_ID_LABL == p_chunk->chunk_id) || (WAVE_ID_NOTE == p_chunk->chunk_id))
        {
            wave_add_adtl_text(p_chunk, p_node, &data);
        }
    }
    else
    {
        riff_add_info_value(p_chunk, p_node, &data);
    }
    span_free(&data);
}

bool wave_build_tree(file_t * p_file, doc_node_t * p_parent)
{
    bool ok = false;
    riff_ctx_t ctx = { 0 };
    riff_range_t range = { 0 };

    if ((NULL == p_file) || (NULL == p_parent))
    {
        goto cleanup;
    }
    ctx.p_file = p_file;
    ctx.detail = wave_add_detail;
    ctx.skip_list_type = 0u;
    range.start = 0u;
    range.end = p_file->size;
    range.parent_type = 0u;
    ok = riff_walk(&ctx, &range, p_parent);

cleanup:

    return ok;
}

bool wave_read_tags(file_t * p_file, tag_set_t * p_tags)
{
    bool ok = false;

    ok = riff_read_tags(p_file, WAVE_TYPE_WAVE, p_tags);

    return ok;
}

bool wave_edit(const wchar_t * p_path, const edit_request_t * p_request)
{
    bool ok = false;

    ok = riff_edit(p_path, WAVE_TYPE_WAVE, p_request);

    return ok;
}

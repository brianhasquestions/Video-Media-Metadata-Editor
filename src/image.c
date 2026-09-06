#include "image.h"

#define IMAGE_JPEG_MAGIC_SIZE (3u)
#define IMAGE_PNG_MAGIC_SIZE (4u)
#define IMAGE_PNG_HEADER_MIN (29u)
#define IMAGE_PNG_IHDR_WIDTH_OFFSET (16u)
#define IMAGE_PNG_IHDR_HEIGHT_OFFSET (20u)
#define IMAGE_PNG_IHDR_DEPTH_OFFSET (24u)
#define IMAGE_PNG_IHDR_COLOR_OFFSET (25u)
#define IMAGE_PNG_COLOR_TRUECOLOR (2u)
#define IMAGE_PNG_COLOR_GRAY_ALPHA (4u)
#define IMAGE_PNG_COLOR_TRUECOLOR_ALPHA (6u)
#define IMAGE_PNG_RGB_CHANNELS (3u)
#define IMAGE_PNG_GRAY_ALPHA_CHANNELS (2u)
#define IMAGE_PNG_RGBA_CHANNELS (4u)
#define IMAGE_JPEG_SOI_SIZE (2u)
#define IMAGE_JPEG_MARKER_PREFIX (0xFFu)
#define IMAGE_JPEG_MARKER_SIZE (2u)
#define IMAGE_JPEG_LENGTH_OFFSET (2u)
#define IMAGE_JPEG_SOF_MIN (0xC0u)
#define IMAGE_JPEG_SOF_MAX (0xCFu)
#define IMAGE_JPEG_DHT (0xC4u)
#define IMAGE_JPEG_JPG (0xC8u)
#define IMAGE_JPEG_DAC (0xCCu)
#define IMAGE_JPEG_SOF_PRECISION_OFFSET (4u)
#define IMAGE_JPEG_SOF_HEIGHT_OFFSET (5u)
#define IMAGE_JPEG_SOF_WIDTH_OFFSET (7u)
#define IMAGE_JPEG_SOF_COMPONENTS_OFFSET (9u)
#define IMAGE_JPEG_SOF_HEADER_SIZE (10u)
#define IMAGE_JPEG_SEGMENT_LENGTH_MIN (2u)

static const uint8_t g_jpeg_magic[IMAGE_JPEG_MAGIC_SIZE] = { 0xFFu, 0xD8u, 0xFFu };
static const uint8_t g_png_magic[IMAGE_PNG_MAGIC_SIZE] = { 0x89u, 'P', 'N', 'G' };

static bool image_starts_with(const byte_span_t * p_image, const uint8_t * p_magic, uint32_t magic_size)
{
    bool match = false;
    uint32_t index = 0u;

    if (p_image->size < magic_size)
    {
        goto cleanup;
    }
    for (index = 0u; index < magic_size; index++)
    {
        if (p_magic[index] != p_image->p_data[index])
        {
            goto cleanup;
        }
    }
    match = true;

cleanup:

    return match;
}

static void image_read_png(const byte_span_t * p_image, image_info_t * p_info)
{
    uint8_t color_type = 0u;

    p_info->kind = IMAGE_KIND_PNG;
    p_info->p_mime_type = L"image/png";
    if (IMAGE_PNG_HEADER_MIN > p_image->size)
    {
        return;
    }
    p_info->width = be_read_u32(&p_image->p_data[IMAGE_PNG_IHDR_WIDTH_OFFSET]);
    p_info->height = be_read_u32(&p_image->p_data[IMAGE_PNG_IHDR_HEIGHT_OFFSET]);
    p_info->bits_per_pixel = p_image->p_data[IMAGE_PNG_IHDR_DEPTH_OFFSET];
    color_type = p_image->p_data[IMAGE_PNG_IHDR_COLOR_OFFSET];
    if (IMAGE_PNG_COLOR_TRUECOLOR == color_type)
    {
        p_info->bits_per_pixel *= IMAGE_PNG_RGB_CHANNELS;
    }
    else if (IMAGE_PNG_COLOR_TRUECOLOR_ALPHA == color_type)
    {
        p_info->bits_per_pixel *= IMAGE_PNG_RGBA_CHANNELS;
    }
    else if (IMAGE_PNG_COLOR_GRAY_ALPHA == color_type)
    {
        p_info->bits_per_pixel *= IMAGE_PNG_GRAY_ALPHA_CHANNELS;
    }
}

static bool image_is_sof_marker(uint8_t marker)
{
    bool sof = false;

    sof = ((IMAGE_JPEG_SOF_MIN <= marker) && (IMAGE_JPEG_SOF_MAX >= marker) && (IMAGE_JPEG_DHT != marker) && (IMAGE_JPEG_JPG != marker) && (IMAGE_JPEG_DAC != marker));

    return sof;
}

static void image_read_jpeg(const byte_span_t * p_image, image_info_t * p_info)
{
    uint64_t offset = 0u;
    uint32_t segment_length = 0u;
    uint8_t marker = 0u;

    p_info->kind = IMAGE_KIND_JPEG;
    p_info->p_mime_type = L"image/jpeg";
    offset = IMAGE_JPEG_SOI_SIZE;
    while ((offset + IMAGE_JPEG_SOF_HEADER_SIZE) <= p_image->size)
    {
        if (IMAGE_JPEG_MARKER_PREFIX != p_image->p_data[offset])
        {
            break;
        }
        marker = p_image->p_data[offset + 1u];
        if (IMAGE_JPEG_MARKER_PREFIX == marker)
        {
            offset++;
            continue;
        }
        segment_length = be_read_u16(&p_image->p_data[offset + IMAGE_JPEG_LENGTH_OFFSET]);
        if (true == image_is_sof_marker(marker))
        {
            p_info->height = be_read_u16(&p_image->p_data[offset + IMAGE_JPEG_SOF_HEIGHT_OFFSET]);
            p_info->width = be_read_u16(&p_image->p_data[offset + IMAGE_JPEG_SOF_WIDTH_OFFSET]);
            p_info->bits_per_pixel = (uint32_t)p_image->p_data[offset + IMAGE_JPEG_SOF_PRECISION_OFFSET] * (uint32_t)p_image->p_data[offset + IMAGE_JPEG_SOF_COMPONENTS_OFFSET];
            break;
        }
        if (IMAGE_JPEG_SEGMENT_LENGTH_MIN > segment_length)
        {
            break;
        }
        offset += IMAGE_JPEG_MARKER_SIZE + segment_length;
    }
}

bool image_probe(const byte_span_t * p_image, image_info_t * p_info)
{
    bool ok = false;

    if ((NULL == p_image) || (NULL == p_info))
    {
        goto cleanup;
    }
    mem_zero(p_info, sizeof(*p_info));
    if (true == image_starts_with(p_image, g_png_magic, IMAGE_PNG_MAGIC_SIZE))
    {
        image_read_png(p_image, p_info);
        ok = true;
        goto cleanup;
    }
    if (true == image_starts_with(p_image, g_jpeg_magic, IMAGE_JPEG_MAGIC_SIZE))
    {
        image_read_jpeg(p_image, p_info);
        ok = true;
    }

cleanup:

    return ok;
}

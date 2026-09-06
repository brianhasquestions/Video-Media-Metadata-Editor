#ifndef IMAGE_H
#define IMAGE_H

#include "platform.h"

typedef enum
{
    IMAGE_KIND_UNKNOWN = 0,
    IMAGE_KIND_JPEG,
    IMAGE_KIND_PNG
} image_kind_t;

typedef struct
{
    image_kind_t kind;
    const wchar_t * p_mime_type;
    uint32_t width;
    uint32_t height;
    uint32_t bits_per_pixel;
} image_info_t;

/*
Summary: Identifies a JPEG or PNG image from its leading bytes and reads its pixel dimensions
         and color depth from the PNG IHDR chunk or the first JPEG start-of-frame marker.
Inputs: p_image - complete image file bytes; p_info - receives the kind, MIME type, and dimensions (zero when not found).
Outputs: Returns true when the bytes are a JPEG or PNG image.
*/
bool image_probe(const byte_span_t * p_image, image_info_t * p_info);

#endif

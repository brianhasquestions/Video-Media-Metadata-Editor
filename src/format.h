#ifndef FORMAT_H
#define FORMAT_H

#include "platform.h"

typedef enum
{
    FORMAT_UNKNOWN = 0,
    FORMAT_MP4,
    FORMAT_AVI,
    FORMAT_MKV
} media_format_t;

/*
Summary: Detects the container format of an open file from its first bytes.
Inputs: p_file - open file.
Outputs: Returns the detected format, or FORMAT_UNKNOWN.
*/
media_format_t format_detect(file_t * p_file);

/*
Summary: Returns a human-readable name for a detected container format.
Inputs: format - detected format value.
Outputs: Returns a static display string.
*/
const wchar_t * format_display_name(media_format_t format);

#endif

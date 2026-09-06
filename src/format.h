#ifndef FORMAT_H
#define FORMAT_H

#include "platform.h"
#include "meta_keys.h"
#include "doc.h"

typedef enum
{
    FORMAT_UNKNOWN = 0,
    FORMAT_MP4,
    FORMAT_AVI,
    FORMAT_MKV,
    FORMAT_WAVE,
    FORMAT_FLAC
} media_format_t;

typedef bool (*format_build_tree_fn)(file_t * p_file, doc_node_t * p_parent);
typedef bool (*format_read_tags_fn)(file_t * p_file, tag_set_t * p_tags);
typedef bool (*format_edit_fn)(const wchar_t * p_path, const edit_request_t * p_request);

typedef struct
{
    media_format_t format;
    uint32_t key_mask;
    const wchar_t * p_display_name;
    const wchar_t * p_short_name;
    const wchar_t * p_tree_title;
    format_build_tree_fn build_tree;
    format_read_tags_fn read_tags;
    format_edit_fn edit;
} format_ops_t;

/*
Summary: Detects the container format of an open file from its first bytes.
Inputs: p_file - open file.
Outputs: Returns the detected format, or FORMAT_UNKNOWN.
*/
media_format_t format_detect(file_t * p_file);

/*
Summary: Returns the operation table (names, supported key mask, tree builder, tag reader, editor)
         for a detected format.
Inputs: format - detected format value.
Outputs: Returns the static table, or NULL for FORMAT_UNKNOWN.
*/
const format_ops_t * format_ops(media_format_t format);

/*
Summary: Returns a human-readable name for a detected container format.
Inputs: format - detected format value.
Outputs: Returns a static display string.
*/
const wchar_t * format_display_name(media_format_t format);

/*
Summary: Returns the comma-separated list of every supported container, for error messages.
Inputs: None.
Outputs: Returns a static display string.
*/
const wchar_t * format_supported_list(void);

/*
Summary: Identifies well-known unsupported container formats (FLV, MPEG program/transport stream,
         ASF/WMV, Ogg, RF64, non-media RIFF, ID3-tagged MP3) from a file's first bytes so error
         messages can name what the file actually is, regardless of its extension.
Inputs: p_file - open file.
Outputs: Returns a static display string for a recognized unsupported format, or NULL.
*/
const wchar_t * format_unsupported_name(file_t * p_file);

/*
Summary: Returns the number of bytes occupied by an ID3v2 tag at the start of a file (header,
         syncsafe body size, and footer when flagged), so container parsers can skip it.
Inputs: p_file - open file.
Outputs: Returns the tag size in bytes, or zero when the file does not start with an ID3v2 tag.
*/
uint64_t format_id3v2_size(file_t * p_file);

/*
Summary: Builds the header tree for a file with the given operation table and prints it to the console.
Inputs: p_file - open file; p_ops - operation table from format_ops.
Outputs: Returns true when the tree was built without a structural error.
*/
bool format_print_tree(file_t * p_file, const format_ops_t * p_ops);

/*
Summary: Checks that every key in an edit request is supported by the format and that each value
         is valid for its key, writing a console error for the first problem found.
Inputs: p_ops - operation table of the target format; p_request - edits to check.
Outputs: Returns true when the request can be applied to the format.
*/
bool format_check_request(const format_ops_t * p_ops, const edit_request_t * p_request);

#endif

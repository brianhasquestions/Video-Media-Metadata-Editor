#ifndef RIFF_H
#define RIFF_H

#include "platform.h"
#include "meta_keys.h"
#include "doc.h"

#define RIFF_CHUNK_HEADER_SIZE (8u)
#define RIFF_LIST_HEADER_SIZE (12u)
#define RIFF_DETAIL_READ_MAX (1024u)
#define RIFF_ID_RIFF MAKE_FOURCC('R', 'I', 'F', 'F')
#define RIFF_ID_LIST MAKE_FOURCC('L', 'I', 'S', 'T')
#define RIFF_ID_JUNK MAKE_FOURCC('J', 'U', 'N', 'K')
#define RIFF_TYPE_INFO MAKE_FOURCC('I', 'N', 'F', 'O')

typedef struct
{
    uint64_t start;
    uint64_t end;
    uint32_t parent_type;
} riff_range_t;

typedef struct
{
    uint64_t offset;
    uint64_t payload_offset;
    uint64_t end;
    uint64_t next;
    uint32_t chunk_id;
    uint32_t list_type;
    bool is_list;
    bool valid;
} riff_chunk_t;

typedef struct riff_ctx riff_ctx_t;

typedef void (*riff_detail_fn)(riff_ctx_t * p_ctx, const riff_chunk_t * p_chunk, doc_node_t * p_node);

struct riff_ctx
{
    file_t * p_file;
    riff_detail_fn detail;
    uint32_t skip_list_type;
    uint32_t parent_type;
    uint32_t stream_type;
    uint64_t byte_rate;
};

/*
Summary: Reads a chunk header at the start of a range and computes its payload, end, and next offsets.
Inputs: p_file - open file; p_range - range whose start is the chunk header; p_chunk - receives the chunk description.
Outputs: Returns true when the header was read and fits inside the range.
*/
bool riff_read_chunk(file_t * p_file, const riff_range_t * p_range, riff_chunk_t * p_chunk);

/*
Summary: Reads the first bytes of a chunk payload (up to RIFF_DETAIL_READ_MAX) into a new span.
Inputs: p_file - open file; p_chunk - chunk to read; p_span - receives the allocated bytes.
Outputs: Returns true on success; caller frees with span_free.
*/
bool riff_read_chunk_data(file_t * p_file, const riff_chunk_t * p_chunk, byte_span_t * p_span);

/*
Summary: Returns the descriptive name of a RIFF INFO chunk id, such as "artist" for IART.
Inputs: fourcc - INFO chunk id in file byte order.
Outputs: Returns a static string, or NULL when the id is not a known INFO field.
*/
const wchar_t * riff_info_name(uint32_t fourcc);

/*
Summary: Adds a "<name>: "<text>"" detail line for an INFO chunk payload, decoding UTF-8 or ANSI text.
Inputs: p_chunk - INFO chunk; p_node - tree node to add the line to; p_data - payload bytes.
Outputs: None.
*/
void riff_add_info_value(const riff_chunk_t * p_chunk, doc_node_t * p_node, const byte_span_t * p_data);

/*
Summary: Adds a "<name>: <text>" detail line to a node from a builder, taking the builder's string.
Inputs: p_node - tree node; p_builder - builder holding the line (emptied by the call).
Outputs: None.
*/
void riff_add_line(doc_node_t * p_node, str_builder_t * p_builder);

/*
Summary: Walks every chunk in a range, adding one tree node per chunk, descending into LIST chunks
         except the context's skip list type, and calling the context's detail callback per chunk.
Inputs: p_ctx - walk context (file, detail callback, list type to skip); p_range - byte range to walk; p_parent - tree node receiving children.
Outputs: Returns true when every header in the range parsed.
*/
bool riff_walk(riff_ctx_t * p_ctx, const riff_range_t * p_range, doc_node_t * p_parent);

/*
Summary: Reads the values of every mapped metadata key from the top-level LIST INFO chunk of a
         RIFF file of the given form type into a tag set.
Inputs: p_file - open file; form_type - expected form (AVI or WAVE fourcc); p_tags - receives one entry per key found.
Outputs: Returns true when the container parsed (a file without an INFO list still returns true).
*/
bool riff_read_tags(file_t * p_file, uint32_t form_type, tag_set_t * p_tags);

/*
Summary: Applies metadata edits to the top-level LIST INFO chunk of a RIFF file by rewriting it
         through a temporary copy. An existing INFO list that is not the last chunk is converted
         to JUNK in place so no stream data or index offsets move; the updated INFO list is
         appended at the end of the RIFF chunk. Values are written as UTF-8. Honors the request's
         dry-run and backup options and prints a one-line summary on success.
Inputs: p_path - path of the file; form_type - expected form (AVI or WAVE fourcc); p_request - edits to apply.
Outputs: Returns true when the file was rewritten successfully (or the dry run completed).
*/
bool riff_edit(const wchar_t * p_path, uint32_t form_type, const edit_request_t * p_request);

#endif

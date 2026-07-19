#ifndef MKV_H
#define MKV_H

#include "platform.h"
#include "meta_keys.h"
#include "doc.h"

/*
Summary: Builds the EBML element tree of a Matroska/WebM file, with decoded values for known
         elements inlined into the node labels, under the given document node. Cluster contents
         are summarized rather than expanded.
Inputs: p_file - open file; p_parent - document node that receives one child per top-level element.
Outputs: Returns true when the file parsed as an EBML container.
*/
bool mkv_build_tree(file_t * p_file, doc_node_t * p_parent);

/*
Summary: Prints the EBML element tree of a Matroska/WebM file to the console.
Inputs: p_file - open file positioned anywhere.
Outputs: Returns true when the file parsed as an EBML container.
*/
bool mkv_view(file_t * p_file);

/*
Summary: Reads the current segment Title value into a tag set (the only Matroska key this tool edits).
Inputs: p_file - open file; p_tags - set that receives the title entry when present.
Outputs: Returns true when the container parsed (a file without a title still returns true).
*/
bool mkv_read_tags(file_t * p_file, tag_set_t * p_tags);

/*
Summary: Edits the segment Title element in place. A shrinking title is padded with a Void
         element or a widened EBML size field so no data moves; a growing title reuses adjacent
         Void space inside SegmentInfo when available. A CRC-32 element inside SegmentInfo is
         converted to Void when content changes since the checksum would no longer match.
Inputs: p_path - path of the file to open for read/write; p_request - edits to apply (title only).
Outputs: Returns true when every edit was applied.
*/
bool mkv_edit(const wchar_t * p_path, const edit_request_t * p_request);

#endif

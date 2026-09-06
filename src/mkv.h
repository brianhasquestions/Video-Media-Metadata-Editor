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
Summary: Reads the segment Title (from SegmentInfo) and every mapped SimpleTag of the global
         Tag (TargetTypeValue 50 with no track/edition/chapter/attachment target) into a tag set.
Inputs: p_file - open file; p_tags - set that receives one entry per key found.
Outputs: Returns true when the container parsed (a file without tags still returns true).
*/
bool mkv_read_tags(file_t * p_file, tag_set_t * p_tags);

/*
Summary: Applies metadata edits to a Matroska file in place. The title key edits the SegmentInfo
         Title element (padded with Void or relocated to the end of the file with the SeekHead
         updated when it cannot fit). Every other key edits a SimpleTag of the global Tag inside
         the Tags element, which is rewritten in place when it fits in its existing span (plus
         adjacent Void) and otherwise relocated to the end of the file with the SeekHead updated;
         a missing Tags element is created. CRC-32 elements of rewritten masters are dropped.
         Honors the request's dry-run and backup options and prints summary lines.
Inputs: p_path - path of the file to open for read/write; p_request - edits to apply.
Outputs: Returns true when every edit was applied (or the dry run completed).
*/
bool mkv_edit(const wchar_t * p_path, const edit_request_t * p_request);

#endif

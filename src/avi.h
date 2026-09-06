#ifndef AVI_H
#define AVI_H

#include "platform.h"
#include "meta_keys.h"
#include "doc.h"

/*
Summary: Builds the complete RIFF chunk tree of an AVI file, with decoded details for the main
         header, stream headers, stream formats, and INFO metadata chunks as child nodes, under
         the given document node.
Inputs: p_file - open file; p_parent - document node that receives one child per top-level chunk.
Outputs: Returns true when the file parsed as a RIFF/AVI container.
*/
bool avi_build_tree(file_t * p_file, doc_node_t * p_parent);

/*
Summary: Reads the current values of every mapped metadata key from the RIFF INFO list into a tag set.
Inputs: p_file - open file; p_tags - set that receives one entry per key found (absent keys add nothing).
Outputs: Returns true when the container parsed (a file without an INFO list still returns true).
*/
bool avi_read_tags(file_t * p_file, tag_set_t * p_tags);

/*
Summary: Applies metadata edits to the RIFF INFO list of an AVI file (see riff_edit for the
         rewrite strategy). Multi-RIFF OpenDML files are refused.
Inputs: p_path - path of the file; p_request - edits to apply.
Outputs: Returns true when the file was rewritten successfully (or the dry run completed).
*/
bool avi_edit(const wchar_t * p_path, const edit_request_t * p_request);

#endif

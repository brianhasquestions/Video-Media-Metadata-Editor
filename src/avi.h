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
Summary: Prints the complete RIFF chunk tree of an AVI file to the console.
Inputs: p_file - open file positioned anywhere.
Outputs: Returns true when the file parsed as a RIFF/AVI container.
*/
bool avi_view(file_t * p_file);

/*
Summary: Reads the current values of every mapped metadata key from the RIFF INFO list into a tag set.
Inputs: p_file - open file; p_tags - set that receives one entry per key found (absent keys add nothing).
Outputs: Returns true when the container parsed (a file without an INFO list still returns true).
*/
bool avi_read_tags(file_t * p_file, tag_set_t * p_tags);

/*
Summary: Applies metadata edits to the RIFF INFO list by rewriting the file through a temporary
         copy. An existing INFO list that is not the last chunk is converted to JUNK in place so
         no stream data or index offsets move; the updated INFO list is appended at the end of the
         RIFF chunk. The input file handle is closed before the atomic replace.
Inputs: p_file - open file (closed by this call); p_request - edits to apply; p_path - path of the file for rewrite.
Outputs: Returns true when the file was rewritten successfully.
*/
bool avi_edit(file_t * p_file, const edit_request_t * p_request, const wchar_t * p_path);

#endif

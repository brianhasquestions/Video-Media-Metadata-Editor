#ifndef MP4_H
#define MP4_H

#include "platform.h"
#include "meta_keys.h"
#include "doc.h"

/*
Summary: Builds the complete ISO Base Media (MP4/MOV) box tree, with decoded details for known
         boxes as child nodes, under the given document node.
Inputs: p_file - open file; p_parent - document node that receives one child per top-level box.
Outputs: Returns true when the file parsed as an MP4 container.
*/
bool mp4_build_tree(file_t * p_file, doc_node_t * p_parent);

/*
Summary: Prints the complete ISO Base Media (MP4/MOV) box tree to the console.
Inputs: p_file - open file positioned anywhere.
Outputs: Returns true when the file parsed as an MP4 container.
*/
bool mp4_view(file_t * p_file);

/*
Summary: Reads the current values of every mapped metadata key from the ilst atom into a tag set.
Inputs: p_file - open file; p_tags - set that receives one entry per key found (absent keys add nothing).
Outputs: Returns true when the container parsed (a file without tags still returns true).
*/
bool mp4_read_tags(file_t * p_file, tag_set_t * p_tags);

/*
Summary: Applies metadata edits to the iTunes-style ilst atom, rewriting the file through a temporary
         copy and patching stco/co64 chunk offsets when the moov box changes size. The input file
         handle is closed before the atomic replace.
Inputs: p_file - open file (closed by this call); p_request - edits to apply; p_path - path of the file for rewrite.
Outputs: Returns true when the file was rewritten successfully.
*/
bool mp4_edit(file_t * p_file, const edit_request_t * p_request, const wchar_t * p_path);

#endif

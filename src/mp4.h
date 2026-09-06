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
Summary: Reads the current values of every mapped metadata key into a tag set. Values come from
         the iTunes-style ilst atom (under moov/udta/meta or moov/meta); keys absent there fall
         back to QuickTime and 3GP text atoms directly under moov/udta.
Inputs: p_file - open file; p_tags - set that receives one entry per key found (absent keys add nothing).
Outputs: Returns true when the container parsed (a file without tags still returns true).
*/
bool mp4_read_tags(file_t * p_file, tag_set_t * p_tags);

/*
Summary: Applies metadata edits to the iTunes-style ilst atom. Text keys become UTF-8 data atoms,
         track/disc pairs become binary atoms, and the cover key embeds a JPEG or PNG file.
         QuickTime/3GP udta text atoms for edited keys are removed so players see one value.
         The edit is written in place when moov is the last box or when free space adjacent to
         moov can absorb the change; otherwise the file is rewritten through a temporary copy with
         chunk offsets (stco/co64) patched and padding reserved after moov for future in-place
         edits. Honors the request's dry-run and backup options and prints a summary line.
Inputs: p_path - path of the file; p_request - edits to apply.
Outputs: Returns true when the edit was applied (or the dry run completed).
*/
bool mp4_edit(const wchar_t * p_path, const edit_request_t * p_request);

#endif

#ifndef FLAC_H
#define FLAC_H

#include "platform.h"
#include "meta_keys.h"
#include "doc.h"

/*
Summary: Builds the metadata block list of a FLAC file (STREAMINFO, PADDING, APPLICATION,
         SEEKTABLE, VORBIS_COMMENT, CUESHEET, PICTURE) with decoded details as child nodes,
         followed by a summary of the audio frame region, under the given document node. A
         leading ID3v2 tag is skipped and reported.
Inputs: p_file - open file; p_parent - document node that receives one child per block.
Outputs: Returns true when the file parsed as a FLAC stream.
*/
bool flac_build_tree(file_t * p_file, doc_node_t * p_parent);

/*
Summary: Reads every mapped Vorbis comment field (plus the front-cover PICTURE block summary)
         into a tag set. TRACKNUMBER/TRACKTOTAL and DISCNUMBER/DISCTOTAL are combined into pairs.
Inputs: p_file - open file; p_tags - set that receives one entry per key found.
Outputs: Returns true when the container parsed (a file without comments still returns true).
*/
bool flac_read_tags(file_t * p_file, tag_set_t * p_tags);

/*
Summary: Applies metadata edits to the VORBIS_COMMENT block (created when absent) and, for the
         cover key, replaces or removes the front-cover PICTURE block. The metadata blocks are
         rewritten in place when the new set fits in the existing metadata region (surplus
         becomes PADDING); otherwise the file is rewritten through a temporary copy with padding
         reserved for future in-place edits. Honors the request's dry-run and backup options and
         prints a summary line.
Inputs: p_path - path of the file; p_request - edits to apply.
Outputs: Returns true when the edit was applied (or the dry run completed).
*/
bool flac_edit(const wchar_t * p_path, const edit_request_t * p_request);

#endif

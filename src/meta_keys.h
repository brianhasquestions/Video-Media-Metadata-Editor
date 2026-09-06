#ifndef META_KEYS_H
#define META_KEYS_H

#include "platform.h"

#define META_FORMAT_MP4 (1u << 0)
#define META_FORMAT_AVI (1u << 1)
#define META_FORMAT_MKV (1u << 2)
#define META_FORMAT_WAVE (1u << 3)
#define META_FORMAT_FLAC (1u << 4)
#define META_FORMAT_ALL (META_FORMAT_MP4 | META_FORMAT_AVI | META_FORMAT_MKV | META_FORMAT_WAVE | META_FORMAT_FLAC)

typedef enum
{
    META_KIND_TEXT = 0,
    META_KIND_PAIR,
    META_KIND_IMAGE
} meta_kind_t;

typedef struct
{
    const wchar_t * p_name;
    meta_kind_t kind;
    uint32_t formats;
    uint32_t mp4_atom;
    uint32_t mp4_udta_atom;
    uint32_t riff_fourcc;
    const wchar_t * p_mkv_tag;
    const wchar_t * p_vorbis_field;
} meta_key_t;

typedef struct
{
    const meta_key_t * p_key;
    const wchar_t * p_value;
    bool remove;
} edit_item_t;

typedef struct
{
    edit_item_t * p_items;
    uint32_t count;
    bool dry_run;
    bool keep_backup;
} edit_request_t;

typedef struct
{
    const meta_key_t * p_key;
    wchar_t * p_value;
} tag_value_t;

typedef struct
{
    tag_value_t * p_items;
    uint32_t count;
    uint32_t capacity;
} tag_set_t;

typedef struct
{
    uint64_t number;
    uint64_t total;
    bool has_total;
} meta_pair_t;

/*
Summary: Appends a key/value pair to a tag set, taking ownership of the heap value string.
Inputs: p_tags - target set; p_key - key entry from the table; p_value - heap string the set will own (freed even on failure).
Outputs: Returns true on success.
*/
bool tag_set_add(tag_set_t * p_tags, const meta_key_t * p_key, wchar_t * p_value);

/*
Summary: Looks up the current value stored for a key in a tag set.
Inputs: p_tags - set to search; p_key - key entry to find.
Outputs: Returns the stored value string, or NULL when the key has no value.
*/
const wchar_t * tag_set_get(const tag_set_t * p_tags, const meta_key_t * p_key);

/*
Summary: Releases every value owned by a tag set and resets it to empty.
Inputs: p_tags - set to release; NULL is ignored.
Outputs: None.
*/
void tag_set_free(tag_set_t * p_tags);

/*
Summary: Looks up a metadata key by its user-facing name, ignoring case.
Inputs: p_name - key name such as "title" or "artist".
Outputs: Returns the matching key entry, or NULL when the name is unknown.
*/
const meta_key_t * meta_key_find(const wchar_t * p_name);

/*
Summary: Looks up a metadata key by its MP4 ilst atom code.
Inputs: atom - four-character code in file byte order.
Outputs: Returns the matching key entry, or NULL when unmapped.
*/
const meta_key_t * meta_key_by_mp4(uint32_t atom);

/*
Summary: Looks up a metadata key by its RIFF INFO chunk code (shared by AVI and WAVE).
Inputs: fourcc - four-character code in file byte order.
Outputs: Returns the matching key entry, or NULL when unmapped.
*/
const meta_key_t * meta_key_by_riff(uint32_t fourcc);

/*
Summary: Looks up a metadata key by its Matroska SimpleTag name, ignoring case.
Inputs: p_tag_name - TagName value such as "ARTIST".
Outputs: Returns the matching key entry, or NULL when unmapped.
*/
const meta_key_t * meta_key_by_mkv(const wchar_t * p_tag_name);

/*
Summary: Looks up a metadata key by its Vorbis comment field name, ignoring case.
Inputs: p_field - field name such as "ARTIST" (without the '=' or value).
Outputs: Returns the matching key entry, or NULL when unmapped.
*/
const meta_key_t * meta_key_by_vorbis(const wchar_t * p_field);

/*
Summary: Writes the comma-separated list of key names supported by the given formats to standard output.
Inputs: format_mask - META_FORMAT_* bits; a key is listed when it supports any of them.
Outputs: None.
*/
void meta_key_print_names(uint32_t format_mask);

/*
Summary: Returns the number of supported metadata keys.
Inputs: None.
Outputs: Returns the key count.
*/
uint32_t meta_key_count(void);

/*
Summary: Returns the metadata key at the given table index.
Inputs: index - zero-based index below meta_key_count().
Outputs: Returns the key entry, or NULL when the index is out of range.
*/
const meta_key_t * meta_key_at(uint32_t index);

/*
Summary: Parses a "number" or "number/total" value used by pair keys (track, disc).
Inputs: p_text - value text; p_pair - receives the parsed numbers.
Outputs: Returns true when the text is well-formed and both numbers fit in 16 bits.
*/
bool meta_pair_parse(const wchar_t * p_text, meta_pair_t * p_pair);

/*
Summary: Formats a pair as "number" or "number/total" into a new heap string.
Inputs: p_pair - numbers to format (a zero total is omitted).
Outputs: Returns a heap string, or NULL on failure.
*/
wchar_t * meta_pair_format(const meta_pair_t * p_pair);

/*
Summary: Validates the value of an edit item against its key kind (pair syntax, or an existing
         image file for image keys), writing a console error when invalid.
Inputs: p_item - edit item to check (remove requests are always valid).
Outputs: Returns true when the value is acceptable for the key.
*/
bool meta_edit_validate(const edit_item_t * p_item);

#endif

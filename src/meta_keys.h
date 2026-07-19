#ifndef META_KEYS_H
#define META_KEYS_H

#include "platform.h"

typedef struct
{
    const wchar_t * p_name;
    uint32_t mp4_atom;
    uint32_t avi_fourcc;
    bool mkv_supported;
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
Summary: Looks up a metadata key by its AVI INFO chunk code.
Inputs: fourcc - four-character code in file byte order.
Outputs: Returns the matching key entry, or NULL when unmapped.
*/
const meta_key_t * meta_key_by_avi(uint32_t fourcc);

/*
Summary: Writes the comma-separated list of supported key names to standard output.
Inputs: None.
Outputs: None.
*/
void meta_key_print_names(void);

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

#endif

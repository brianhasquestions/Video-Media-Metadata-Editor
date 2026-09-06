#include "meta_keys.h"

#define META_KEY_COUNT (20u)
#define META_PAIR_MAX (65535u)
#define META_TAG_SET_INITIAL (8u)
#define META_RIFF_FORMATS (META_FORMAT_AVI | META_FORMAT_WAVE)

static const meta_key_t g_meta_keys[META_KEY_COUNT] =
{
    { L"title",       META_KIND_TEXT,  META_FORMAT_ALL,                                   MAKE_FOURCC(0xA9, 'n', 'a', 'm'), MAKE_FOURCC('t', 'i', 't', 'l'), MAKE_FOURCC('I', 'N', 'A', 'M'), L"TITLE",         L"TITLE"        },
    { L"artist",      META_KIND_TEXT,  META_FORMAT_ALL,                                   MAKE_FOURCC(0xA9, 'A', 'R', 'T'), 0u,                              MAKE_FOURCC('I', 'A', 'R', 'T'), L"ARTIST",        L"ARTIST"       },
    { L"album",       META_KIND_TEXT,  META_FORMAT_ALL,                                   MAKE_FOURCC(0xA9, 'a', 'l', 'b'), MAKE_FOURCC('a', 'l', 'b', 'm'), MAKE_FOURCC('I', 'P', 'R', 'D'), L"ALBUM",         L"ALBUM"        },
    { L"albumartist", META_KIND_TEXT,  META_FORMAT_MP4 | META_FORMAT_MKV | META_FORMAT_FLAC, MAKE_FOURCC('a', 'A', 'R', 'T'), 0u,                          0u,                              L"ALBUM_ARTIST",  L"ALBUMARTIST"  },
    { L"composer",    META_KIND_TEXT,  META_FORMAT_MP4 | META_FORMAT_MKV | META_FORMAT_FLAC, MAKE_FOURCC(0xA9, 'w', 'r', 't'), 0u,                         0u,                              L"COMPOSER",      L"COMPOSER"     },
    { L"year",        META_KIND_TEXT,  META_FORMAT_ALL,                                   MAKE_FOURCC(0xA9, 'd', 'a', 'y'), 0u,                              MAKE_FOURCC('I', 'C', 'R', 'D'), L"DATE_RELEASED", L"DATE"         },
    { L"comment",     META_KIND_TEXT,  META_FORMAT_ALL,                                   MAKE_FOURCC(0xA9, 'c', 'm', 't'), 0u,                              MAKE_FOURCC('I', 'C', 'M', 'T'), L"COMMENT",       L"COMMENT"      },
    { L"genre",       META_KIND_TEXT,  META_FORMAT_ALL,                                   MAKE_FOURCC(0xA9, 'g', 'e', 'n'), MAKE_FOURCC('g', 'n', 'r', 'e'), MAKE_FOURCC('I', 'G', 'N', 'R'), L"GENRE",         L"GENRE"        },
    { L"encoder",     META_KIND_TEXT,  META_FORMAT_ALL,                                   MAKE_FOURCC(0xA9, 't', 'o', 'o'), 0u,                              MAKE_FOURCC('I', 'S', 'F', 'T'), L"ENCODER",       L"ENCODER"      },
    { L"description", META_KIND_TEXT,  META_FORMAT_ALL,                                   MAKE_FOURCC('d', 'e', 's', 'c'),  MAKE_FOURCC('d', 's', 'c', 'p'), MAKE_FOURCC('I', 'S', 'B', 'J'), L"DESCRIPTION",   L"DESCRIPTION"  },
    { L"copyright",   META_KIND_TEXT,  META_FORMAT_ALL,                                   MAKE_FOURCC('c', 'p', 'r', 't'),  MAKE_FOURCC('c', 'p', 'r', 't'), MAKE_FOURCC('I', 'C', 'O', 'P'), L"COPYRIGHT",     L"COPYRIGHT"    },
    { L"keywords",    META_KIND_TEXT,  META_FORMAT_ALL,                                   MAKE_FOURCC('k', 'e', 'y', 'w'),  0u,                              MAKE_FOURCC('I', 'K', 'E', 'Y'), L"KEYWORDS",      L"KEYWORDS"     },
    { L"lyrics",      META_KIND_TEXT,  META_FORMAT_MP4 | META_FORMAT_MKV | META_FORMAT_FLAC, MAKE_FOURCC(0xA9, 'l', 'y', 'r'), 0u,                         0u,                              L"LYRICS",        L"LYRICS"       },
    { L"engineer",    META_KIND_TEXT,  META_RIFF_FORMATS,                                 0u,                               0u,                              MAKE_FOURCC('I', 'E', 'N', 'G'), NULL,             NULL            },
    { L"source",      META_KIND_TEXT,  META_RIFF_FORMATS,                                 0u,                               0u,                              MAKE_FOURCC('I', 'S', 'R', 'C'), NULL,             NULL            },
    { L"technician",  META_KIND_TEXT,  META_RIFF_FORMATS,                                 0u,                               0u,                              MAKE_FOURCC('I', 'T', 'C', 'H'), NULL,             NULL            },
    { L"language",    META_KIND_TEXT,  META_RIFF_FORMATS | META_FORMAT_FLAC,              0u,                               0u,                              MAKE_FOURCC('I', 'L', 'N', 'G'), NULL,             L"LANGUAGE"     },
    { L"track",       META_KIND_PAIR,  META_FORMAT_ALL,                                   MAKE_FOURCC('t', 'r', 'k', 'n'),  0u,                              MAKE_FOURCC('I', 'P', 'R', 'T'), L"PART_NUMBER",   L"TRACKNUMBER"  },
    { L"disc",        META_KIND_PAIR,  META_FORMAT_MP4 | META_FORMAT_FLAC,                MAKE_FOURCC('d', 'i', 's', 'k'),  0u,                              0u,                              NULL,             L"DISCNUMBER"   },
    { L"cover",       META_KIND_IMAGE, META_FORMAT_MP4 | META_FORMAT_FLAC,                MAKE_FOURCC('c', 'o', 'v', 'r'),  0u,                              0u,                              NULL,             NULL            },
};

const meta_key_t * meta_key_find(const wchar_t * p_name)
{
    const meta_key_t * p_found = NULL;
    uint32_t index = 0u;

    if (NULL == p_name)
    {
        goto cleanup;
    }
    for (index = 0u; index < META_KEY_COUNT; index++)
    {
        if (true == str_iequals(p_name, g_meta_keys[index].p_name))
        {
            p_found = &g_meta_keys[index];
            goto cleanup;
        }
    }

cleanup:

    return p_found;
}

const meta_key_t * meta_key_by_mp4(uint32_t atom)
{
    const meta_key_t * p_found = NULL;
    uint32_t index = 0u;

    if (0u == atom)
    {
        goto cleanup;
    }
    for (index = 0u; index < META_KEY_COUNT; index++)
    {
        if (atom == g_meta_keys[index].mp4_atom)
        {
            p_found = &g_meta_keys[index];
            goto cleanup;
        }
    }

cleanup:

    return p_found;
}

const meta_key_t * meta_key_by_riff(uint32_t fourcc)
{
    const meta_key_t * p_found = NULL;
    uint32_t index = 0u;

    if (0u == fourcc)
    {
        goto cleanup;
    }
    for (index = 0u; index < META_KEY_COUNT; index++)
    {
        if (fourcc == g_meta_keys[index].riff_fourcc)
        {
            p_found = &g_meta_keys[index];
            goto cleanup;
        }
    }

cleanup:

    return p_found;
}

const meta_key_t * meta_key_by_mkv(const wchar_t * p_tag_name)
{
    const meta_key_t * p_found = NULL;
    uint32_t index = 0u;

    if (NULL == p_tag_name)
    {
        goto cleanup;
    }
    for (index = 0u; index < META_KEY_COUNT; index++)
    {
        if ((NULL != g_meta_keys[index].p_mkv_tag) && (true == str_iequals(p_tag_name, g_meta_keys[index].p_mkv_tag)))
        {
            p_found = &g_meta_keys[index];
            goto cleanup;
        }
    }

cleanup:

    return p_found;
}

const meta_key_t * meta_key_by_vorbis(const wchar_t * p_field)
{
    const meta_key_t * p_found = NULL;
    uint32_t index = 0u;

    if (NULL == p_field)
    {
        goto cleanup;
    }
    for (index = 0u; index < META_KEY_COUNT; index++)
    {
        if ((NULL != g_meta_keys[index].p_vorbis_field) && (true == str_iequals(p_field, g_meta_keys[index].p_vorbis_field)))
        {
            p_found = &g_meta_keys[index];
            goto cleanup;
        }
    }

cleanup:

    return p_found;
}

void meta_key_print_names(uint32_t format_mask)
{
    uint32_t index = 0u;
    bool first = true;

    for (index = 0u; index < META_KEY_COUNT; index++)
    {
        if (0u == (g_meta_keys[index].formats & format_mask))
        {
            continue;
        }
        if (false == first)
        {
            con_write(L", ");
        }
        con_write(g_meta_keys[index].p_name);
        first = false;
    }
}

uint32_t meta_key_count(void)
{
    return META_KEY_COUNT;
}

const meta_key_t * meta_key_at(uint32_t index)
{
    const meta_key_t * p_key = NULL;

    if (META_KEY_COUNT > index)
    {
        p_key = &g_meta_keys[index];
    }

    return p_key;
}

bool tag_set_add(tag_set_t * p_tags, const meta_key_t * p_key, wchar_t * p_value)
{
    bool ok = false;
    tag_value_t * p_grown = NULL;
    uint32_t new_capacity = 0u;

    if ((NULL == p_tags) || (NULL == p_key) || (NULL == p_value))
    {
        mem_free(p_value);
        goto cleanup;
    }
    if (p_tags->count == p_tags->capacity)
    {
        new_capacity = (0u == p_tags->capacity) ? META_TAG_SET_INITIAL : (p_tags->capacity * PLATFORM_GROWTH_FACTOR);
        p_grown = (tag_value_t *)mem_realloc(p_tags->p_items, (uint64_t)new_capacity * sizeof(tag_value_t));
        if (NULL == p_grown)
        {
            mem_free(p_value);
            goto cleanup;
        }
        p_tags->p_items = p_grown;
        p_tags->capacity = new_capacity;
    }
    p_tags->p_items[p_tags->count].p_key = p_key;
    p_tags->p_items[p_tags->count].p_value = p_value;
    p_tags->count++;
    ok = true;

cleanup:

    return ok;
}

const wchar_t * tag_set_get(const tag_set_t * p_tags, const meta_key_t * p_key)
{
    const wchar_t * p_value = NULL;
    uint32_t index = 0u;

    if (NULL == p_tags)
    {
        goto cleanup;
    }
    for (index = 0u; index < p_tags->count; index++)
    {
        if (p_key == p_tags->p_items[index].p_key)
        {
            p_value = p_tags->p_items[index].p_value;
            goto cleanup;
        }
    }

cleanup:

    return p_value;
}

void tag_set_free(tag_set_t * p_tags)
{
    uint32_t index = 0u;

    if (NULL == p_tags)
    {
        return;
    }
    for (index = 0u; index < p_tags->count; index++)
    {
        mem_free(p_tags->p_items[index].p_value);
    }
    mem_free(p_tags->p_items);
    p_tags->p_items = NULL;
    p_tags->count = 0u;
    p_tags->capacity = 0u;
}

bool meta_pair_parse(const wchar_t * p_text, meta_pair_t * p_pair)
{
    bool ok = false;
    const wchar_t * p_slash = NULL;
    wchar_t * p_number_text = NULL;
    uint64_t number = 0u;
    uint64_t total = 0u;

    if ((NULL == p_text) || (NULL == p_pair))
    {
        goto cleanup;
    }
    mem_zero(p_pair, sizeof(*p_pair));
    p_slash = str_find_char(p_text, L'/');
    if (NULL == p_slash)
    {
        if (false == str_parse_u64(p_text, &number))
        {
            goto cleanup;
        }
    }
    else
    {
        p_number_text = str_duplicate_range(p_text, (uint64_t)(p_slash - p_text));
        if (NULL == p_number_text)
        {
            goto cleanup;
        }
        if (false == str_parse_u64(p_number_text, &number))
        {
            goto cleanup;
        }
        if (false == str_parse_u64(&p_slash[1], &total))
        {
            goto cleanup;
        }
        p_pair->has_total = true;
    }
    if ((META_PAIR_MAX < number) || (META_PAIR_MAX < total))
    {
        goto cleanup;
    }
    p_pair->number = number;
    p_pair->total = total;
    ok = true;

cleanup:
    mem_free(p_number_text);

    return ok;
}

wchar_t * meta_pair_format(const meta_pair_t * p_pair)
{
    str_builder_t builder = { 0 };
    wchar_t * p_result = NULL;

    if (NULL == p_pair)
    {
        goto cleanup;
    }
    sb_u64(&builder, p_pair->number);
    if ((true == p_pair->has_total) && (0u != p_pair->total))
    {
        sb_text(&builder, L"/");
        sb_u64(&builder, p_pair->total);
    }
    p_result = sb_take(&builder);

cleanup:
    sb_free(&builder);

    return p_result;
}

bool meta_edit_validate(const edit_item_t * p_item)
{
    bool ok = false;
    meta_pair_t pair = { 0 };
    DWORD attributes = 0u;

    if ((NULL == p_item) || (NULL == p_item->p_key))
    {
        goto cleanup;
    }
    if (true == p_item->remove)
    {
        ok = true;
        goto cleanup;
    }
    if (NULL == p_item->p_value)
    {
        goto cleanup;
    }
    if (META_KIND_PAIR == p_item->p_key->kind)
    {
        if (false == meta_pair_parse(p_item->p_value, &pair))
        {
            con_write(L"Error: the value for \"");
            con_write(p_item->p_key->p_name);
            con_write_line(L"\" must be a number or number/total (each at most 65535).");
            goto cleanup;
        }
    }
    if (META_KIND_IMAGE == p_item->p_key->kind)
    {
        attributes = GetFileAttributesW(p_item->p_value);
        if ((INVALID_FILE_ATTRIBUTES == attributes) || (0u != (attributes & FILE_ATTRIBUTE_DIRECTORY)))
        {
            con_write(L"Error: the value for \"");
            con_write(p_item->p_key->p_name);
            con_write_line(L"\" must be the path of an existing JPEG or PNG file.");
            goto cleanup;
        }
    }
    ok = true;

cleanup:

    return ok;
}

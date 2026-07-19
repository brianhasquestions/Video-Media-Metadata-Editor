#include "meta_keys.h"

#define META_KEY_COUNT (9u)

static const meta_key_t g_meta_keys[META_KEY_COUNT] =
{
    { L"title",       MAKE_FOURCC(0xA9, 'n', 'a', 'm'), MAKE_FOURCC('I', 'N', 'A', 'M'), true  },
    { L"artist",      MAKE_FOURCC(0xA9, 'A', 'R', 'T'), MAKE_FOURCC('I', 'A', 'R', 'T'), false },
    { L"album",       MAKE_FOURCC(0xA9, 'a', 'l', 'b'), MAKE_FOURCC('I', 'P', 'R', 'D'), false },
    { L"year",        MAKE_FOURCC(0xA9, 'd', 'a', 'y'), MAKE_FOURCC('I', 'C', 'R', 'D'), false },
    { L"comment",     MAKE_FOURCC(0xA9, 'c', 'm', 't'), MAKE_FOURCC('I', 'C', 'M', 'T'), false },
    { L"genre",       MAKE_FOURCC(0xA9, 'g', 'e', 'n'), MAKE_FOURCC('I', 'G', 'N', 'R'), false },
    { L"encoder",     MAKE_FOURCC(0xA9, 't', 'o', 'o'), MAKE_FOURCC('I', 'S', 'F', 'T'), false },
    { L"description", MAKE_FOURCC('d', 'e', 's', 'c'),  MAKE_FOURCC('I', 'S', 'B', 'J'), false },
    { L"copyright",   MAKE_FOURCC('c', 'p', 'r', 't'),  MAKE_FOURCC('I', 'C', 'O', 'P'), false },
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

const meta_key_t * meta_key_by_avi(uint32_t fourcc)
{
    const meta_key_t * p_found = NULL;
    uint32_t index = 0u;

    for (index = 0u; index < META_KEY_COUNT; index++)
    {
        if (fourcc == g_meta_keys[index].avi_fourcc)
        {
            p_found = &g_meta_keys[index];
            goto cleanup;
        }
    }

cleanup:

    return p_found;
}

void meta_key_print_names(void)
{
    uint32_t index = 0u;

    for (index = 0u; index < META_KEY_COUNT; index++)
    {
        if (0u != index)
        {
            con_write(L", ");
        }
        con_write(g_meta_keys[index].p_name);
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
        new_capacity = (0u == p_tags->capacity) ? 8u : (p_tags->capacity * 2u);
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

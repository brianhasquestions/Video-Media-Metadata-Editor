#include "doc.h"

doc_node_t * doc_node_create(const wchar_t * p_text)
{
    doc_node_t * p_node = NULL;

    p_node = (doc_node_t *)mem_alloc(sizeof(doc_node_t));
    if (NULL == p_node)
    {
        goto cleanup;
    }
    p_node->p_text = str_duplicate((NULL == p_text) ? L"" : p_text);
    if (NULL == p_node->p_text)
    {
        mem_free(p_node);
        p_node = NULL;
        goto cleanup;
    }

cleanup:

    return p_node;
}

static void doc_node_append(doc_node_t * p_parent, doc_node_t * p_child)
{
    if (NULL == p_parent->p_first_child)
    {
        p_parent->p_first_child = p_child;
    }
    else
    {
        p_parent->p_last_child->p_next_sibling = p_child;
    }
    p_parent->p_last_child = p_child;
}

doc_node_t * doc_node_add(doc_node_t * p_parent, const wchar_t * p_text)
{
    doc_node_t * p_node = NULL;

    if (NULL == p_parent)
    {
        goto cleanup;
    }
    p_node = doc_node_create(p_text);
    if (NULL == p_node)
    {
        goto cleanup;
    }
    doc_node_append(p_parent, p_node);

cleanup:

    return p_node;
}

doc_node_t * doc_node_adopt(doc_node_t * p_parent, wchar_t * p_text)
{
    doc_node_t * p_node = NULL;

    if ((NULL == p_parent) || (NULL == p_text))
    {
        mem_free(p_text);
        goto cleanup;
    }
    p_node = (doc_node_t *)mem_alloc(sizeof(doc_node_t));
    if (NULL == p_node)
    {
        mem_free(p_text);
        goto cleanup;
    }
    p_node->p_text = p_text;
    doc_node_append(p_parent, p_node);

cleanup:

    return p_node;
}

void doc_free(doc_node_t * p_root)
{
    doc_node_t * p_child = NULL;
    doc_node_t * p_next = NULL;

    if (NULL == p_root)
    {
        return;
    }
    p_child = p_root->p_first_child;
    while (NULL != p_child)
    {
        p_next = p_child->p_next_sibling;
        doc_free(p_child);
        p_child = p_next;
    }
    mem_free(p_root->p_text);
    mem_free(p_root);
}

static void doc_print_node(const doc_node_t * p_node, uint32_t depth)
{
    const doc_node_t * p_child = NULL;

    con_write_indent(depth);
    con_write_line(p_node->p_text);
    for (p_child = p_node->p_first_child; NULL != p_child; p_child = p_child->p_next_sibling)
    {
        doc_print_node(p_child, depth + 1u);
    }
}

void doc_print(const doc_node_t * p_root)
{
    if (NULL != p_root)
    {
        doc_print_node(p_root, 0u);
    }
}

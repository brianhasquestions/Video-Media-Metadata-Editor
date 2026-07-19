#ifndef DOC_H
#define DOC_H

#include "platform.h"

typedef struct doc_node doc_node_t;

struct doc_node
{
    wchar_t * p_text;
    doc_node_t * p_first_child;
    doc_node_t * p_last_child;
    doc_node_t * p_next_sibling;
};

/*
Summary: Allocates a document node holding a heap copy of the given text.
Inputs: p_text - node label; NULL is treated as empty.
Outputs: Returns the new node, or NULL on failure; release the tree with doc_free.
*/
doc_node_t * doc_node_create(const wchar_t * p_text);

/*
Summary: Creates a child node with a heap copy of the given text and appends it to a parent.
Inputs: p_parent - parent node; p_text - child label.
Outputs: Returns the new child node, or NULL on failure.
*/
doc_node_t * doc_node_add(doc_node_t * p_parent, const wchar_t * p_text);

/*
Summary: Creates a child node that takes ownership of an existing heap string and appends it to a parent.
Inputs: p_parent - parent node; p_text - heap string the node will own and free (freed immediately on failure).
Outputs: Returns the new child node, or NULL on failure.
*/
doc_node_t * doc_node_adopt(doc_node_t * p_parent, wchar_t * p_text);

/*
Summary: Releases a node and every descendant, including their label strings.
Inputs: p_root - root of the subtree to free; NULL is ignored.
Outputs: None.
*/
void doc_free(doc_node_t * p_root);

/*
Summary: Prints a document tree to the console, indenting two spaces per depth level.
Inputs: p_root - root node to print (printed at depth zero with children below it).
Outputs: None.
*/
void doc_print(const doc_node_t * p_root);

#endif

#ifndef FLATTENING_H
#define FLATTENING_H

#include <stdint.h>
#include <stddef.h>

typedef struct Node
{
    uint8_t rgb;
    struct Node *next;

} Node;

typedef struct
{
    Node *head;
    Node *tail;
    size_t size;

} FlattenList;


void initialize_list(FlattenList *list);

void append_value(FlattenList *list, uint8_t value);

void flatten_rgb_image_blocks(
    FlattenList *list,
    const uint8_t *rgb,
    int width,
    int height
);

void display_list(const FlattenList *list);

void free_list(FlattenList *list);

#endif

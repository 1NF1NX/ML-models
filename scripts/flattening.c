#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

#include "flattening.h"


// Initialize linked list
void initialize_list(FlattenList *list)
{
    list->head = NULL;
    list->tail = NULL;
    list->size = 0;
}


// Insert a new RGB channel value
void append_value(FlattenList *list, uint8_t value)
{
    Node *newNode = malloc(sizeof(Node));

    if (newNode == NULL)
    {
        printf("Memory allocation failed!\n");
        exit(EXIT_FAILURE);
    }

    newNode->rgb = value;
    newNode->next = NULL;

    if (list->head == NULL)
    {
        list->head = newNode;
        list->tail = newNode;
    }
    else
    {
        list->tail->next = newNode;
        list->tail = newNode;
    }

    list->size++;
}


// Flatten  
void flatten_rgb_image_blocks(
    FlattenList *list,
    const uint8_t *rgb,
    int width,
    int height)
{
    if (list == NULL || rgb == NULL ||
        width <= 0 || height <= 0)
        return;

    // Move through image block by block
    for (int block_y = 0; block_y < height; block_y += 8)
    {
        for (int block_x = 0; block_x < width; block_x += 8)
        {
            // Move through individual pixels of each block
            for (int y = block_y; y < block_y + 8 && y < height; y++)
            {
                for (int x = block_x; x < block_x + 8 && x < width; x++)
                {
                    size_t index =
                        ((size_t)y * width + x) * 3;

                    // Store R, G, B separately
                    append_value(list, rgb[index]);
                    append_value(list, rgb[index + 1]);
                    append_value(list, rgb[index + 2]);
                }
            }
        }
    }
}


// Display linked list
void display_list(const FlattenList *list)
{
    Node *temp = list->head;

    printf("\nFlattened RGB linked list:\n");

    while (temp != NULL)
    {
        printf("%u -> ", (unsigned int)temp->rgb);

        temp = temp->next;
    }

    printf("NULL\n");

    printf("\nTotal nodes: %zu\n", list->size);
}


// Free allocated memory
void free_list(FlattenList *list)
{
    Node *temp = list->head;

    while (temp != NULL)
    {
        Node *nextNode = temp->next;

        free(temp);

        temp = nextNode;
    }

    list->head = NULL;
    list->tail = NULL;
    list->size = 0;
}

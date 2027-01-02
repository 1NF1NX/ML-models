#ifndef DATASET_ITERATOR_H
#define DATASET_ITERATOR_H

#define MAX_FILENAME 1024

typedef struct
{
    char **filenames;
    int total_images;
    int current_index;
    char *directory_path;
} DatasetIterator;

// Initialize dataset iterator
int dataset_init(DatasetIterator *dataset,
                 const char *directory_path);

// Get next JPG image path
const char *dataset_next(DatasetIterator *dataset);

// Reset iteration
void dataset_reset(DatasetIterator *dataset);

// Release allocated memory
void dataset_free(DatasetIterator *dataset);

#endif

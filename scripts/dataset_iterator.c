#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <dirent.h>

#include "dataset_iterator.h"

static int is_jpg(const char *filename)
{
    const char *ext = strrchr(filename, '.');

    if (ext == NULL)
        return 0;

    return (strcasecmp(ext, ".jpg") == 0 ||
            strcasecmp(ext, ".jpeg") == 0);
}

static int compare_names(const void *a, const void *b)
{
    const char *name1 = *(const char **)a;
    const char *name2 = *(const char **)b;

    return strcasecmp(name1, name2);
}

int dataset_init(DatasetIterator *dataset,
                 const char *directory_path)
{
    DIR *dir;
    struct dirent *entry;

    dataset->filenames = NULL;
    dataset->total_images = 0;
    dataset->current_index = 0;
    dataset->directory_path = strdup(directory_path);

    if (dataset->directory_path == NULL)
        return -1;

    dir = opendir(directory_path);

    if (dir == NULL)
    {
        perror("Cannot open dataset directory");
        free(dataset->directory_path);
        dataset->directory_path = NULL;
        return -1;
    }

    int capacity = 100;

    dataset->filenames =
        malloc(capacity * sizeof(char *));

    if (dataset->filenames == NULL)
    {
        closedir(dir);
        free(dataset->directory_path);
        dataset->directory_path = NULL;
        return -1;
    }

    while ((entry = readdir(dir)) != NULL)
    {
        if (entry->d_name[0] == '.')
            continue;

        if (!is_jpg(entry->d_name))
            continue;

        if (dataset->total_images == capacity)
        {
            capacity *= 2;

            char **temp = realloc(
                dataset->filenames,
                capacity * sizeof(char *)
            );

            if (temp == NULL)
            {
                closedir(dir);
                dataset_free(dataset);
                return -1;
            }

            dataset->filenames = temp;
        }

        dataset->filenames[dataset->total_images] =
            strdup(entry->d_name);

        if (dataset->filenames[dataset->total_images] == NULL)
        {
            closedir(dir);
            dataset_free(dataset);
            return -1;
        }

        dataset->total_images++;
    }

    closedir(dir);

    qsort(dataset->filenames,
          dataset->total_images,
          sizeof(char *),
          compare_names);

    return 0;
}

const char *dataset_next(DatasetIterator *dataset)
{
    static char filepath[MAX_FILENAME * 2];

    if (dataset->current_index >= dataset->total_images)
        return NULL;

    snprintf(filepath, sizeof(filepath),
             "%s/%s",
             dataset->directory_path,
             dataset->filenames[dataset->current_index]);

    dataset->current_index++;

    return filepath;
}

void dataset_reset(DatasetIterator *dataset)
{
    dataset->current_index = 0;
}

void dataset_free(DatasetIterator *dataset)
{
    if (dataset->filenames != NULL)
    {
        for (int i = 0; i < dataset->total_images; i++)
            free(dataset->filenames[i]);

        free(dataset->filenames);
    }

    free(dataset->directory_path);

    dataset->filenames = NULL;
    dataset->directory_path = NULL;
    dataset->total_images = 0;
    dataset->current_index = 0;
}

int main(void)
{
    DatasetIterator dataset;

    // Initialize dataset
    if (dataset_init(&dataset, "/home/ronnie/Documents/IDEC Project/ML-models/datasets/Gun_Detection") != 0)
    {
        printf("Dataset initialization failed!\n");
        return 1;
    }

    printf("Total images found: %d\n\n",
           dataset.total_images);

    const char *image_path;
    int count = 1;

    // Iterate through all images
    while ((image_path = dataset_next(&dataset)) != NULL)
    {
        printf("Image %d: %s\n", count, image_path);

        count++;
    }

    printf("\nDataset iteration completed!\n");

    // Free allocated memory
    dataset_free(&dataset);

    return 0;
}

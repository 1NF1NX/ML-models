#ifndef FILESHUFFLER_H
#define FILESHUFFLER_H

#include <stdio.h>
#include <dirent.h>
#include <stdlib.h>
#include <time.h>

typedef struct {
    char filename[32];
    int digit;
} ImageFile;

extern ImageFile images[60000];
extern int c;
extern char base[255];

int extraction(void);

void shuffling(void);

#endif

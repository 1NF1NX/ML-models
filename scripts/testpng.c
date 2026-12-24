#include "Read_png.h"
#include <stdio.h>
#include <stdlib.h>

int main(void) {
	for(int i = 0; i < 60000; i++ ) {
    printf("Before init\n");
    PNG data = init(i);

    printf("After init\n");
    printf("Digit: %d\n", data.digit);
    printf("Width: %u\n", data.width);
    printf("Height: %u\n", data.height);
    printf("Image pointer: %p\n", (void *)data.image);

    if (data.image != NULL) {
        printf("First pixel: %u\n", data.image[0].r);
    }

    printf("Before free\n");
    free(data.image);
    printf("After free\n");
	}
    return 0;
}

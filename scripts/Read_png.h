#ifndef READ_PNG_H
#define READ_PNG_H

#include <stdint.h>

typedef struct Pixel {
    unsigned char r;
    unsigned char g;
    unsigned char b;
    unsigned char a;
} pix;

typedef struct {
    uint32_t width;
    uint32_t height;
    pix *image;
    int digit;
} PNG;

#ifdef __cplusplus
extern "C" {
#endif

PNG init(int i);

#ifdef __cplusplus
}
#endif

#endif

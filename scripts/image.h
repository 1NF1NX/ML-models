#ifndef IMAGE_H
#define IMAGE_H

#include <stdint.h>
#include <stdbool.h>

typedef struct
{
    uint8_t *data;

    int width;
    int height;

    int padded_width;
    int padded_height;

} ImagePlane;


typedef struct
{
    ImagePlane component[4];
    int num_components;

} ImagePlanes;


void convert_idct_to_pixels(
    const double output[64],
    uint8_t pixels[64]);


bool init_image_planes(
    ImagePlanes *image,
    int num_components,
    int frame_width,
    int frame_height,
    const int H[4],
    const int V[4],
    int Hmax,
    int Vmax,
    int mcu_columns,
    int mcu_rows);


void store_image_block(
    ImagePlane *plane,
    int block_x,
    int block_y,
    const uint8_t pixels[64]);


void free_image_planes(ImagePlanes *image);
uint8_t *convert_ycbcr_to_rgb(ImagePlanes *image);
bool save_rgb_image(
    ImagePlanes *image,
    const char *filename
);


#endif

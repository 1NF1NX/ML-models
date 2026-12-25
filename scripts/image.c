#include <math.h>
#include <stdint.h>
#include <string.h>
#include <stdbool.h>
#include <stdlib.h>
#include "image.h"
#include <stdio.h>

void convert_idct_to_pixels(
    const double output[64],
    uint8_t pixels[64])
{
    for (int i = 0; i < 64; i++)
    {
        int pixel = (int)round(output[i] + 128.0);

        if (pixel < 0)
            pixel = 0;

        if (pixel > 255)
            pixel = 255;

        pixels[i] = (uint8_t)pixel;
    }
}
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
    int mcu_rows)
{
    if (image == NULL || num_components < 1 ||
        num_components > 4 || Hmax <= 0 || Vmax <= 0)
        return false;

    image->num_components = num_components;

    for (int i = 0; i < num_components; i++)
    {
        ImagePlane *plane = &image->component[i];

        plane->width =
            (frame_width * H[i] + Hmax - 1) / Hmax;

        plane->height =
            (frame_height * V[i] + Vmax - 1) / Vmax;

        plane->padded_width = mcu_columns * H[i] * 8;
        plane->padded_height = mcu_rows * V[i] * 8;

        size_t total =
            (size_t)plane->padded_width * plane->padded_height;

        plane->data = calloc(total, sizeof(uint8_t));

        if (plane->data == NULL)
        {
            free_image_planes(image);
            return false;
        }
    }

    return true;
}


void store_image_block(
    ImagePlane *plane,
    int block_x,
    int block_y,
    const uint8_t pixels[64])
{
    int start_x = block_x * 8;
    int start_y = block_y * 8;

    for (int y = 0; y < 8; y++)
    {
        for (int x = 0; x < 8; x++)
        {
            int destination_x = start_x + x;
            int destination_y = start_y + y;

            if (destination_x < plane->padded_width &&
                destination_y < plane->padded_height)
            {
                plane->data[
                    destination_y * plane->padded_width +
                    destination_x
                ] = pixels[y * 8 + x];
            }
        }
    }
}


void free_image_planes(ImagePlanes *image)
{
    for (int i = 0; i < image->num_components; i++)
    {
        free(image->component[i].data);
        image->component[i].data = NULL;
    }

    image->num_components = 0;
}
static uint8_t clamp_pixel(double value)
{
    if (value < 0)
        return 0;

    if (value > 255)
        return 255;

    return (uint8_t)round(value);
}

uint8_t *convert_ycbcr_to_rgb(ImagePlanes *image)
{
    if (image == NULL || image->num_components < 3)
        return NULL;

    ImagePlane *Y  = &image->component[0];
    ImagePlane *Cb = &image->component[1];
    ImagePlane *Cr = &image->component[2];

    if (Y->data == NULL || Cb->data == NULL || Cr->data == NULL)
        return NULL;

    int width = Y->width;
    int height = Y->height;

if (width <= 0 || height <= 0 ||
    Y->padded_width < width ||
    Y->padded_height < height ||
    Cb->width <= 0 || Cb->height <= 0 ||
    Cr->width <= 0 || Cr->height <= 0 ||
    Cb->padded_width < Cb->width ||
    Cb->padded_height < Cb->height ||
    Cr->padded_width < Cr->width ||
    Cr->padded_height < Cr->height)
    return NULL;

    size_t total_pixels = (size_t)width * height;

    if (total_pixels > SIZE_MAX / 3)
        return NULL;

     uint8_t *rgb = malloc(total_pixels * 3);

    if (rgb == NULL)
        return NULL;

    for (int y = 0; y < height; y++)
    {
        for (int x = 0; x < width; x++)
        {
            // Find corresponding chroma coordinates
            int cx = x * Cb->width / width;
            int cy = y * Cb->height / height;

            double Y_value =
                Y->data[y * Y->padded_width + x];

            double Cb_value =
                Cb->data[cy * Cb->padded_width + cx] - 128.0;

            double Cr_value =
                Cr->data[cy * Cr->padded_width + cx] - 128.0;

            // Convert YCbCr into RGB
            double R = Y_value + 1.402 * Cr_value;

            double G = Y_value
                     - 0.344136 * Cb_value
                     - 0.714136 * Cr_value;

            double B = Y_value + 1.772 * Cb_value;

            // Find the RGB array position
            size_t index =
                ((size_t)y * width + x) * 3;

            rgb[index]     = clamp_pixel(R);
            rgb[index + 1] = clamp_pixel(G);
            rgb[index + 2] = clamp_pixel(B);
        }
    }

    return rgb;
}

bool save_rgb_image(ImagePlanes *image, const char *filename)
{
    if (image == NULL || filename == NULL)
        return false;

    uint8_t *rgb = convert_ycbcr_to_rgb(image);

    if (rgb == NULL)
        return false;

    int width = image->component[0].width;
    int height = image->component[0].height;

    FILE *fp = fopen(filename, "wb");

    if (fp == NULL)
    {
        free(rgb);
        return false;
    }

    fprintf(fp, "P6\n%d %d\n255\n", width, height);

    size_t total_pixels = (size_t)width * height;

    size_t written = fwrite(
        rgb,
        sizeof(uint8_t),
        total_pixels * 3,
        fp
    );

    fclose(fp);

    free(rgb);

    return written == total_pixels * 3;
}

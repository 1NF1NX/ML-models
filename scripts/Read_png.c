/*
 * Structure of a PNG image
 

 first 33 bytes
┌───────────────┬───────────────┐
│ Offset        │ Meaning       │
├───────────────┼───────────────┤
│ 00 - 07       │ PNG signature │
│ 08 - 0B       │ IHDR length   │
│ 0C - 0F       │ "IHDR"        │
│ 10 - 1C       │ IHDR data     │
│ 1D - 20       │ IHDR CRC      │
└───────────────┴───────────────┘

after 33 bytes
┌──────────────┐
│ 4 bytes      │ length
├──────────────┤
│ 4 bytes      │ "IDAT"
├──────────────┤
│ N bytes      │ compressed data
├──────────────┤
│ 4 bytes      │ CRC
└──────────────┘

*/

#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <unistd.h>

#include "fileshuffler.h"
#include "Read_png.h"
//#include "filepicker.h"

#include <zlib.h>

typedef struct IHDR {
    unsigned char signature[8];
    unsigned char length[4];
    unsigned char data[13];
    unsigned char crc[4];
} ihdr;

typedef struct IDAT {
    unsigned char length[4];
    unsigned char type[4];
    unsigned char *data;
    unsigned char crc[4];
    struct IDAT *next;
} idat;


// Convert four big-endian bytes into an integer
uint32_t read_uint32(unsigned char *b) {
    return ((uint32_t)b[0] << 24) |
           ((uint32_t)b[1] << 16) |
           ((uint32_t)b[2] << 8) |
           b[3];
}


// Read IDAT chunks
idat *Readpixel(FILE *fp) {
    idat *head = NULL;
    idat *ptr = NULL;

    while (1) {
        unsigned char length_bytes[4];
        unsigned char type[4];

        if (fread(length_bytes, 1, 4, fp) != 4)
            break;

        if (fread(type, 1, 4, fp) != 4)
            break;

        uint32_t length = read_uint32(length_bytes);

        // IDAT
        if (memcmp(type, "IDAT", 4) == 0) {
            idat *chunk = malloc(sizeof(idat));

            if (!chunk)
                return head;

            memcpy(chunk->length, length_bytes, 4);
            memcpy(chunk->type, type, 4);

            chunk->data = malloc(length ? length : 1);

            if (!chunk->data) {
                free(chunk);
                return head;
            }

            if (fread(chunk->data, 1, length, fp) != length) {
                free(chunk->data);
                free(chunk);
                return head;
            }

            if (fread(chunk->crc, 1, 4, fp) != 4) {
                free(chunk->data);
                free(chunk);
                return head;
            }

            chunk->next = NULL;

            if (head == NULL) {
                head = chunk;
                ptr = chunk;
            } else {
                ptr->next = chunk;
                ptr = chunk;
            }
        }

        // IEND
        else if (memcmp(type, "IEND", 4) == 0) {
            fseek(fp, 4, SEEK_CUR);
            break;
        }

        // Skip other chunks
        else {
            if (fseek(fp, (long)length + 4, SEEK_CUR) != 0)
                break;
        }
    }

    return head;
}


// Paeth predictor for PNG filter 4
int paeth(int a, int b, int c) {
    int p = a + b - c;

    int pa = abs(p - a);
    int pb = abs(p - b);
    int pc = abs(p - c);

    if (pa <= pb && pa <= pc)
        return a;

    if (pb <= pc)
        return b;

    return c;
}


// Free IDAT linked list
void free_chunks(idat *chunk) {
    while (chunk != NULL) {
        idat *next = chunk->next;

        free(chunk->data);
        free(chunk);

        chunk = next;
    }
}


// Decode PNG
int decompress(idat *chunk, ihdr p, pix **image, uint32_t *width, uint32_t *height) {

    *width = read_uint32(p.data);
    *height = read_uint32(p.data + 4);

    uint8_t bit_depth = p.data[8];
    uint8_t color_type = p.data[9];
    uint8_t interlace = p.data[12];

    int channel = 0;

    printf("Width: %u\n", *width);
    printf("Height: %u\n", *height);
    printf("Bit depth: %u\n", bit_depth);
    printf("Color type: %u\n", color_type);

    // Currently supporting 8-bit PNGs only
    if (bit_depth != 8) {
        printf("Unsupported bit depth\n");
        return 1;
    }

    // Currently supporting non-interlaced PNGs only
    if (interlace != 0) {
        printf("Interlaced PNG is not supported\n");
        return 1;
    }

    // Determine number of channels
    switch (color_type) {

        case 0:
            // Grayscale
            channel = 1;
            break;

        case 2:
            // RGB
            channel = 3;
            break;

        case 3:
            // Indexed color requires PLTE handling
            printf("Indexed PNG is not supported yet\n");
            return 1;

        case 4:
            // Grayscale + Alpha
            channel = 2;
            break;

        case 6:
            // RGBA
            channel = 4;
            break;

        default:
            printf("Unknown color type\n");
            return 1;
    }

    if (*width == 0 || *height == 0)
        return 1;

    // Calculate decompressed image size
    if ((size_t)*width > (SIZE_MAX - 1) / channel)
        return 1;

    size_t row_bytes = (size_t)*width * channel;

    if ((size_t)*height > SIZE_MAX / (row_bytes + 1))
        return 1;

    size_t output_size = (row_bytes + 1) * (*height);

    if (output_size > UINT_MAX)
        return 1;

    // Combine all IDAT data into one compressed buffer
    unsigned char *compressed = NULL;
    size_t compressed_size = 0;

    while (chunk != NULL) {

        uint32_t length = read_uint32(chunk->length);

        if (length > SIZE_MAX - compressed_size) {
            free(compressed);
            return 1;
        }

        unsigned char *temp = realloc(
            compressed,
            compressed_size + length
        );

        if (!temp) {
            free(compressed);
            return 1;
        }

        compressed = temp;

        memcpy(
            compressed + compressed_size,
            chunk->data,
            length
        );

        compressed_size += length;
        chunk = chunk->next;
    }

    if (compressed_size == 0 || compressed_size > UINT_MAX) {
        free(compressed);
        return 1;
    }

    // Allocate decompressed output
    unsigned char *output = malloc(output_size);

    if (!output) {
        free(compressed);
        return 1;
    }

    // Zlib decompression
    z_stream strm = {0};

    int ret = inflateInit(&strm);

    if (ret != Z_OK) {
        printf("inflateInit failed\n");
        free(compressed);
        free(output);
        return 1;
    }

    strm.next_in = compressed;
    strm.avail_in = (uInt)compressed_size;

    strm.next_out = output;
    strm.avail_out = (uInt)output_size;

    ret = inflate(&strm, Z_FINISH);

    printf("inflate returned: %d\n", ret);
    printf("Bytes produced: %lu\n", (unsigned long)strm.total_out);

    inflateEnd(&strm);
    free(compressed);

    if (ret != Z_STREAM_END || strm.total_out != output_size) {
        printf("Decompression failed or output size is incorrect\n");
        free(output);
        return 1;
    }

    // --------------------------------
    // PNG FILTER RECONSTRUCTION
    // --------------------------------

    int bpp = channel;

    for (uint32_t y = 0; y < *height; y++) {

        size_t row_start = (size_t)y * (row_bytes + 1);

        unsigned char filter = output[row_start];

        unsigned char *current = output + row_start + 1;

        unsigned char *previous = NULL;

        if (y > 0) {
            previous = output + row_start - row_bytes;
        }

        if (filter > 4) {
            printf("Invalid PNG filter: %u\n", filter);
            free(output);
            return 1;
        }

        for (size_t x = 0; x < row_bytes; x++) {

            int left = 0;
            int up = 0;
            int upper_left = 0;

            if (x >= (size_t)bpp)
                left = current[x - bpp];

            if (previous != NULL)
                up = previous[x];

            if (previous != NULL && x >= (size_t)bpp)
                upper_left = previous[x - bpp];

            switch (filter) {

                case 0:
                    // None
                    break;

                case 1:
                    // Sub
                    current[x] = (unsigned char)(
                        current[x] + left
                    );
                    break;

                case 2:
                    // Up
                    current[x] = (unsigned char)(
                        current[x] + up
                    );
                    break;

                case 3:
                    // Average
                    current[x] = (unsigned char)(
                        current[x] + (left + up) / 2
                    );
                    break;

                case 4:
                    // Paeth
                    current[x] = (unsigned char)(
                        current[x] + paeth(
                            left,
                            up,
                            upper_left
                        )
                    );
                    break;
            }
        }
    }

    // --------------------------------
    // CONVERT RAW BYTES INTO PIXELS
    // --------------------------------

    if ((size_t)*width * (*height) > SIZE_MAX / sizeof(pix)) {
        free(output);
        return 1;
    }

    *image = malloc(
        (size_t)*width * (*height) * sizeof(pix)
    );

    if (!*image) {
        free(output);
        return 1;
    }

    for (uint32_t y = 0; y < (*height); y++) {

        size_t row_start = (size_t)y * (row_bytes + 1) + 1;

        for (uint32_t x = 0; x < (*width); x++) {

            size_t i = row_start + (size_t)x * channel;
            size_t index = (size_t)y * (*width) + x;

            switch (color_type) {

                case 0:
                    // Grayscale
		    (*image)[index].r = output[i];
                    (*image)[index].g = output[i];
                    (*image)[index].b = output[i];
                    (*image)[index].a = 255;
                    break;

                case 2:
                    // RGB
                    (*image)[index].r = output[i];
                    (*image)[index].g = output[i + 1];
                    (*image)[index].b = output[i + 2];
                    (*image)[index].a = 255;
                    break;

                case 4:
                    // Grayscale + Alpha
                    (*image)[index].r = output[i];
                    (*image)[index].g = output[i];
                    (*image)[index].b = output[i];
                    (*image)[index].a = output[i + 1];
                    break;

                case 6:
                    // RGBA
                    (*image)[index].r = output[i];
                    (*image)[index].g = output[i + 1];
                    (*image)[index].b = output[i + 2];
                    (*image)[index].a = output[i + 3];
                    break;
            }
        }
    }

    // Display a small sample of decoded pixels
    printf("\nFirst 10 decoded pixels:\n");

    size_t total_pixels = (size_t)(*width) * (*height);
    size_t sample = total_pixels < 10 ? total_pixels : 10;

    for (size_t i = 0; i < sample; i++) {
        printf(
            "(%u, %u, %u, %u) ",
            (*image)[i].r,
            (*image)[i].g,
            (*image)[i].b,
            (*image)[i].a
        );
    }

    printf("\n");

//    free(image);
    free(output);

    return 0;
}


/*
*--------------------------------------*
-----------------------------------------
Initilization function
-----------------------------------------
*--------------------------------------*
*/
PNG init(int i) {
//int main(int argc, char *argv[]) {
/*
int main(void) {
	extraction();
	shuffling();
   for(int i = 0; i < c; i++) {
   */
	   printf("========Images processed: %d========",i);
//	   if((i+1) % 18000 == 0) {
//		printf("Processed %d images. Resting...\n", i + 1);
  //     	   	sleep(120);
  // }  
   // const char *filename = argc > 1 ? argv[1] : "cnn_rgb_example.png";
   // char *filename = pick_random_file();
    if(i == 0) {
	extraction();
	shuffling();
    }		
    PNG data = {0};

    char filename[255]; 
    printf("Digit: %d\n", images[i].digit);
printf("Filename: '%s'\n", images[i].filename);
    snprintf(filename, sizeof(filename), "%s%d/%s",base, images[i].digit, images[i].filename);
    printf("Path: '%s'\n", filename);
    printf("Path length: %zu\n", strlen(filename));
/*
for (int i = 0; filename[i] != '\0'; i++) {
    printf("%d ", (unsigned char)filename[i]);
}
printf("\n");
*/
    FILE *fp = fopen(filename, "rb");

    if (fp == NULL) {
        printf("Could not open file! %s\n", filename);
        return data;
    }

    ihdr p;

    unsigned char ihdr_type[4];

    // Read PNG header
    if (fread(p.signature, 1, 8, fp) != 8 ||
        fread(p.length, 1, 4, fp) != 4 ||
        fread(ihdr_type, 1, 4, fp) != 4 ||
        fread(p.data, 1, 13, fp) != 13 ||
        fread(p.crc, 1, 4, fp) != 4) {

        printf("Could not read PNG header\n");
        fclose(fp);
        return data;
    }

    // Validate PNG signature
    unsigned char signature[8] = {
        137, 80, 78, 71, 13, 10, 26, 10
    };

    if (memcmp(p.signature, signature, 8) != 0 ||
        memcmp(ihdr_type, "IHDR", 4) != 0 ||
        read_uint32(p.length) != 13) {

        printf("Invalid PNG file\n");
        fclose(fp);
        return data;
    }

    // Read IDAT chunks
    idat *head = Readpixel(fp);

    if (head == NULL) {
        printf("No IDAT data found\n");
        fclose(fp);
        return data;
    }
    pix *image = NULL;
    uint32_t width = 0;
    uint32_t height = 0;
    int result = decompress(head, p, &image, &width, &height);
    if (result != 0) {
    free(image);
    free_chunks(head);
    fclose(fp);
    return data;
}

    printf("\n==========CHECKING===========\nWidth: %d\nHeight: %d\n==============CHECKING===========\n", width, height);
    free_chunks(head);
    data.width = width;
    data.height = height;
    data.image = image;
    data.digit = images[i].digit;
    fclose(fp);   // }
    printf("\n===File reading completed===\n");
    return data;
}

#ifndef JPEG_RECONSTRUCT_H
#define JPEG_RECONSTRUCT_H

#include <stdint.h>

void dequantize_block(
    const int coefficients[64],
    const uint16_t quant_table[64],
    int dequantized[64]
);

void inverse_dct(const double input[64], double output[64]);

void dequantize_block(
    const int coefficients[64],
    const uint16_t quant_table[64],
    int dequantized[64]
);
#endif

#include <stdio.h>
#include "jpeg_reconstruct.h"
#include <math.h>

#define PI 3.141559265358979323846

void dequantize_block(
    const int coefficients[64],
    const uint16_t quant_table[64],
    int dequantized[64]
)
{
    for (int i = 0; i < 64; i++)
    {
        dequantized[i] = coefficients[i] * quant_table[i];
    }
printf("\n======dequantize blockExecuted=======\n");
}
void inverse_dct(const double input[64], double output[64])
{
    for (int x = 0; x < 8; x++)
    {
        for (int y = 0; y < 8; y++)
        {
            double sum = 0.0;

            for (int u = 0; u < 8; u++)
            {
                for (int v = 0; v < 8; v++)
                {
                    double Cu = (u == 0) ? 1.0 / sqrt(2.0) : 1.0;
                    double Cv = (v == 0) ? 1.0 / sqrt(2.0) : 1.0;

                    double cos1 = cos(((2*x + 1)*u*PI)/16.0);
                    double cos2 = cos(((2*y + 1)*v*PI)/16.0);

                    sum += Cu * Cv *
                           input[u*8 + v] *
                           cos1 * cos2;
                }
            }

            output[x*8 + y] = sum / 4.0;
        }
    }

    printf("\n===========inversed dct executed============\n");
}

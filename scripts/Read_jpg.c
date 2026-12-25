#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include "jpeg_reconstruct.h"
#include "image.h"
#include <stdlib.h>
#include "flattening.h"

#define MAX_QTABLES 4

typedef struct {
    uint16_t values[MAX_QTABLES][64];
    bool defined[MAX_QTABLES];
} QuantTables;

typedef struct {
     unsigned char component_id;
     unsigned char sampling_factor;
     unsigned char qt_id;
} Component;

typedef struct{
      unsigned char precision;
      uint16_t width;
      uint16_t height;
      unsigned char num_components;
      Component components[4];
} FrameInfo;

#define MAX_HTABLES 4

typedef struct {
       bool defined;

       unsigned char code_counts[16];
       unsigned char symbols[256];
     
       uint16_t codes[256];
       unsigned char code_lengths[256];

       int symbol_count;
} HuffmanTable;

typedef struct {
    unsigned char component_id;
    unsigned char table_selector;
} ScanComponent;

typedef struct {
    unsigned char num_components;
    ScanComponent components[4];

    unsigned char spectral_start;
   unsigned char spectral_end;
    unsigned char successive_approx;
} ScanInfo;

typedef struct{
        HuffmanTable dc[MAX_HTABLES];
        HuffmanTable ac[MAX_HTABLES];
} HuffmanTables;

typedef struct
{
    FILE *fp;
    unsigned int buffer;
    int bits_left;
    bool error;
    int marker;
} BitReader;

int read_entropy_byte(BitReader *br)
{
    int byte = fgetc(br->fp);

    if (byte == EOF)
    {
        br->error = true;
        return -1;
    }

    if (byte == 0xFF)
    {
        int next = fgetc(br->fp);

        if (next == EOF)
        {
            br->error = true;
            return -1;
        }

        while (next == 0xFF)
        {
            next = fgetc(br->fp);

            if (next == EOF)
            {
                br->error = true;
                return -1;
            }
        }

        if (next == 0x00)
        {
            return 0xFF;
        }

        br->marker = next;
        return -1;
    }

    return byte;
}
int get_bit(BitReader *br)
{
        if(br->bits_left == 0)
        {
           int byte = read_entropy_byte(br);

           if (byte == -1)
           {
             return -1;
           }
           br->buffer = (unsigned int)byte;
           br->bits_left = 8;
     }

     int bit =(br->buffer >> 7) & 1;
     br->buffer <<= 1;
     br->bits_left--;

     return bit;
  }

int get_bits(BitReader *br, int count)
{
       if(count < 1 || count > 16)
       {
          return -1;
        }
        int value = 0;

        for(int i=0; i< count; i++)
        {
            int bit = get_bit(br);

            if(bit == -1)
            {
              return -1;
             }
            value = (value << 1) | bit;
         }
       return value;
      }

int decode_huffman_symbol(BitReader *br, HuffmanTable *ht)
{

    if (ht == NULL || !ht->defined ||
        ht->symbol_count <= 0 || ht->symbol_count > 256)
    {
        printf("Invalid or undefined Huffman table!\n");
        return -1;
    }

    uint32_t code = 0;

    for (int length = 1; length <= 16; length++)
    {
        int bit = get_bit(br);

        if (bit == -1)
        {

            return -1;
        }

        code = (code << 1) | bit;

        for (int i = 0; i < ht->symbol_count; i++)
        {
            if (ht->code_lengths[i] == length &&
                ht->codes[i] == code)
            {
                return ht->symbols[i];
            }
        }
    }

    printf("Invalid Huffman code!\n");
    return -1;
}

bool receive_extend(BitReader *br, int size, int *result)
{
    if (size == 0)
    {
        *result = 0;
        return true;
    }

    if (size < 0 || size > 16)
        return false;

    int value = get_bits(br, size);

    if (value == -1)
        return false;

    int threshold = 1 << (size - 1);

    if (value < threshold)
    {
        value -= (1 << size) - 1;
    }

    *result = value;

    return true;
}

bool decode_dc_coefficient(
    BitReader *br,
    HuffmanTable *dc_table,
    int *previous_dc,
    int *dc_value)
{
    // Step 1: Decode the DC Huffman symbol
    int category = decode_huffman_symbol(br, dc_table);

    if (category < 0 || category > 11)
    {
        printf("Invalid DC category!\n");
        return false;
    }

    // Step 2: Decode the signed DC difference
    int difference;

    if (!receive_extend(br, category, &difference))
    {
        printf("Error reading DC difference!\n");
        return false;
    }

    // Step 3: Reconstruct the actual DC coefficient
    *dc_value = *previous_dc + difference;

    // Step 4: Update the previous DC value
    *previous_dc = *dc_value;

    return true;
}

bool read_sof0(FILE *fp,int length,FrameInfo *frame)
{
      if(length < 8)
         return false;

      unsigned char h1,h2,w1,w2;

      if(fread(&frame ->precision,1,1,fp) !=1)
        return false;

      if(fread(&h1, 1, 1, fp) != 1 ||
         fread(&h2, 1, 1, fp) != 1 ||
         fread(&w1, 1, 1, fp) != 1 ||
         fread(&w2, 1, 1, fp) != 1)
         return false;

      frame->height = ((uint16_t)h1 <<8) | h2;
      frame->width =((uint16_t)w1 << 8) | w2;

      if (fread(&frame->num_components, 1, 1, fp) != 1)
         return false;

      if (frame->num_components > 4 ||
          length != 8+3 * frame->num_components)
          return false;
     
      for(int i = 0; i < frame->num_components; i++)
      {
          Component *c = &frame->components[i];

          if(fread(&c->component_id, 1, 1,fp) != 1 ||
             fread(&c->sampling_factor, 1, 1, fp) != 1 ||
             fread(&c->qt_id, 1, 1, fp) != 1)
             return false;
       }
       
       printf("\nSOF0 Information\n");
       printf("Precision:%u\n",frame->precision);
       printf("Width: %u\n", frame->width);
       printf("Height: %u\n", frame->height);
       printf("Components: %u\n", frame->num_components);

       for(int i=0; i<frame->num_components;i++)
       {
           printf("\nComponents %d\n",i+1);
           printf("Component ID :%u\n",frame->components[i].component_id);
           printf("Sampling factor: %X\n",frame->components[i].sampling_factor);
           printf("Quantization table ID: %u\n",frame->components[i].qt_id);
        }
        return true;
 }

bool decode_ac_coefficients(
    BitReader *br,
    HuffmanTable *ac_table,
    int coefficients[64])
{
    int k = 1;

    while (k < 64)
    {
        // Step 1: Decode the AC Huffman symbol
        int symbol = decode_huffman_symbol(br, ac_table);

        if (symbol < 0)
        {
            printf("AC Huffman decoding failed!\n");
            return false;
        }

        // Separate Run and Size
        int run = (symbol >> 4) & 0x0F;
        int size = symbol & 0x0F;

        // Step 2: End of Block
        if (run == 0 && size == 0)
        {
            break;
        }

        // Step 3: Zero Run Length
        if (run == 15 && size == 0)
        {
            if (k + 16 > 64)
            {
                printf("Invalid AC zero run!\n");
                return false;
            }

            k += 16;
            continue;
        }

        // Step 4: Validate coefficient size
        if (size == 0 || size > 10)
        {
            printf("Invalid AC coefficient size!\n");
            return false;
        }

        // Step 5: Skip the required zero positions
        k += run;

        if (k >= 64)
        {
            printf("AC coefficient position exceeded block!\n");
            return false;
        }

        // Step 6: Decode the signed AC coefficient
        int value;

        if (!receive_extend(br, size, &value))
        {
            printf("Error reading AC coefficient!\n");
            return false;
        }

        // Store coefficient in JPEG zigzag order
        coefficients[k] = value;

        k++;
    }

    return true;
}

bool decode_block(
    BitReader *br,
    HuffmanTable *dc_table,
    HuffmanTable *ac_table,
    int *previous_dc,
    int coefficients[64])
{
    // Initially, all 64 coefficients are zero
    for (int i = 0; i < 64; i++)
    {
        coefficients[i] = 0;
    }

    // Decode DC coefficient
    if (!decode_dc_coefficient(
            br,
            dc_table,
            previous_dc,
            &coefficients[0]))
    {
        return false;
    }

    // Decode AC coefficients
    if (!decode_ac_coefficients(
            br,
            ac_table,
            coefficients))
    {
        return false;
    }

    return true;
}

void zigzag_reorder(
    const int input[64],
    int output[64]
)
{
    static const int zigzag[64] = {
         0,  1,  8, 16,  9,  2,  3, 10,
        17, 24, 32, 25, 18, 11,  4,  5,
        12, 19, 26, 33, 40, 48, 41, 34,
        27, 20, 13,  6,  7, 14, 21, 28,
        35, 42, 49, 56, 57, 50, 43, 36,
        29, 22, 15, 23, 30, 37, 44, 51,
        58, 59, 52, 45, 38, 31, 39, 46,
        53, 60, 61, 54, 47, 55, 62, 63
    };

    for (int i = 0; i < 64; i++)
    {
        output[zigzag[i]] = input[i];
    }
}

bool read_dqt (FILE *fp, int length, QuantTables *qt) {
	int remaining = length - 2;
	
	while (remaining > 0) {
		unsigned char info;
		
		if (fread(&info, 1, 1, fp) != 1)
			return false;
			
       		remaining --;
       		
        	int precision = info >> 4;
        	int table_id = info & 0x0F;
        	
        	if (table_id >= MAX_QTABLES || precision > 1) {
            		printf("Invalid quantization table\n");
            		return false;
        	}
        	
        	int bytes_per_value = (precision == 0) ? 1 : 2;

        	if (remaining < 64 * bytes_per_value) {
            		printf("Invalid DQT segment length\n");
            		return false;
        	}
        	
        	for (int i = 0; i < 64; i++) {
            		unsigned char b1, b2 = 0;
            		
            		if (fread(&b1, 1, 1, fp) != 1)
               			return false;
               			
          		uint16_t value;
          		
        		if(precision == 0){
        			value = b1;
       	 		} else {
            			if (fread(&b2, 1, 1, fp) != 1)
            			return false;
            		value = ((uint16_t)b1 << 8) | b2;
        	}
        	
        	qt->values[table_id][i] = value;
        }
        
        remaining -= 64 * bytes_per_value;
        qt->defined[table_id] = true;
        
        printf("Quantization Table %d:\n", table_id);
        
        for (int i = 0; i <64; i++) {
        	printf("%u",(unsigned int)qt->values[table_id][i]);
        	if((i+1) % 8 == 0)
            		printf("\n");
        }
    }
    
    return true;
}

bool skip_bytes(FILE *fp, int count)
{
    for (int i = 0; i < count; i++)
    {
        if (fgetc(fp) == EOF)
            return false;
    }

    return true;
}

#define LENGTH(fp) do{ \
unsigned char b1; \
unsigned char b2; \
fread(&b1,1,1,fp); \
fread(&b2,1,1,fp); \
length=(b1<<8)|b2; \
printf("length = %d\n",length); \
}while(0)

bool build_huffman_codes(HuffmanTable *ht)
{
   uint32_t code = 0;
   int index = 0;

   for (int length =1; length <=16; length++)
   {
       int count = ht ->code_counts[length - 1];

       //Check whether the codes fit within the length 
        if(code + count > (1U << length))
        {
            printf("Invalid Huffman code lengths!\n");
            return false;
         }
       //Generating codes of the current length
        for (int i = 0; i< count; i++)
        {
            ht->codes[index] = (uint16_t)code;
            
            ht->code_lengths[index] = length;
            
            code++;
            index++;
         }
        //Preparing the starting code for the next length 
        code <<= 1;
      }
      if(index != ht->symbol_count)
         return false;

      printf("Canonical Huffman codes generated successfully!\n");

      return true;
}

bool read_dht(FILE *fp, int length, HuffmanTables *ht)
{ 
   int remaining = length - 2;

   while (remaining > 0)
   {
     unsigned char info ;
     
     if (remaining < 17)
         return false;
     
     if(fread(&info, 1, 1, fp) != 1)
        return false;
     remaining--;

     int table_class = info >> 4;
     int table_id = info & 0x0F;

     if (table_class > 1 || table_id >= MAX_HTABLES)
     {
         printf("Invalid Huffman table information!\n");
         return false;
      }
      HuffmanTable *table;

     if(table_class == 0)
        table = &ht -> dc[table_id];
     else
        table = &ht -> ac[table_id];

     int total_symbols = 0;

     //Reading the 16 code counts 
     for (int i=0;i<16; i++)
     {
         if(fread(&table->code_counts[i], 1, 1, fp) != 1)
            return false;

         total_symbols += table->code_counts[i];
      }
      remaining -=16;

      if (total_symbols > 256 || total_symbols > remaining )
      {
         printf("Invalid Huffman table length !\n");
         return false;
       }

      //Reading the symbols 
       if(fread(table->symbols , 1, total_symbols, fp)
           !=(size_t)total_symbols)
       {
           return false;
        }
        remaining -= total_symbols;
    
        table->symbol_count = total_symbols;
        
       //Generate canonical Huffman codes 
       if(!build_huffman_codes(table))
          return false;

       table->defined = true;

       printf("\nHuffman Table Information\n");

       printf("Table Class: %s\n",
               table_class == 0 ? "DC" : "AC");

       printf("Table ID : %d\n",table_id);

       printf("Total Symbols: %d\n", total_symbols);

       printf("\nGenerated Huffman Codes:\n");

       for(int i = 0 ;i < total_symbols; i++)
       {
          printf("Symbol : %u | Code:",
                 table->symbols[i]);

          for(int bit = table->code_lengths[i] - 1;              bit >= 0; bit--)
          {
           printf("%u",
                   (table->codes[i] >> bit) & 1U);
           }
           printf(" | Length: %u\n",
                  table->code_lengths[i]);
         }
      }
     return true;
}

bool read_sos(FILE *fp, int length,
              FrameInfo *frame,
              HuffmanTables *ht,
              ScanInfo *scan)
{
    // Checking whether the SOS segment has a valid length
    if (length < 6)
        return false;

    // Reading the number of components
    if (fread(&scan->num_components, 1, 1, fp) != 1)
        return false;

    if (scan->num_components == 0 ||
        scan->num_components > 4 ||
        length != 6 + 2 * scan->num_components)
        return false;

    printf("\n========== SOS INFORMATION ==========\n");

    printf("Number of components: %u\n",
           scan->num_components);

    // Reading information about each component
    for (int i = 0; i < scan->num_components; i++)
    {
        ScanComponent *c = &scan->components[i];

        if (fread(&c->component_id, 1, 1, fp) != 1 ||
            fread(&c->table_selector, 1, 1, fp) != 1)
            return false;

        // Separating the DC and AC table numbers
        int dc_id = c->table_selector >> 4;
        int ac_id = c->table_selector & 0x0F;

        printf("\nComponent ID: %u\n", c->component_id);
        printf("DC Huffman Table: %d\n", dc_id);
        printf("AC Huffman Table: %d\n", ac_id);

        // Checking whether the required Huffman tables exist
        if (dc_id >= MAX_HTABLES || ac_id >= MAX_HTABLES)
            return false;

        if (!ht->dc[dc_id].defined ||
            !ht->ac[ac_id].defined)
        {
            printf("Required Huffman table is missing!\n");
            return false;
        }

        // Checking whether this component exists in SOF0
        bool found = false;

        for (int j = 0; j < frame->num_components; j++)
        {
            if (frame->components[j].component_id == c->component_id)
            {
                found = true;
                break;
            }
        }

        if (!found)
        {
            printf("Unknown component ID!\n");
            return false;
        }
    }

    // Reading the final three SOS values
    if (fread(&scan->spectral_start, 1, 1, fp) != 1 ||
        fread(&scan->spectral_end, 1, 1, fp) != 1 ||
        fread(&scan->successive_approx, 1, 1, fp) != 1)
        return false;

    printf("\nSpectral Start: %u\n", scan->spectral_start);
    printf("Spectral End: %u\n", scan->spectral_end);
    printf("Successive Approximation: %u\n",
           scan->successive_approx);

    printf("\nSOS information read successfully!\n");
    printf("=====================================\n");

    return true;
}
 
bool read_marker(FILE *fp, QuantTables *qt,FrameInfo *frame,HuffmanTables *ht,ScanInfo *scan, bool *scan_started)
{

   *scan_started = false;

	unsigned char byte;
	
	fread(&byte, 1, 1, fp);
	printf("%X\n", byte);
	
	int length;
	unsigned char b1, b2;
	
	switch(byte){
		case 0xD8:
			printf("SOI (Start of image)\n");
			break;

       		case 0xE0:
       			printf("APPO (JFIF)\n");
       			LENGTH(fp);

                        if(length < 2 || !skip_bytes(fp, length - 2))
                           return false;

       			break;
        
       		case 0xE1:
       			printf("APP1 (EXIF)\n");
			LENGTH(fp);

                        if(length < 2 || !skip_bytes(fp, length - 2))
                           return false;
       			break;
       			
      	 	case 0xDB:
    			printf("DQT (Define Quantization Table)\n");
    			LENGTH(fp);

    			if (read_dqt(fp, length, qt)) {
        			printf("DQT table read successfully!\n");
    			} else {
        			printf("DQT table reading failed!\n");
        			return false;
    			}
    			break;
       			
     	  	case 0xC0:
       			printf("SOF0 (Start OF Frame)\n");
			LENGTH(fp);

                        if(!read_sof0(fp,length,frame))
                           return false;
       			break;

       		
      	 	case 0xC4:
       			printf("DHT (Define Huffman Table)\n");
			LENGTH(fp);
     
                        if(!read_dht(fp, length, ht))
                        {
                          printf("DHT reading failed!\n");
                          return false;
                        }

                        printf("DHT tables read successsfully!\n");

       			break;
       			
       		case 0xDA:
       			printf("SOS (Start of Scan)\n");
			LENGTH(fp);

                        if(!read_sos(fp, length, frame , ht, scan))
                         {
                            printf("SOS reading failed!\n");
                            return false;
                          }

                          *scan_started = true;

       			break;
       			
       		case 0xD9:
       			printf("EOI (End Of Image)\n");
			return true;
	}
	return false;
}
int main(){
        QuantTables qt = {0};
        FrameInfo frame ={0};
        HuffmanTables ht ={0};
        ScanInfo scan = {0};
        bool scan_started = false;
	bool t = false;
        FILE *fp;
        unsigned char buffer;
        size_t bytesRead;
	bool end = false;
        fp = fopen("/home/piyasi-bera/Downloads/Virat_Kohli_portrait.jpeg","rb");
        if (fp == NULL){
                printf("Unable to open file.\n");
                return 1;
        }
	int reordered[64] = {0};

        for (;;) {
		fread(&buffer, 1, 1, fp);
		printf("%X", buffer);
		if(buffer == 0xFF){
			printf("\nmarker found\n");
			end = read_marker(fp,&qt,&frame, &ht, &scan, &scan_started);
			if(end == true) {
				break;
			}
		}
			if (scan_started == true)
                        {
                            printf("\nCompressed image data starts here.\n");

                             BitReader br = {0};
                             br.fp = fp;

                            //DC predictors
                             int previous_dc[4] = {0};

                           //Find maximum sampling factors
                            int Hmax = 0;
                            int Vmax = 0;

                            for(int i = 0 ; i< frame.num_components; i++)
                            {
                               int H = frame.components[i].sampling_factor >> 4;
                               int V = frame.components[i].sampling_factor & 0x0F;

                               if(H>Hmax)
                                 Hmax = H;

                               if(V > Vmax)
                                 Vmax = V;
                            }

                            //Calculate MCU dimensions
                            int mcu_width = 8 * Hmax;
                            int mcu_height = 8 * Vmax;

                            int mcu_columns = (frame.width + mcu_width - 1)/mcu_width;
                            int mcu_rows = (frame.height + mcu_height - 1)/mcu_height;

                            int total_mcus = mcu_columns * mcu_rows;
                            
                            // Sampling factors indexed by frame component
                            int H_factor[4] = {0};
			    int V_factor[4] = {0};

                            for (int i = 0; i < frame.num_components; i++)
                            {
                                 H_factor[i] = frame.components[i].sampling_factor >> 4;
                                 V_factor[i] = frame.components[i].sampling_factor & 0x0F;
                            }

                            // Allocate complete image planes
                            ImagePlanes image = {0};

                            if (!init_image_planes(
                            &image,
                            frame.num_components,
                            frame.width,
                            frame.height,
                            H_factor,
                            V_factor,
                            Hmax,
                            Vmax,
                            mcu_columns,
                            mcu_rows))
                         {
                               printf("Image plane allocation failed!\n");
                               fclose(fp);
                               return 1;
                         }

                          printf("\nImage planes allocated successfully!\n");

                          for (int i = 0; i < image.num_components; i++)
                         {
                             printf("Component %d: %d x %d\n",
                              i,
                              image.component[i].width,
                              image.component[i].height);
                         }
                            printf("\nMCU columns: %d\n",mcu_columns);
                            printf("MCU rows : %d\n",mcu_rows);
                            printf("Total MCUs: %d\n", total_mcus);

                            //Map scan components to the frame components
                            int frame_index[4] = {0};

                            for (int s = 0; s < scan.num_components; s++)
                            {
                               bool found = false;
                      
                               for (int f = 0;f< frame.num_components ; f++)
                               {
                                       if(scan.components[s].component_id == frame.components[f].component_id)
                                       {
                                          frame_index[s] = f;
                 found = true;
                                          break;
                                      }
				    }
                                   
                                   if(!found)
                                   {
                                      printf("Component mapping failed!\n");
                                      fclose(fp);
                                      return 1;
                                    }
			    }

                               //MCU row loop 
                               for (int my = 0; my < mcu_rows;my++)
                               {
                                   //MCU column loop
                                   for(int mx = 0 ; mx < mcu_columns; mx++)
                                   {
                                      int mcu_number = my * mcu_columns + mx;

/* Calculate the maximum number of blocks in this MCU */
int max_blocks = 0;

for (int s = 0; s < scan.num_components; s++)
{
    int f = frame_index[s];

    int H = frame.components[f].sampling_factor >> 4;
    int V = frame.components[f].sampling_factor & 0x0F;

    max_blocks += H * V;
}

/* Allocate memory for the MCU blocks */
uint8_t (*mcu_pixels)[64] =
    malloc((size_t)max_blocks * sizeof(*mcu_pixels));

if (mcu_pixels == NULL)
{
    printf("MCU memory allocation failed!\n");
    fclose(fp);
    return 1;
}

int block_number = 0;

                                      //Component loop 
                                      for(int s = 0; s < scan.num_components ; s++)
                                      {
                                        int f = frame_index[s];
                                        int H = frame.components[f].sampling_factor >> 4;
                                        int V = frame.components[f].sampling_factor & 0x0F;
                                        
                                        int table_id = frame.components[f].qt_id;
                                            unsigned char selector = scan.components[s].table_selector;

                                             unsigned char dc_id = selector >> 4;
                                             unsigned char ac_id = selector & 0x0F;


                                        //Validate tables
                                        if(dc_id>= MAX_HTABLES ||
                                           ac_id>= MAX_HTABLES ||
                                           table_id>= MAX_QTABLES ||
                                           !ht.dc[dc_id].defined ||
                                           !ht.ac[ac_id].defined ||
                                           !qt.defined[table_id])
                                       {
                                           printf("Invalid table selection !\n");
                                           fclose(fp);
                                           return 1;
                                       }
                                    //block row loop 
                                    for (int vy = 0;  vy < V; vy++)
                                    {
                                      //block column loop 
                                      for(int hx = 0; hx < H ; hx ++)
                                      {
                                          int coefficients[64] = {0};
                                          int dequantized[64] = {0};

                                          double idct_input[64];
                                          double idct_output[64];

                                          uint8_t pixels[64];
                                          printf(
                                               "\nDecoding MCU %d , block %d.....\n",
                                               mcu_number +1,
                                               block_number +1
                                          );
                                          bool success = decode_block(
                                             &br,
                                             &ht.dc[dc_id],
                                             &ht.ac[ac_id],
                                             &previous_dc[f],
                                             coefficients
                                          );


                                 if (success)
                                  {
					  zigzag_reorder(coefficients, reordered);
                                  
                                      printf("\nFirst block decoded successfully!\n");

                                      printf("\nOriginal coefficients (zigzag order):\n");

                                                                            for (int i = 0; i < 64; i++)
                                      {
                                           printf("%5d", coefficients[i]);

                                           if ((i + 1) % 8 == 0)
                                           printf("\n");
                                      }

                                      printf("\nReordered coefficients (8x8 matrix):\n");

                                      for (int i = 0; i < 64; i++)
                                      {
                                           printf("%5d", reordered[i]);

                                           if ((i + 1) % 8 == 0)
                                            printf("\n");
                                 	}
				//	int dequantized[64];
                                       printf("------------------------------------------------------------");
                                      // int table_id = frame.components[0].qt_id;

					dequantize_block(
    					reordered,
    					qt.values[table_id],
    					dequantized
					);
	//double idct_input[64];
	//double idct_output[64];
	for (int i = 0; i < 64; i++)
	{
	    idct_input[i] = (double)dequantized[i];
	}

	inverse_dct(idct_input, idct_output);

	printf("\nIDCT output (floating-point values):\n");

	for (int i = 0; i < 64; i++)
	{
	    printf("%8.2f ", idct_output[i]);

	    if ((i + 1) % 8 == 0)
		printf("\n");
	}

//	uint8_t pixels[64];

	convert_idct_to_pixels(idct_output, pixels);

	// Calculate the block's position inside its component plane
         int block_x = mx * H + hx;
         int block_y = my * V + vy;

        // Store the decoded 8x8 block
        store_image_block(
        &image.component[f],
        block_x,
        block_y,
        pixels
        );

	printf("\nFinal pixel values:\n");

	for (int i = 0; i < 64; i++)
	{
	    printf("%4u ", pixels[i]);

	    if ((i + 1) % 8 == 0)
		printf("\n");
	}  
				  
                            // Store processed block
                            for (int i = 0; i < 64; i++)
                            {
                                mcu_pixels[block_number][i] =
                                    pixels[i];
                            }

                            block_number++;
		}          	
				      		      			      
    else
    {
        printf("\nFirst block decoding failed at MCU %d !\n",
        mcu_number + 1
       );
       fclose(fp);
       return 1;
    }
	}			      }			
   // break;
	
              
	    
		}
		    

// Verify MCU block count
        if (block_number != max_blocks)
        {
            printf(
                "\nIncorrect block count in MCU %d: %d\n",
                mcu_number + 1,
                block_number,
                max_blocks
            );
            
            free(mcu_pixels);
            fclose(fp);
            return 1;
        }

        // Display first MCU
        if (mcu_number == 0)
        {
            printf("\nFirst MCU decoded successfully!\n");

            for (int b = 0; b < block_number; b++)
            {
                printf("\nBlock %d:\n", b + 1);

                for (int i = 0; i < 64; i++)
                {
                    printf("%4u ",
                        (unsigned int)mcu_pixels[b][i]);

                    if ((i + 1) % 8 == 0)
                        printf("\n");
                }
            }
        }

        // Display progress
        if ((mcu_number + 1) % 100 == 0 ||
            mcu_number + 1 == total_mcus)
        {
            printf(
                "\nDecoded %d / %d MCUs\n",
                mcu_number + 1,
                total_mcus
            );
        }
        
        free(mcu_pixels);
    } // MCU column loop ends

} // MCU row loop ends

printf("\nAll MCUs decoded successfully!\n");

uint8_t *rgb = convert_ycbcr_to_rgb(&image);

if (rgb == NULL)
{
    printf("RGB array creation failed!\n");
    free_image_planes(&image);
    fclose(fp);
    return 1;
}

int width = image.component[0].width;
int height = image.component[0].height;

printf("\nRGB array created successfully!\n");
printf("\nComplete RGB values of the image:\n");

size_t total_pixels = (size_t)width * height;

for (size_t i = 0; i < total_pixels; i++)
{
    size_t index = i * 3;

    printf("Pixel %zu: R=%u G=%u B=%u\n",
           i,
           (unsigned int)rgb[index],
           (unsigned int)rgb[index + 1],
           (unsigned int)rgb[index + 2]);
}

printf("\nTotal pixels printed: %zu\n", total_pixels);




// Initialize linked list
FlattenList list;

initialize_list(&list);

printf("\nStarting RGB flattening...\n");

// Flatten actual JPEG RGB data
flatten_rgb_image_blocks(
    &list,
    rgb,
    width,
    height
);

// Display total number of nodes
printf("\nRGB flattening completed!\n");

printf("Total linked list nodes: %zu\n", list.size);

// Display first 30 nodes only
printf("\nComplete flattened linked list:\n");

Node *temp = list.head;

while (temp != NULL)
{
    printf("%u -> ", (unsigned int)temp->rgb);
    temp = temp->next;
}

printf("NULL\n");

printf("\nTotal nodes: %zu\n" , list.size);

// Save all RGB pixel values
FILE *rgb_file = fopen("rgb_values.txt", "w");

if (rgb_file == NULL)
{
    printf("Cannot create RGB values file!\n");
}
else
{
    size_t total_pixels = (size_t)width * height;

    for (size_t i = 0; i < total_pixels; i++)
    {
        size_t index = i * 3;

        fprintf(rgb_file,
                "Pixel %zu: R=%u G=%u B=%u\n",
                i,
                (unsigned int)rgb[index],
                (unsigned int)rgb[index + 1],
                (unsigned int)rgb[index + 2]);
    }

    fclose(rgb_file);

    printf("\nAll RGB values saved successfully!\n");
}


// Save all flattened linked-list values
FILE *flat_file = fopen("flattened_values.txt", "w");

if (flat_file == NULL)
{
    printf("Cannot create flattened values file!\n");
}
else
{
    Node *current = list.head;

    size_t count = 0;

    while (current != NULL)
    {
        fprintf(flat_file, "%u\n",
                (unsigned int)current->rgb);

        current = current->next;
        count++;
    }

    fclose(flat_file);

    printf("\nAll flattened values saved successfully!\n");
    printf("Total values written: %zu\n", count);
}


// Free memory
free_list(&list);
free(rgb);

if (save_rgb_image(&image, "reconstructed.ppm"))
{
    printf("\nRGB image saved successfully!\n");
}
else
{
    printf("\nRGB image saving failed!\n");
}

break;

} // Outer if ends
}  //Outer marker reading for loop ends
    for (int i = 0; i < MAX_QTABLES; i++)
    {
        if (qt.defined[i])
        {
            printf("Table %d is stored.\n", i);
        }
        else
        {
            printf("Table %d is not defined.\n", i);
        }
    }

    printf("\nHuffman Table Storage Status\n");

    for (int i = 0; i < MAX_HTABLES; i++)
    {
        if (ht.dc[i].defined)
            printf("DC Huffman Table %d is stored.\n", i);
        else
            printf("DC Huffman Table %d is not defined.\n", i);

        if (ht.ac[i].defined)
            printf("AC Huffman Table %d is stored.\n", i);
        else
            printf("AC Huffman Table %d is not defined.\n", i);
    }

    fclose(fp);
    printf("Image read successfully.\n");

    return 0;
}

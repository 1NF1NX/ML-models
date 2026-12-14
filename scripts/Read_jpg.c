#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>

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
        fp = fopen("/home/piyasi-bera/Downloads/jpeg_parser_test(1).jpg","rb");
        if (fp == NULL){
                printf("Unable to open file.\n");
                return 1;
        }
        for (;;) {
		fread(&buffer, 1, 1, fp);
		printf("%X", buffer);
		if(buffer == 0xFF){
			printf("\nmarker found\n");
			end = read_marker(fp,&qt,&frame, &ht, &scan, &scan_started);
			if(end == true) {
				break;
			}
                        if (scan_started == true)
                        {
                            printf("\nCompressed image data starts here.\n");
                             break;
                        }
		}
	}
	for (int i = 0; i < MAX_QTABLES; i++) {
		if (qt.defined[i]) {
			printf("Table %d is stored.\n", i);
		} else {
			printf("Table %d is not defined.\n", i);
		}
	}

       printf("\nHuffman Table Storage Status\n");

       for (int i = 0; i< MAX_HTABLES; i++)
       { 
         if(ht.dc[i].defined)
            printf("DC Huffman Table %d is stored.\n",i);
         else
            printf("DC Huffman Table %d is not defined.\n",i);

        if(ht.ac[i].defined)
             printf("AC Huffman Table %d is stored.\n",i);
        else
           printf("AC Huffman Table %d is not defined.\n", i);
       }
        fclose(fp);
        printf("Image read successfully.\n");
        return 0;
}

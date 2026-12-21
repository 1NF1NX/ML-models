#include <stdio.h>
#include "filepicker.h"

int main() {
	char *filename = pick_random_file();
	printf("%s", filename);


	if (filename == NULL)
        	return 1;
	return 0;

}

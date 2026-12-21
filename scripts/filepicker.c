#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>

char *pick_random_file(void) {
	srand(time(NULL));
	int digit = rand() % 10;
	char folder[255];
        snprintf(folder, sizeof(folder),"/home/ashansud/cnn-backup/ML-models/datasets/MNIST/mnist/training/%d", digit);
	char command[512];
	snprintf(command, sizeof(command), "ls -U %s | shuf -n 1", folder);

	printf("%s",command);

	FILE *pipe = popen(command, "r");
	if (pipe == NULL) {
	    return NULL;
	}
	printf("\ncommand returns:\n");
	char *filename = malloc(256);
	if (filename == NULL) {
		pclose(pipe);
		return NULL;
	}

	if (fgets(filename, 256, pipe) == NULL) {
		free(filename);
		pclose(pipe);
		return NULL;
    	}
	filename[strcspn(filename, "\n")] = '\0';
	char *filepath = malloc(512);

	snprintf(filepath, 512, "%s/%s", folder, filename);
	printf("%s", filepath);
	return filepath;
}


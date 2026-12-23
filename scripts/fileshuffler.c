#include <stdio.h>
#include <dirent.h>
#include <stdlib.h>
#include <time.h>
//#include <pthread.h>

//#define THREAD_COUNT 8

typedef struct {
    char filename[32];
    int digit;
} ImageFile;
/*
pthread_t threads[THREAD_COUNT];
pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;

int next_image = 0;
*/
ImageFile images[60000];
int c = 0;

int extraction() {
	//srand((unsigned int)time(NULL));
	//int set = rand() % 10;
	for(int i = 0; i < 10; i++) {
	char folder [255];
	snprintf(folder, sizeof(folder),"/home/ashansud/C/Deeplearning/datasets/MNIST/mnist/training/%d", i);
	DIR *dir = opendir(folder);
	if(dir == NULL) {
		printf("Couldnt open dir: %s\n", folder);
		return 1;
	}
	struct dirent *entry;
	while((entry = readdir(dir)) != NULL) {
		if (entry->d_name[0] == '.') continue;
		printf("%s\n", entry->d_name);
		snprintf(images[c].filename, sizeof(images[c].filename),"%s",entry ->d_name);
	       	images[c++].digit = i;	
	}	
	
	closedir(dir);
	}

	printf("Total images: %d\n", c);
printf("First: %s, label: %d\n",
       images[0].filename, images[0].digit);
printf("Last: %s, label: %d\n",
       images[c-1].filename, images[c-1].digit);

	return 0;
}

void shuffling() {
	srand((unsigned int)time(NULL));
	int i;
	for(i = c-1; i > 0; i--) {
		int j = rand() % (i + 1);

		ImageFile temp = images[i];
		images[i] = images[j];
		images[j] = temp;
	}
	printf("After shuffling images skipped: %d\n", i);
printf("First: %s, label: %d\n",
       images[0].filename, images[0].digit);
printf("Last: %s, label: %d\n",
       images[c-1].filename, images[c-1].digit);


}
/*
 *
 * // Literally So annoying its not even required too bad if it takes too long for you touch some grass.
void *decode_worker(void *arg) {
	srand((unsigned int)time(NULL));
	int i = c - 1;
    	while (1){
        	pthread_mutex_lock(&mutex);

        	if (next_image >= c) {
            		pthread_mutex_unlock(&mutex);
            		break;
        	}

        	int index = next_image++;

		if ( i > 0) { 
			i--;
			int j = rand() % (i + 1);

			ImageFile temp = images[i];
			images[i] = images[j];
			images[j] = temp;
		
 			pthread_mutex_unlock(&mutex);
		}

        printf("Worker processing: %s, label: %d\n",
               images[index].filename,
               images[index].digit);

    }

    return NULL;
}
 */
void main() {
	extraction();
	shuffling();
/*	for (int i = 0; i < THREAD_COUNT; i++) {
        	pthread_create(&threads[i], NULL, decode_worker, NULL);
        }  	
	for(int i = 0; i < THREAD_COUNT; i++) {
		pthread_join(threads[i],NULL);
	}
	*/
}

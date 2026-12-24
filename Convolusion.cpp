#include <iostream>
#include <cmath>

#include "scripts/Read_png.h"

using namespace std; 

void pooling(int padding[6][6], int pooled[3][3]) {
	for(int i = 0; i < 6; i+=2) {
		for(int j = 0; j < 6; j+=2) {
			int maximum = padding[i][j];
			for(int si = 0; si < 2; si++) {
				for(int sj = 0; sj < 2; sj++) {
					if(padding[i+si][j+sj] > maximum) {
						maximum = padding[i + si][j + sj];	
					}
				}
			}
			pooled[i / 2][j / 2] = maximum;
		}
	}
	for(int i = 0; i < 3; i++) {
		for(int j = 0; j < 3; j++) {
			cout << pooled[i][j] << " ";
		}
		cout << endl;
	}
}

int *flattenpool(int pooled[3][3]) {
	cout << "\n=====Flatten=====" << endl;
	int *flat = new int[3*3]{0};
	int c = 0;
	for(int i = 0; i < 3; i++) {
		for(int j = 0; j < 3; j++) {
			flat[c++] = pooled[i][j];
		}
	}
	for(int i = 0; i < (3*3); i++){
		cout << flat[i] << " ";
	} 
	return flat;
}	

int main(void) {
	for(int i = 0; i < 60000; i++) {
		PNG data = init(i);
		int input[data.width][data.height];
		for(int j = 0; j < data.height; j++) {
			for(int k = 0; k < data.width; k++) {
				input[j][k] = data.image[j*data.width+k].r;
			}
		}
		for (int j = 0; j < 5; j++) {
    for (int k = 0; k < 5; k++) {
        cout << input[j][k] << "\t";
    }
    cout << endl;
}
	
	for (int j = 0; j < 28; j++) {
    for (int k = 0; k < 28; k++) {
        if (input[j][k] > 180)
            cout << "##";
        else if (input[j][k] > 80)
            cout << "..";
        else
            cout << "  ";
    }
    cout << endl;
}

	int filter[3][3] = {
        	{1, 0, -1},
        	{1, 0, -1},
        	{1, 0, -1}
	    };
	int output[5][5] = {0};

	for (int i = 0; i < 5; i++) {
        	for (int j = 0; j < 5; j++) {
	
            		int sum = 0;
			for(int ki = 0; ki < 3; ki++) {
				for(int kj = 0; kj < 3; kj++) {
					sum += input[i+ki][j+kj]*filter[ki][kj];
				}
			}
			output[i][j] = sum;
		}
	}

	 cout << "Convolution Output:\n";

    	for (int i = 0; i < 5; i++) {
        	for (int j = 0; j < 5; j++) {
        	    	cout << output[i][j] << " ";
        	}
        	cout << '\n';
    	}
	int pad_width;
	if((7-2)%2 != 0) {
		pad_width = (7-2)+1;  //Frame_boundaries - Kernal_Boundary-1
	}
	printf("\n%d\n", pad_width);
//	int padding[pad_width][pad_width];
	int padding[6][6];
//	printf("====Initial Padding====\n");
	for(int i = 0; i < 6; i++ )  {
		for(int j = 0; j < 6; j++) {
			padding[i][j] = 0;
		}
//		cout << endl;
	}

	printf("\n=====ReLu=====\n");

	for (int i = 0; i < 5; i++) {
        	for (int j = 0; j < 5; j++) {
            		if(output[i][j] < 0) {
				output[i][j] = 0;
			}
			cout << output[i][j] << " ";
					if(output[i][j] > 0) {
				padding[i][j] = output[i][j];
			}
        	}
         	cout << '\n';
    	}

	cout << endl;
	cout << "\n=====Padded_o/p=====" << endl;
	for(int i = 0; i < pad_width; i++) {
		for(int j = 0; j < 6; j++) {
			cout << padding[i][j] << " ";
		}
		cout << endl;
	}
	cout << endl;
	cout << "\n=====Max_Pooling=====" << endl;
	int pooled[3][3];
	pooling(padding,pooled);
	int *flat = flattenpool(pooled);
	float weights[9] = {
	    0.1, 0.2, 0.3,
	    0.4, 0.5, 0.6,
	    0.7, 0.8, 0.9
	};

	float bias = 0.1;
	float y = 0.00f;
	cout << "\n====Weighted_Sum====" << endl;
	for(int i = 0; i < 9; i++) {
	//	cout << *(flat+i) << endl;
		y += *(flat+i)*weights[i];
	}
	y += bias;
	cout << "Sum: " << y << endl;

	float prediction = 1.0f / (1.0f + exp(-y));
	delete[] flat;
	free(data.image);
	cout << "Weighted Sum: " << y << endl;
	cout << "Prediction: " << prediction << endl;
	}
    return 0;
}

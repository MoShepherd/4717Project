#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
#include <nng/nng.h>
#include "common.h"

#define MAX(i, j) (((i) > (j)) ? (i) : (j))
// algorithm: https://en.wikipedia.org/wiki/Matrix_multiplication_algorithm#Non-square_matrices

#define THRESHOLD 10

nng_socket push;
nng_socket pull;

void split_horizontal(Matrix m, Matrix *top, Matrix *bottom) {
	top->rows = m.rows / 2;
	top->columns = m.columns;
	top->elems = (float *) calloc(top->rows * top->columns, sizeof(float));
	bottom->rows = m.rows - top->rows;
	bottom->columns = m.columns;
	bottom->elems = (float *) calloc(bottom->rows * bottom->columns, sizeof(float));
	
	for (int r = 0; r < m.rows; r++) {
		for (int c = 0; c < m.columns; c++) {
			if (r < top->rows) {
				top->elems[r * top->columns + c] = m.elems[r * m.columns + c];
			} else {
				bottom->elems[(r - top->rows) * bottom->columns + c] = m.elems[r * m.columns + c];
			}
		}
	}
}

void split_vertical(Matrix m, Matrix *left, Matrix *right) {
	left->rows = m.rows;
	left->columns = m.columns / 2;
	left->elems = (float *) calloc(left->rows * left->columns, sizeof(float));
	right->rows = m.rows;
	right->columns = m.columns - left->columns;
	right->elems = (float *) calloc(right->rows * right->columns, sizeof(float));
	
	for (int r = 0; r < m.rows; r++) {
		for (int c = 0; c < m.columns; c++) {
			if (c < left->columns) {
				left->elems[r * left->columns + c] = m.elems[r * m.columns + c];
			} else {
				right->elems[r * right->columns + c - left->columns] = m.elems[r * m.columns + c];
			}
		}
	}
}

void cb(void *arg) {
	nng_aio **aiop = arg;
	nng_aio *aio = *aiop;
	int rc = nng_aio_result(aio);
	if (rc != 0) {
		printf("%s\n", nng_strerror(rc));
	}
	free(aiop);
	nng_aio_reap(aio);
}

int multiply_rec(Matrix a, Matrix b, int threshold, Result_Info ri) {
	
    // Check condition for matrix multiplication
    if(!(a.columns == b.rows)){
        printf("Violate condition for matrix multiplication");
        return -1;
    }

    // Recursion Head
	int largest_dimension = MAX(a.rows, MAX(a.columns, b.columns));
    
    if(largest_dimension <= threshold){
		nng_aio **aiop = malloc(sizeof(nng_aio*));
		int rc = nng_aio_alloc(aiop, cb, aiop);
		assert(rc == 0);
		
		nng_msg *msg;
		rc = nng_msg_alloc(&msg, sizeof(Result_Info) + matrix_size(a) + matrix_size(b));
		assert(rc == 0);

		char *buf = nng_msg_body(msg);
		buf += write_result_info(buf, ri);
		buf += write_matrix(buf, a);
		buf += write_matrix(buf, b);
		
		nng_aio_set_msg(*aiop, msg);
		nng_socket_send(push, *aiop);
		return 1;
    }

    // Recursion Body

    if (largest_dimension == a.columns) {
        Matrix btop, bbottom;
		split_horizontal(b, &btop, &bbottom);

		Matrix aleft, aright;
        split_vertical(a, &aleft, &aright);

        // Next recursion step
        int messages = multiply_rec(aleft, btop, threshold, ri);
        messages += multiply_rec(aright, bbottom, threshold, ri);
		free(btop.elems);
		free(bbottom.elems);
		free(aleft.elems);
		free(aright.elems);
		return messages;
	} else if (largest_dimension == a.rows) {
		Matrix atop, abottom;
		split_horizontal(a, &atop, &abottom);
		
		Result_Info new_ri = ri;
		new_ri.row += atop.rows;
		
        // Next Recursion Step
        int messages = multiply_rec(atop, b, threshold, ri);
        messages += multiply_rec(abottom, b, threshold, new_ri);
		free(atop.elems);
		free(abottom.elems);
		return messages;
	} else {
		Matrix bleft, bright;
		split_vertical(b, &bleft, &bright);
		       
		Result_Info new_ri = ri;
		new_ri.column += bleft.columns;
		
        // Next recursion step
        int messages = multiply_rec(a, bleft, threshold, ri);
        messages += multiply_rec(a, bright, threshold, new_ri);
		free(bleft.elems);
		free(bright.elems);
		return messages;
	}
}

Matrix multiply(Matrix a, Matrix b) {
	Matrix result = {
		.rows = a.rows,
		.columns = b.columns,
		.elems = (float *) calloc(a.rows * b.columns, sizeof(float))
	};
	
	int messages = multiply_rec(a, b, THRESHOLD, (Result_Info) { 0, 0 });
	
	while (messages) {
		nng_msg *msg;
		nng_recvmsg(pull, &msg, 0);
		
		Result_Info info;
		char *buf = nng_msg_body(msg);
		buf += read_result_info(buf, &info);
		Matrix product;
		read_matrix(buf, &product);
		
		for (int r = 0; r < product.rows; r++) {
			for (int c = 0; c < product.columns; c++) {
				result.elems[(r + info.row) * result.columns + c + info.column] += product.elems[r * product.columns + c];
			}
		}
		
		nng_msg_free(msg);
		
		messages--;
	}
	
	return result;
}

Matrix multiply_impl(Matrix a, Matrix b) {
	Matrix c = (Matrix) {
		.elems = (float *) calloc(a.rows * b.columns, sizeof(float)),
		.rows = a.rows,
		.columns = b.columns
	};
	for (int i = 0; i < a.rows; i++) {
		for (int j = 0; j < b.columns; j++) {
			float sum = 0;
			for (int k = 0; k < a.columns; k++) {
				sum += a.elems[i * a.columns + k] * b.elems[k * b.columns + j];
			}
			c.elems[i * c.columns + j] = sum;
		}
	}
	
	return c;
}

Matrix random_matrix(int rows, int columns) {
	Matrix m = (Matrix) {
		.elems = (float *) calloc(rows * columns, sizeof(float)),
		.rows = rows,
		.columns = columns,
	};
	for (int i = 0; i < rows * columns; i++) {
		m.elems[i] = (float) ( rand() % 10 );
	}
	return m;
}

int main() {
	nng_init(NULL);
	
	nng_log_set_logger(nng_stderr_logger);
	
	int rc = 0;

	rc = nng_push0_open(&push);
	assert(rc == 0);
	rc = nng_pull0_open(&pull);
	assert(rc == 0);
	
	rc = nng_listen(push, "tcp://head:4770", NULL, 0);
	assert(rc == 0);
	
	rc = nng_listen(pull, "tcp://head:4771", NULL, 0);
	assert(rc == 0);
	
	printf("head started\n");
	
	srand(4770);
	
	#define MATRIX_SIZE 100
	
	Matrix m1 = random_matrix(MATRIX_SIZE, MATRIX_SIZE);
	Matrix m2 = random_matrix(MATRIX_SIZE, MATRIX_SIZE);
	
	Matrix result = multiply(m1, m2);
	Matrix reference = multiply_impl(m1, m2);

	bool do_match = false;
	if (result.rows == reference.rows && result.columns == reference.columns) {
		do_match = true;
		for (int i = 0; i < reference.rows * reference.columns; i++) {
			if (reference.elems[i] != result.elems[i]) {
				do_match = false;
			}
		}
	}
	if (do_match) {
		printf("multiplication successful");
	} else {
		printf("multiplication unsuccessful\n");
		printf("reference:\n");
		print_matrix(reference);
		printf("result:\n");
		print_matrix(result);
	}
	fflush(stdout);
	
	nng_socket_close(push);
	nng_socket_close(pull);
	
	nng_fini();
	return 0;
}
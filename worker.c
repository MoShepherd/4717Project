#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
#include <nng/nng.h>
#include "common.h"

Matrix multiply(Matrix a, Matrix b) {
	assert(a.columns == b.rows);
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

int main(){
	nng_init(NULL);
	
	nng_socket pull, push;

	int rc = 0;	
	
	rc = nng_pull0_open(&pull);
	assert(rc == 0);
	rc = nng_push0_open(&push);
	assert(rc == 0);
	
	rc = nng_dial(pull, "tcp://head:4770", NULL, 0);
	assert(rc == 0);
	rc = nng_dial(push, "tcp://head:4771", NULL, 0);
	assert(rc == 0);
	
	printf("worker started\n");
	
	while (1) {
		nng_msg *msg;
		nng_recvmsg(pull, &msg, 0);
		
		char *b = nng_msg_body(msg);
		Result_Info info;
		b += read_result_info(b, &info);
		
		Matrix m1, m2;
		b += read_matrix(b, &m1);
		b += read_matrix(b, &m2);
		nng_msg_free(msg);
		
		Matrix product = multiply(m1, m2);
		
		nng_msg_alloc(&msg, sizeof(Result_Info) + matrix_size(product));
		b = nng_msg_body(msg);
		b += write_result_info(b, info);
		b += write_matrix(b, product);
		
		nng_sendmsg(push, msg, 0);
	}
	
	nng_socket_close(push);
	nng_socket_close(pull);
	
	nng_fini();
	return 0;
}
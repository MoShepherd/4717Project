#ifndef COMMON_H
#define COMMON_H

typedef struct Matrix {
	float *elems;
	int rows;
	int columns;
} Matrix;

typedef struct Result_Info {
	int row;
	int column;
} Result_Info;

int write_int(char *buf, int i) {
	buf[0] = i % 256;
	buf[1] = (i >> 8) % 256;
	buf[2] = (i >> 16) % 256;
	buf[3] = (i >> 24) % 256;
	return 4;
}

int read_int(char *buf, int *i) {
	*i = buf[0] + (buf[1] << 8) + (buf[2] << 16) + (buf[3] << 24);
	return 4;
}

int write_result_info(char *buf, Result_Info info) {
	memcpy(buf, &info, sizeof(Result_Info));
	return sizeof(Result_Info);
}

int read_result_info(char *buf, Result_Info *info) {
	memcpy(info, buf, sizeof(Result_Info));
	return sizeof(Result_Info);
}

int write_matrix(char *buf, Matrix m) {
	char *b = buf;
	b += write_int(b, m.rows);
	b += write_int(b, m.columns);
	int n = m.rows * m.columns * 4;
	memcpy(b, m.elems, n);
	b += n;
	return n + 8;
}

int read_matrix(char *buf, Matrix *m) {
	char *b = buf;
	b += read_int(b, &m->rows);
	b += read_int(b, &m->columns);
	int elems_size = m->rows * m->columns * 4;
	m->elems = malloc(elems_size);
	memcpy(m->elems, b, elems_size);
	return elems_size + 8;
}

void print_matrix(Matrix m) {
	printf("{ ");
	for (int r = 0; r < m.rows; r++) {
		for (int c = 0; c < m.columns; c++) {
			printf("%.0f ", m.elems[r * m.columns + c]);
		}
		if (r != m.rows - 1) {
			printf("\n  ");
		}
	}
	printf("}\n");
	fflush(stdout);
}

int matrix_size(Matrix m) {
	return m.rows * m.columns * 4 + 8;
}

#endif
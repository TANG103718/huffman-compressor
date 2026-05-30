#ifndef BITIO_H
#define BITIO_H

#include <stdio.h>
#include <stdint.h>

typedef struct {
	FILE    *fp;
	uint64_t buf;
	int      bits_in_buf;
	uint64_t total_bits_written;
} BitWriter;

typedef struct {
	FILE    *fp;
	uint64_t buf;
	int      bits_in_buf;
	uint64_t total_bits_read;
	uint64_t limit_bits;
} BitReader;

void bw_init(BitWriter *bw, FILE *fp);
void bw_write(BitWriter *bw, uint64_t bits, int n);
void bw_flush(BitWriter *bw);
void br_init(BitReader *br, FILE *fp, uint64_t limit_bits);
int br_read(BitReader *br, int n, uint64_t *out);
int br_read1(BitReader *br);

#endif

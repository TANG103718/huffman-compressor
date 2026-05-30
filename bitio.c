#include "bitio.h"
#include <string.h>

void bw_init(BitWriter *bw, FILE *fp)
{
	memset(bw, 0, sizeof(*bw));
	bw->fp = fp;
}

void bw_write(BitWriter *bw, uint64_t bits, int n)
{
	if (n == 0) return;
	uint64_t mask = (n == 64) ? ~0ULL : ((1ULL << n) - 1);
	bw->buf = (bw->buf << n) | (bits & mask);
	bw->bits_in_buf += n;
	bw->total_bits_written += n;
	
	while (bw->bits_in_buf >= 8) {
		bw->bits_in_buf -= 8;
		uint8_t byte = (uint8_t)(bw->buf >> bw->bits_in_buf);
		fputc(byte, bw->fp);
	}
}

void bw_flush(BitWriter *bw)
{
	if (bw->bits_in_buf > 0) {
		uint8_t byte = (uint8_t)(bw->buf << (8 - bw->bits_in_buf));
		fputc(byte, bw->fp);
		bw->bits_in_buf = 0;
	}
	fflush(bw->fp);
}

void br_init(BitReader *br, FILE *fp, uint64_t limit_bits)
{
	memset(br, 0, sizeof(*br));
	br->fp = fp;
	br->limit_bits = limit_bits;
}

static void br_fill(BitReader *br)
{
	while (br->bits_in_buf < 56) {
		int c = fgetc(br->fp);
		if (c == EOF) break;
		br->buf = (br->buf << 8) | (uint8_t)c;
		br->bits_in_buf += 8;
	}
}

int br_read(BitReader *br, int n, uint64_t *out)
{
	if (n <= 0 || n > 64) return 0;
	if (br->total_bits_read + n > br->limit_bits) return 0;
	br_fill(br);
	if (br->bits_in_buf < n) return 0;
	br->bits_in_buf -= n;
	uint64_t mask = (n == 64) ? ~0ULL : ((1ULL << n) - 1);
	*out = (br->buf >> br->bits_in_buf) & mask;
	br->total_bits_read += n;
	br->buf &= ((1ULL << br->bits_in_buf) - 1);
	return 1;
}

int br_read1(BitReader *br)
{
	uint64_t bit;
	if (!br_read(br, 1, &bit)) return -1;
	return (int)bit;
}

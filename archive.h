#ifndef ARCHIVE_H
#define ARCHIVE_H

#include <stdint.h>

#define ARCHIVE_MAGIC   "HUF1"
#define ARCHIVE_VERSION 0x01

#pragma pack(push, 1)
typedef struct {
	char     magic[4];
	uint8_t  version;
	uint32_t file_count;
} ArchiveHeader;

typedef struct {
	uint16_t name_len;
	uint64_t original_size;
	uint64_t compressed_size;
	uint64_t valid_bits;
	uint8_t  code_lens[256];
} FileEntryHeader;
#pragma pack(pop)

#endif

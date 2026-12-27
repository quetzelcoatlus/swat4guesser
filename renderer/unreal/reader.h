#ifndef UE_READER_H
#define UE_READER_H

#include <stddef.h>
#include <stdint.h>

typedef struct ue_reader {
    const uint8_t *data;
    size_t size;
    size_t pos;
} ue_reader;

void ue_reader_init(ue_reader *r, const uint8_t *data, size_t size);
int ue_reader_ok(const ue_reader *r);
int ue_read_u8(ue_reader *r, uint8_t *out);
int ue_read_u16_le(ue_reader *r, uint16_t *out);
int ue_read_u32_le(ue_reader *r, uint32_t *out);
int ue_read_i32_le(ue_reader *r, int32_t *out);
int ue_read_f32_le(ue_reader *r, float *out);
int ue_read_bytes(ue_reader *r, void *out, size_t n);
int ue_skip(ue_reader *r, size_t n);
int ue_seek(ue_reader *r, size_t pos);

/* Compact index (UE1/UE2 AR_INDEX). */
int ue_read_compact_index(ue_reader *r, int32_t *out);

#endif

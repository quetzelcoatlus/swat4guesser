#include "unreal/reader.h"

#include <string.h>

void ue_reader_init(ue_reader *r, const uint8_t *data, size_t size) {
    r->data = data;
    r->size = size;
    r->pos = 0;
}

int ue_reader_ok(const ue_reader *r) {
    return r && r->pos <= r->size;
}

int ue_read_bytes(ue_reader *r, void *out, size_t n) {
    if (!ue_reader_ok(r) || r->pos + n > r->size)
        return 0;
    if (out)
        memcpy(out, r->data + r->pos, n);
    r->pos += n;
    return 1;
}

int ue_read_u8(ue_reader *r, uint8_t *out) {
    return ue_read_bytes(r, out, 1);
}

int ue_read_u16_le(ue_reader *r, uint16_t *out) {
    uint8_t b[2];
    if (!ue_read_bytes(r, b, 2))
        return 0;
    if (out)
        *out = (uint16_t)b[0] | ((uint16_t)b[1] << 8);
    return 1;
}

int ue_read_u32_le(ue_reader *r, uint32_t *out) {
    uint8_t b[4];
    if (!ue_read_bytes(r, b, 4))
        return 0;
    if (out)
        *out = (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) |
                 ((uint32_t)b[3] << 24);
    return 1;
}

int ue_read_i32_le(ue_reader *r, int32_t *out) {
    uint32_t u;
    if (!ue_read_u32_le(r, &u))
        return 0;
    if (out)
        *out = (int32_t)u;
    return 1;
}

int ue_read_f32_le(ue_reader *r, float *out) {
    uint32_t u;
    if (!ue_read_u32_le(r, &u))
        return 0;
    if (out)
        memcpy(out, &u, sizeof(float));
    return 1;
}

int ue_skip(ue_reader *r, size_t n) {
    return ue_read_bytes(r, NULL, n);
}

int ue_seek(ue_reader *r, size_t pos) {
    if (!r || pos > r->size)
        return 0;
    r->pos = pos;
    return 1;
}

int ue_read_compact_index(ue_reader *r, int32_t *out) {
    uint8_t b;
    uint32_t value = 0;
    int shift = 0;
    int negative = 0;

    if (!ue_read_u8(r, &b))
        return 0;

    /* UE1/UE2 FCompactIndex: bit7=sign, bit6=more bytes, low 6 bits payload */
    if (b & 0x80)
        negative = 1;

    if (b & 0x40) {
        value = (uint32_t)(b & 0x3Fu);
        shift = 6;
        while (1) {
            if (!ue_read_u8(r, &b))
                return 0;
            value |= (uint32_t)((b & 0x7Fu) << shift);
            shift += 7;
            if (!(b & 0x80))
                break;
            if (shift > 35)
                return 0;
        }
    } else {
        value = (uint32_t)(b & 0x3Fu);
    }

    if (negative)
        value = (uint32_t)(-(int32_t)value);

    if (out)
        *out = (int32_t)value;
    return 1;
}

#ifndef VECTOR_H
#define VECTOR_H

#include <math.h>
#include <stdint.h>

#define UU_TO_RAD (3.14159265358979f / 32768.f)

static inline float dot3(const float a[3], const float b[3]) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

static inline void cross3(const float a[3], const float b[3], float o[3]) {
    o[0] = a[1] * b[2] - a[2] * b[1];
    o[1] = a[2] * b[0] - a[0] * b[2];
    o[2] = a[0] * b[1] - a[1] * b[0];
}

/* Local axes of an Unreal rotation (pitch, yaw, roll). */
static inline void rot_axes(const int32_t r[3], float x[3], float y[3], float z[3]) {
    float sp = sinf(r[0] * UU_TO_RAD), cp = cosf(r[0] * UU_TO_RAD);
    float sy = sinf(r[1] * UU_TO_RAD), cy = cosf(r[1] * UU_TO_RAD);
    float sr = sinf(r[2] * UU_TO_RAD), cr = cosf(r[2] * UU_TO_RAD);
    x[0] = cp * cy; x[1] = cp * sy; x[2] = sp;
    y[0] = sr * sp * cy - cr * sy; y[1] = sr * sp * sy + cr * cy; y[2] = -sr * cp;
    z[0] = -(cr * sp * cy + sr * sy); z[1] = cy * sr - cr * sp * sy; z[2] = cr * cp;
}

#endif

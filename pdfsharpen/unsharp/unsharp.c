#include <stdint.h>
#include <math.h>
#include <stdlib.h>

////////////////////////////////////////////////////////////////////////////////

#define ACCESS_COEF(ptr, offset) (*(ptr + offset))
#define ACCESS_A0(ptr) ACCESS_COEF(ptr, 0)
#define ACCESS_A1(ptr) ACCESS_COEF(ptr, 1)
#define ACCESS_A2(ptr) ACCESS_COEF(ptr, 2)
#define ACCESS_A3(ptr) ACCESS_COEF(ptr, 3)
#define ACCESS_B1(ptr) ACCESS_COEF(ptr, 4)
#define ACCESS_B2(ptr) ACCESS_COEF(ptr, 5)
#define ACCESS_LEFT_CORNER(ptr) ACCESS_COEF(ptr, 6)
#define ACCESS_RIGHT_CORNER(ptr) ACCESS_COEF(ptr, 7)

static void build_gaussian_coefs(float radius, float* coefs) {
    double a = 1.6939718862199047 / radius;
    double g1 = exp(-a);
    double g2 = exp(-2 * a);
    double k = (1 - g1) * (1 - g1) / (1 + 2 * a * g1 - g2);

    double a0 = k;
    double a1 = k * (a - 1) * g1;
    double a2 = k * (a + 1) * g1;
    double a3 = -k * g2;
    double b1 = 2 * g1;
    double b2 = -g2;
    double left_corner = (a0 + a1) / (1 - b1 - b2);
    double right_corner = (a2 + a3) / (1 - b1 - b2);

    ACCESS_A0(coefs) = (float)a0;
    ACCESS_A1(coefs) = (float)a1;
    ACCESS_A2(coefs) = (float)a2;
    ACCESS_A3(coefs) = (float)a3;
    ACCESS_B1(coefs) = (float)b1;
    ACCESS_B2(coefs) = (float)b2;
    ACCESS_LEFT_CORNER(coefs) = (float)left_corner;
    ACCESS_RIGHT_CORNER(coefs) = (float)right_corner;
}


static void gauss16_line(uint16_t* src, uint16_t* out, float* line,
                         float* coefs, uint32_t width, uint32_t height) {
    float a0 = ACCESS_A0(coefs);
    float a1 = ACCESS_A1(coefs);
    float a2 = ACCESS_A2(coefs);
    float a3 = ACCESS_A3(coefs);
    float b1 = ACCESS_B1(coefs);
    float b2 = ACCESS_B2(coefs);

    double prev_src;
    double curr_src;
    double curr_out;
    double prev_out;
    double prev_prev_out;

    // left to right
    prev_src = (double)(*src);
    prev_prev_out = prev_src * ACCESS_LEFT_CORNER(coefs);
    prev_out = prev_prev_out;

    for (int32_t i = (int32_t)width - 1; i >= 0; i--) {
        curr_src = (double)(*src++);

        curr_out = curr_src * a0 + prev_src * a1 +
                   prev_out * b1 + prev_prev_out * b2;

        prev_prev_out = prev_out;
        prev_out = curr_out;
        prev_src = curr_src;

        *line = (float)prev_out;
        line++;
    }

    src--;
    line--;
    out += height * (width - 1);

    // right to left
    prev_src = (double)(*src);
    prev_prev_out = prev_src * ACCESS_RIGHT_CORNER(coefs);
    prev_out = prev_prev_out;
    curr_src = prev_src;

    for (int32_t i = (int32_t)width - 1; i >= 0; i--) {
        curr_out = curr_src * a2 + prev_src * a3 +
                   prev_out * b1 + prev_prev_out * b2;

        prev_prev_out = prev_out;
        prev_out = curr_out;

        prev_src = curr_src;
        curr_src = (double)(*src--);

        *out = (uint16_t)((*line--) + prev_out);
        out -= height;
    }
}


static void blur_mono16(const uint16_t* src, uint16_t* out, uint32_t width, uint32_t height, float radius,
                        uint16_t* tmp_out, float* tmp_line, float* coefs) {
    if (radius <= 0.f) return;
    if (radius < 0.5f) radius = 0.5f;

    build_gaussian_coefs(radius, coefs);

    // Horizontal pass + transpose image
    for(uint32_t line = 0; line < height; line++) {
        const uint16_t* src_line = src + line * width;
        uint16_t* out_col = tmp_out + line;
        gauss16_line((uint16_t*)src_line, out_col, tmp_line, coefs, width, height);
    }

    // Vertical pass (horizontal over transposed) + transpose back
    for(uint32_t line = 0; line < width; line++) {
        uint16_t* src_line = tmp_out + line * height;
        uint16_t* out_col = out + line;
        gauss16_line(src_line, out_col, tmp_line, coefs, height, width);
    }
}

////////////////////////////////////////////////////////////////////////////////

#define MAX_RGB(r, g, b) (uint16_t)(((r >= g && r >= b) ? r : (g >= b && g >= r) ? g : b) << 8)

static void brightness_from_rgb(const uint8_t* src, uint16_t* dst, uint32_t pixels, uint32_t channels) {
    if (channels == 4) {
        for (uint32_t i = 0; i < pixels; ++i) {
            uint32_t idx = i * 4;
            uint8_t r = src[idx];
            uint8_t g = src[idx + 1];
            uint8_t b = src[idx + 2];
            dst[i] = MAX_RGB(r, g, b);
        }
    } else { // channels == 3
        for (uint32_t i = 0; i < pixels; ++i) {
            uint32_t idx = i * 3;
            uint8_t r = src[idx];
            uint8_t g = src[idx + 1];
            uint8_t b = src[idx + 2];
            dst[i] = MAX_RGB(r, g, b);
        }
    }
}

////////////////////////////////////////////////////////////////////////////////

void unsharp_rgba(uint8_t *img, uint32_t width, uint32_t height, uint32_t channels, uint32_t amount, uint32_t threshold, float radius) {
    const uint32_t pixels = width * height;
    const uint32_t stride = channels;

    uint16_t* brightness = (uint16_t*)malloc(sizeof(uint16_t) * pixels);
    uint16_t* blur = (uint16_t*)malloc(sizeof(uint16_t) * pixels);
    uint16_t* tmp_out = (uint16_t*)malloc(sizeof(uint16_t) * pixels);

    uint32_t max_line = width > height ? width : height;
    float* tmp_line = (float*)malloc(sizeof(float) * max_line);
    float coefs[8];

    if (!brightness || !blur || !tmp_out || !tmp_line) {
        free(brightness);
        free(blur);
        free(tmp_out);
        free(tmp_line);
        return;
    }

    // 1. brightness (value) channel
    brightness_from_rgb(img, brightness, pixels, channels);

    // 2. blur brightness
    blur_mono16(brightness, blur, width, height, radius, tmp_out, tmp_line, coefs);

    // 3. unsharp: adjust RGB, leave alpha untouched
    int32_t amountFp = (int32_t)((float)amount * 0x1000 / 100 + 0.5f);
    uint32_t thresholdFp = threshold << 8;

    for (uint32_t i = 0; i < pixels; ++i) {
        int32_t v1 = brightness[i];
        int32_t diff = v1 - (int32_t)blur[i];
        uint32_t diffabs = (uint32_t)(diff < 0 ? -diff : diff);

        if (diffabs >= thresholdFp) {
            int32_t v2 = v1 + ((amountFp * diff + 0x800) >> 12);
            v2 = v2 > 0xff00 ? 0xff00 : v2;
            v2 = v2 < 0x0000 ? 0x0000 : v2;

            v1 = v1 != 0 ? v1 : 1;
            uint32_t vmul = (uint32_t)(((uint64_t)v2 << 12) / (uint32_t)v1);

            uint32_t idx = i * stride;
            img[idx]     = (uint8_t)((img[idx]     * vmul + 0x800) >> 12); // R
            img[idx + 1] = (uint8_t)((img[idx + 1] * vmul + 0x800) >> 12); // G
            img[idx + 2] = (uint8_t)((img[idx + 2] * vmul + 0x800) >> 12); // B
        }
    }

    free(brightness);
    free(blur);
    free(tmp_out);
    free(tmp_line);
}
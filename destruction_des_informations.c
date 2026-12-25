#include <assert.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#define COUNT(array)        ((int)(sizeof(array) / sizeof((array)[0])))
#define LN2_HI              (0.693147180369123816490)
#define LN2_LO              (1.90821492927058770002e-10)
#define SQRT2               (1.41421356237309504880)

#define TEXT                "DESTRUCTION DES INFORMATIONS"
#define NUM_COPIES          (15)

#define IMAGE_SIZE          (3000)
#define NUM_PIXELS          (IMAGE_SIZE * IMAGE_SIZE)
#define MARGIN              (170)
#define STRIP_PADDING       (60)
#define STRIP_X             (MARGIN - STRIP_PADDING)
#define STRIP_WIDTH         (IMAGE_SIZE - 2 * STRIP_X)
#define STRIP_HEIGHT        (183)
#define STRIP_PIXELS        (STRIP_WIDTH * STRIP_HEIGHT)
#define STRIP_FADE          (14.0f)
#define TEXT_HEIGHT         (107)
#define TEXT_TOP            ((STRIP_HEIGHT - TEXT_HEIGHT) / 2)
#define BASELINE            (39)

#define FONT_SIZE           (152)
#define FONT_UNITS          (2048)
#define KERNING_AT          (-152)
#define SUBPIXELS           (256)
#define OUTLINE_SCALE       (SUBPIXELS / 64)
#define FLATNESS            (SUBPIXELS / 4)

#define COPY_BLUR           (3.2)
#define COPY_BLUR_GROWTH    (8.5)
#define THRESHOLD           (0.485)
#define THRESHOLD_GROWTH    (0.075)
#define TONER_CONTRAST      (26.0f)

#define INK_BLUR            (1.1)
#define INK_DENSITY         (0.965f)
#define CLOUD_STEP          (8)
#define CLOUD_SIZE          (IMAGE_SIZE / CLOUD_STEP)
#define SPECK_SIZE          (1.7)
#define SPECK_BLUR          (1.0)
#define SPECK_THRESHOLD     (4.15f)
#define SPECK_DENSITY       (0.8f)
#define BLACK_LEVEL         (9.0f)
#define WHITE_LEVEL         (240.0f)

#define ZIGGURAT_LAYERS     (256)
#define ZIGGURAT_EDGE       (3.6541528853610087963519472518)
#define ZIGGURAT_AREA       (0.0049286732339746549)
#define ZIGGURAT_ONE        (4503599627370496.0)

#define MAX_BLUR_RADIUS     (256)

typedef struct {
    uint64_t hi, lo;
} u128_t;

typedef struct {
    double edge;
    double density;
    uint64_t inside;
} ziggurat_t;

typedef enum {
    OFF = 0,
    ON  = (1<<0),
    END = (1<<1),
} pointtype_t;

typedef struct {
    int x, y;
    int type;
} point_t;

typedef struct {
    char c;
    int advance;
    int num_points;
    const point_t* points;
} glyph_t;

typedef struct {
    double size;
    double amount;
    double growth;
} grain_t;

static const point_t outline_a[] = {
    {  5382,     0, ON }, {  4788,  1697, ON }, {  2237,  1697, ON }, {  1644,     0, ON }, {   242,     0, ON },
    {  2684,  6720, ON }, {  4337,  6720, ON }, {  6769,     0, ON | END },
    {  3510,  5679, ON }, {  3482,  5573, ON }, {  3434,  5401, OFF }, {  3301,  4959, OFF }, {  2551,  2752, ON },
    {  4475,  2752, ON }, {  3814,  4695, ON }, {  3610,  5348, ON | END },
};

static const point_t outline_c[] = {
    {  3777,  1038, ON }, {  5045,  1038, OFF }, {  5539,  2304, ON }, {  6759,  1845, ON }, {  6365,   878, OFF },
    {  4840,   -64, OFF }, {  3776,   -64, ON }, {  2161,   -64, OFF }, {   399,  1754, OFF }, {   399,  3388, ON },
    {   399,  5027, OFF }, {  2100,  6784, OFF }, {  3715,  6784, ON }, {  4893,  6784, OFF }, {  6375,  5849, OFF },
    {  6674,  4942, ON }, {  5439,  4608, ON }, {  5282,  5101, OFF }, {  4366,  5682, OFF }, {  3743,  5682, ON },
    {  2793,  5682, OFF }, {  1810,  4514, OFF }, {  1810,  3388, ON }, {  1810,  2244, OFF }, {  2822,  1038, OFF | END },
};

static const point_t outline_d[] = {
    {  6617,  3410, ON }, {  6617,  2370, OFF }, {  5805,   820, OFF }, {  4318,     0, OFF }, {  3359,     0, ON },
    {   651,     0, ON }, {   651,  6720, ON }, {  3074,  6720, ON }, {  4765,  6720, OFF }, {  6617,  5008, OFF | END },
    {  5206,  3410, ON }, {  5206,  4495, OFF }, {  4085,  5637, OFF }, {  3045,  5637, ON }, {  2052,  5637, ON },
    {  2052,  1083, ON }, {  3240,  1083, ON }, {  4142,  1083, OFF }, {  5206,  2335, OFF | END },
};

static const point_t outline_e[] = {
    {   651,     0, ON }, {   651,  6720, ON }, {  5914,  6720, ON }, {  5914,  5637, ON }, {  2052,  5637, ON },
    {  2052,  3968, ON }, {  5624,  3968, ON }, {  5624,  2885, ON }, {  2052,  2885, ON }, {  2052,  1083, ON },
    {  6109,  1083, ON }, {  6109,     0, ON | END },
};

static const point_t outline_f[] = {
    {  2052,  5637, ON }, {  2052,  3584, ON }, {  5477,  3584, ON }, {  5477,  2501, ON }, {  2052,  2501, ON },
    {  2052,     0, ON }, {   651,     0, ON }, {   651,  6720, ON }, {  5586,  6720, ON }, {  5586,  5637, ON | END },
};

static const point_t outline_i[] = {
    {   651,     0, ON }, {   651,  6720, ON }, {  2052,  6720, ON }, {  2052,     0, ON | END },
};

static const point_t outline_m[] = {
    {  6208,     0, ON }, {  6208,  4073, ON }, {  6208,  4211, OFF }, {  6213,  4488, OFF }, {  6256,  5537, ON },
    {  5918,  4254, OFF }, {  5757,  3749, ON }, {  4550,     0, ON }, {  3553,     0, ON }, {  2346,  3749, ON },
    {  1838,  5537, ON }, {  1895,  4431, OFF }, {  1895,  4073, ON }, {  1895,     0, ON }, {   651,     0, ON },
    {   651,  6720, ON }, {  2527,  6720, ON }, {  3724,  2962, ON }, {  3829,  2599, ON }, {  4057,  1698, ON },
    {  4356,  2776, ON }, {  5586,  6720, ON }, {  7453,  6720, ON }, {  7453,     0, ON | END },
};

static const point_t outline_n[] = {
    {  4726,     0, ON }, {  1810,  5175, ON }, {  1895,  4421, OFF }, {  1895,  3964, ON }, {  1895,     0, ON },
    {   651,     0, ON }, {   651,  6720, ON }, {  2252,  6720, ON }, {  5211,  1502, ON }, {  5125,  2222, OFF },
    {  5125,  2814, ON }, {  5125,  6720, ON }, {  6370,  6720, ON }, {  6370,     0, ON | END },
};

static const point_t outline_o[] = {
    {  7158,  3388, ON }, {  7158,  2349, OFF }, {  6332,   772, OFF }, {  4793,   -64, OFF }, {  3767,   -64, ON },
    {  2190,   -64, OFF }, {   399,  1783, OFF }, {   399,  3388, ON }, {   399,  4989, OFF }, {  2185,  6784, OFF },
    {  3776,  6784, ON }, {  5367,  6784, OFF }, {  7158,  4970, OFF | END },
    {  5729,  3388, ON }, {  5729,  4462, OFF }, {  4703,  5682, OFF }, {  3777,  5682, ON }, {  2836,  5682, OFF },
    {  1810,  4472, OFF }, {  1810,  3388, ON }, {  1810,  2296, OFF }, {  2860,  1038, OFF }, {  3767,  1038, ON },
    {  4708,  1038, OFF }, {  5729,  2263, OFF | END },
};

static const point_t outline_r[] = {
    {  5249,     0, ON }, {  3696,  2560, ON }, {  2052,  2560, ON }, {  2052,     0, ON }, {   651,     0, ON },
    {   651,  6720, ON }, {  3995,  6720, ON }, {  5192,  6720, OFF }, {  6493,  5687, OFF }, {  6493,  4721, ON },
    {  6493,  4016, OFF }, {  5695,  2993, OFF }, {  5016,  2831, ON }, {  6826,     0, ON | END },
    {  5083,  4664, ON }, {  5083,  5632, OFF }, {  3848,  5632, ON }, {  2052,  5632, ON }, {  2052,  3648, ON },
    {  3886,  3648, ON }, {  4475,  3648, OFF }, {  5083,  4182, OFF | END },
};

static const point_t outline_s[] = {
    {  6109,  1948, ON }, {  6109,   970, OFF }, {  4651,   -64, OFF }, {  3240,   -64, ON }, {  1952,   -64, OFF },
    {   489,   842, OFF }, {   280,  1762, ON }, {  1634,  1984, ON }, {  1772,  1459, OFF }, {  2570,   986, OFF },
    {  3277,   986, ON }, {  4745,   986, OFF }, {  4745,  1868, ON }, {  4745,  2151, OFF }, {  4408,  2520, OFF },
    {  3795,  2765, OFF }, {  2926,  2940, ON }, {  2176,  3115, OFF }, {  1587,  3327, OFF }, {  1112,  3615, OFF },
    {   779,  4021, OFF }, {   594,  4569, OFF }, {   594,  4923, ON }, {   594,  5825, OFF }, {  1957,  6784, OFF },
    {  3259,  6784, ON }, {  4503,  6784, OFF }, {  5753,  6008, OFF }, {  5933,  5113, ON }, {  4574,  4928, ON },
    {  4470,  5357, OFF }, {  3828,  5791, OFF }, {  3230,  5791, ON }, {  1957,  5791, OFF }, {  1957,  5004, ON },
    {  1957,  4744, OFF }, {  2228,  4414, OFF }, {  2760,  4182, OFF }, {  3572,  4007, ON }, {  4537,  3804, OFF },
    {  5368,  3460, OFF }, {  5852,  3001, OFF }, {  6109,  2364, OFF | END },
};

static const point_t outline_t[] = {
    {  3672,  5637, ON }, {  3672,     0, ON }, {  2271,     0, ON }, {  2271,  5637, ON }, {   109,  5637, ON },
    {   109,  6720, ON }, {  5838,  6720, ON }, {  5838,  5637, ON | END },
};

static const point_t outline_u[] = {
    {  3434,   -64, ON }, {  2052,   -64, OFF }, {   584,  1284, OFF }, {   584,  2538, ON }, {   584,  6720, ON },
    {  1986,  6720, ON }, {  1986,  2647, ON }, {  1986,  1854, OFF }, {  2741,  1033, OFF }, {  3472,  1033, ON },
    {  4223,  1033, OFF }, {  5030,  1892, OFF }, {  5030,  2694, ON }, {  5030,  6720, ON }, {  6432,  6720, ON },
    {  6432,  2609, ON }, {  6432,  1336, OFF }, {  4860,   -64, OFF | END },
};

static const glyph_t glyphs[] = {
    { 'A', 1479, COUNT(outline_a), outline_a },
    { 'C', 1479, COUNT(outline_c), outline_c },
    { 'D', 1479, COUNT(outline_d), outline_d },
    { 'E', 1366, COUNT(outline_e), outline_e },
    { 'F', 1251, COUNT(outline_f), outline_f },
    { 'I',  569, COUNT(outline_i), outline_i },
    { 'M', 1706, COUNT(outline_m), outline_m },
    { 'N', 1479, COUNT(outline_n), outline_n },
    { 'O', 1593, COUNT(outline_o), outline_o },
    { 'R', 1479, COUNT(outline_r), outline_r },
    { 'S', 1366, COUNT(outline_s), outline_s },
    { 'T', 1251, COUNT(outline_t), outline_t },
    { 'U', 1479, COUNT(outline_u), outline_u },
    { ' ',  569, 0, NULL },
};

static const grain_t paper_slip[] = {
    { .size = 26.0, .amount = 0.7, .growth = 2.6 },
    { .size =  7.0, .amount = 0.5, .growth = 1.5 },
};

static const grain_t toner_dirt[] = {
    { .size =  2.2, .amount = 0.035, .growth = 0.050 },
    { .size =  9.0, .amount = 0.030, .growth = 0.085 },
    { .size = 60.0, .amount = 0.020, .growth = 0.050 },
};

static const grain_t ink_grain[] = {
    { .size = 1.6, .amount = 0.050 },
    { .size = 5.0, .amount = 0.035 },
};

static const grain_t ink_clouds = { .size = 12.0, .amount = 0.030 };

static const grain_t film_grain[] = {
    { .size =  1.2, .amount = 1.8 },
    { .size = 30.0, .amount = 1.0 },
};

static struct {
    struct {
        u128_t state;
        u128_t increment;
        ziggurat_t ziggurat[ZIGGURAT_LAYERS];
    } rnd;
    int cover[STRIP_PIXELS];
    int area[STRIP_PIXELS];
    float strip[STRIP_PIXELS];
    float shift_x[STRIP_PIXELS];
    float shift_y[STRIP_PIXELS];
    float copy[STRIP_PIXELS];
    float dirt[STRIP_PIXELS];
    float page[NUM_PIXELS];
    float overlay[NUM_PIXELS];
    float noise[NUM_PIXELS];
    float scratch[NUM_PIXELS];
    uint8_t bytes[NUM_PIXELS];
} state = {
    .rnd = {
        .state = { 0xF38B68FDD16B0F8D, 0xA7F7267AEF605897 },
        .increment = { 0xA7043C160277735A, 0x2ED88B8BC66ABE1F },
    },
};

static float minf(float a, float b) {
    return (a < b) ? a : b;
}

static float maxf(float a, float b) {
    return (a > b) ? a : b;
}

static float saturate(float x) {
    return maxf(0.0f, minf(1.0f, x));
}

static int mini(int a, int b) {
    return (a < b) ? a : b;
}

static int maxi(int a, int b) {
    return (a > b) ? a : b;
}

static int clampi(int x, int lo, int hi) {
    return maxi(lo, mini(hi, x));
}

static double exp64(double x) {
    const double n = floor(x / (LN2_HI + LN2_LO) + 0.5);
    const double r = (x - n * LN2_HI) - n * LN2_LO;
    double term = 1.0;
    double sum = 1.0;
    for (int i = 1; i < 20; i++) {
        term *= r / i;
        sum += term;
    }
    return ldexp(sum, (int)n);
}

static double log64(double x) {
    int exponent;
    double m = 2.0 * frexp(x, &exponent);
    exponent--;
    if (m > SQRT2) {
        m *= 0.5;
        exponent++;
    }
    const double z = (m - 1.0) / (m + 1.0);
    double sum = 0.0;
    for (int i = 41; i > 0; i -= 2) {
        sum = sum * z * z + 1.0 / i;
    }
    return 2.0 * z * sum + exponent * (LN2_HI + LN2_LO);
}

static float exp32(float x) {
    const float n = floorf(x * 1.44269504f + 0.5f);
    const float r = fmaf(n, -1.42860677e-6f, fmaf(n, -6.93145752e-1f, x));
    float p = 5.08276252e-4f;
    p = fmaf(p, r, 6.75789699e-3f);
    p = fmaf(p, r, 5.11451208e-2f);
    p = fmaf(p, r, 2.47361543e-1f);
    p = fmaf(p, r, 7.25766461e-1f);
    p = fmaf(p, r, 1.0f);
    float q = 2.15950937e-2f;
    q = fmaf(q, r, -2.74233539e-1f);
    q = fmaf(q, r, 1.0f);
    return ldexpf(p / q, (int)n);
}

static u128_t mul64(uint64_t a, uint64_t b) {
    const uint64_t a0 = a & 0xFFFFFFFF, a1 = a >> 32;
    const uint64_t b0 = b & 0xFFFFFFFF, b1 = b >> 32;
    const uint64_t low = a0 * b0;
    const uint64_t mid0 = a1 * b0 + (low >> 32);
    const uint64_t mid1 = a0 * b1 + (mid0 & 0xFFFFFFFF);
    return (u128_t){
        .hi = a1 * b1 + (mid0 >> 32) + (mid1 >> 32),
        .lo = (mid1 << 32) | (low & 0xFFFFFFFF),
    };
}

static uint64_t pcg64(void) {
    const u128_t multiplier = { 0x2360ED051FC65DA4, 0x4385DF649FCCF645 };
    const u128_t s = state.rnd.state;
    const u128_t inc = state.rnd.increment;
    u128_t next = mul64(s.lo, multiplier.lo);
    next.hi += s.hi * multiplier.lo + s.lo * multiplier.hi + inc.hi;
    next.lo += inc.lo;
    next.hi += next.lo < inc.lo;
    state.rnd.state = next;
    const uint64_t bits = next.hi ^ next.lo;
    const int rotation = (int)(next.hi >> 58);
    return (bits >> rotation) | (bits << ((64 - rotation) & 63));
}

static double rnd(void) {
    return (double)(pcg64() >> 11) / 9007199254740992.0;
}

static double bell(double x) {
    return exp64(-0.5 * x * x);
}

static void ziggurat_init(void) {
    ziggurat_t* z = state.rnd.ziggurat;
    const int last = ZIGGURAT_LAYERS - 1;
    z[last].edge = ZIGGURAT_EDGE;
    for (int i = last - 1; i > 0; i--) {
        z[i].edge = sqrt(-2.0 * log64(ZIGGURAT_AREA / z[i + 1].edge + bell(z[i + 1].edge)));
    }
    z[0].edge = ZIGGURAT_AREA / bell(ZIGGURAT_EDGE);
    for (int i = 0; i < ZIGGURAT_LAYERS; i++) {
        const double inner = (i == 0) ? ZIGGURAT_EDGE : (i == 1) ? 0.0 : z[i - 1].edge;
        z[i].inside = (uint64_t)(inner / z[i].edge * ZIGGURAT_ONE + 0.5);
        z[i].density = (i == 0) ? 1.0 : bell(z[i].edge);
    }
}

static double rnd_normal_tail(void) {
    while (true) {
        const double x = -log64(1.0 - rnd()) / ZIGGURAT_EDGE;
        const double y = -log64(1.0 - rnd());
        if (2.0 * y > x * x) {
            return ZIGGURAT_EDGE + x;
        }
    }
}

static double rnd_normal(void) {
    while (true) {
        const uint64_t bits = pcg64();
        const uint64_t mantissa = (bits >> 9) & 0xFFFFFFFFFFFFF;
        const double sign = (bits & 0x100) ? -1.0 : 1.0;
        const int i = (int)(bits & 0xFF);
        const ziggurat_t* z = &state.rnd.ziggurat[i];
        const double x = (double)mantissa * (z->edge / ZIGGURAT_ONE);
        if (mantissa < z->inside) {
            return sign * x;
        }
        if (i == 0) {
            return (mantissa & 0x100) ? -rnd_normal_tail() : rnd_normal_tail();
        }
        if ((z[-1].density - z->density) * rnd() + z->density < bell(x)) {
            return sign * x;
        }
    }
}

static int mirror(int i, int size) {
    while ((i < 0) || (i >= size)) {
        i = (i < 0) ? -i : 2 * size - 2 - i;
    }
    return i;
}

static void blur(float* pixels, int width, int height, double sigma) {
    const int radius = (int)(sigma * 8.0 + 1.5) / 2;
    const int diameter = 2 * radius + 1;
    double sum = 0.0;
    for (int i = 0; i < diameter; i++) {
        sum += exp64(-0.5 * (i - radius) * (i - radius) / (sigma * sigma));
    }
    float weights[2 * MAX_BLUR_RADIUS + 1];
    for (int i = 0; i < diameter; i++) {
        weights[i] = (float)(exp64(-0.5 * (i - radius) * (i - radius) / (sigma * sigma)) / sum);
    }
    #pragma omp parallel for
    for (int y = 0; y < height; y++) {
        float row[IMAGE_SIZE + 2 * MAX_BLUR_RADIUS];
        float* dst = &state.scratch[y * width];
        for (int x = 0; x < width + 2 * radius; x++) {
            row[x] = pixels[y * width + mirror(x - radius, width)];
        }
        for (int x = 0; x < width; x++) {
            dst[x] = row[x] * weights[0];
        }
        for (int i = 1; i < diameter; i++) {
            for (int x = 0; x < width; x++) {
                dst[x] = fmaf(row[x + i], weights[i], dst[x]);
            }
        }
    }
    #pragma omp parallel for
    for (int y = 0; y < height; y++) {
        float* dst = &pixels[y * width];
        for (int x = 0; x < width; x++) {
            dst[x] = state.scratch[y * width + x] * weights[radius];
        }
        for (int i = 1; i <= radius; i++) {
            const float* above = &state.scratch[mirror(y - i, height) * width];
            const float* below = &state.scratch[mirror(y + i, height) * width];
            for (int x = 0; x < width; x++) {
                dst[x] = fmaf(below[x] + above[x], weights[radius + i], dst[x]);
            }
        }
    }
}

static float pairwise_sum(const float* values, int num) {
    if (num > 128) {
        const int half = num / 2 - (num / 2) % 8;
        return pairwise_sum(values, half) + pairwise_sum(values + half, num - half);
    }
    float lanes[8] = { 0 };
    const int num_whole = num - num % 8;
    for (int i = 0; i < num_whole; i++) {
        lanes[i % 8] += values[i];
    }
    float sum = ((lanes[0] + lanes[1]) + (lanes[2] + lanes[3])) + ((lanes[4] + lanes[5]) + (lanes[6] + lanes[7]));
    for (int i = num_whole; i < num; i++) {
        sum += values[i];
    }
    return sum;
}

static float deviation(const float* values, int num) {
    const float mean = pairwise_sum(values, num) / (float)num;
    for (int i = 0; i < num; i++) {
        const float d = values[i] - mean;
        state.scratch[i] = d * d;
    }
    return sqrtf(pairwise_sum(state.scratch, num) / (float)num);
}

static void make_noise(int width, int height, double size) {
    const int num = width * height;
    for (int i = 0; i < num; i++) {
        state.noise[i] = (float)rnd_normal();
    }
    blur(state.noise, width, height, size);
    const float unit = deviation(state.noise, num);
    for (int i = 0; i < num; i++) {
        state.noise[i] /= unit;
    }
}

static void make_grain(float* dst, int width, int height, const grain_t* grain, int num_grain, double age) {
    memset(dst, 0, (size_t)(width * height) * sizeof(float));
    for (int i = 0; i < num_grain; i++) {
        const float amount = (float)(grain[i].amount + grain[i].growth * age);
        make_noise(width, height, grain[i].size);
        for (int k = 0; k < width * height; k++) {
            dst[k] += state.noise[k] * amount;
        }
    }
}

static int crossing(int distance, int rise, int run, int offset) {
    if (rise == 0) {
        return offset;
    }
    const int64_t numerator = (int64_t)distance * rise + (int64_t)offset * run;
    const uint64_t inverse = UINT32_MAX / (uint64_t)abs(run);
    return (int)(((uint64_t)llabs(numerator) * inverse) >> 32);
}

static void fill_cell(int cell_x, int cell_y, point_t from, point_t to) {
    const int i = (STRIP_HEIGHT - 1 - cell_y) * STRIP_WIDTH + cell_x;
    const int height = to.y - from.y;
    state.cover[i] += height;
    state.area[i] += height * (from.x + to.x - 2 * cell_x * SUBPIXELS);
}

static void draw_line(point_t from, point_t to) {
    const int dx = to.x - from.x;
    const int dy = to.y - from.y;
    int cell_x = from.x / SUBPIXELS;
    int cell_y = from.y / SUBPIXELS;
    point_t p = from;
    while ((cell_x != to.x / SUBPIXELS) || (cell_y != to.y / SUBPIXELS)) {
        const int left = cell_x * SUBPIXELS;
        const int bottom = cell_y * SUBPIXELS;
        const int side = left + ((dx > 0) ? SUBPIXELS : 0) - from.x;
        const int level = bottom + ((dy > 0) ? SUBPIXELS : 0) - from.y;
        point_t next;
        if ((dy == 0) || ((dx != 0) && (abs(side * dy) <= abs(level * dx)))) {
            next.x = from.x + side;
            next.y = bottom + crossing(side, dy, dx, from.y - bottom);
            fill_cell(cell_x, cell_y, p, next);
            cell_x += (dx > 0) ? 1 : -1;
        }
        else {
            next.x = left + crossing(level, dx, dy, from.x - left);
            next.y = from.y + level;
            fill_cell(cell_x, cell_y, p, next);
            cell_y += (dy > 0) ? 1 : -1;
        }
        p = next;
    }
    fill_cell(cell_x, cell_y, p, to);
}

static void draw_curve(point_t a, point_t b, point_t c) {
    int bend = maxi(abs(a.x - 2 * b.x + c.x), abs(a.y - 2 * b.y + c.y));
    int num_lines = 1;
    while (bend > FLATNESS) {
        bend /= 4;
        num_lines *= 2;
    }
    point_t p = a;
    for (int i = 1; i <= num_lines; i++) {
        const int k = num_lines - i;
        const int scale = num_lines * num_lines;
        const point_t next = {
            .x = (a.x * k * k + 2 * b.x * k * i + c.x * i * i) / scale,
            .y = (a.y * k * k + 2 * b.y * k * i + c.y * i * i) / scale,
        };
        draw_line(p, next);
        p = next;
    }
}

static point_t place(point_t p, int pen) {
    return (point_t){
        .x = p.x * OUTLINE_SCALE + pen * SUBPIXELS,
        .y = p.y * OUTLINE_SCALE + BASELINE * SUBPIXELS,
        .type = p.type,
    };
}

static int draw_contour(const point_t* points, int pen) {
    point_t from = points[0];
    point_t control = { 0 };
    bool curved = false;
    int i = 0;
    while (true) {
        const bool closing = (points[i++].type & END) != 0;
        const point_t p = closing ? points[0] : points[i];
        if ((p.type & ON) && curved) {
            draw_curve(place(from, pen), place(control, pen), place(p, pen));
            from = p;
            curved = false;
        }
        else if (p.type & ON) {
            draw_line(place(from, pen), place(p, pen));
            from = p;
        }
        else {
            if (curved) {
                const point_t middle = { .x = (control.x + p.x) / 2, .y = (control.y + p.y) / 2 };
                draw_curve(place(from, pen), place(control, pen), place(middle, pen));
                from = middle;
            }
            control = p;
            curved = true;
        }
        if (closing) {
            return i;
        }
    }
}

static void draw_glyph(const glyph_t* glyph, int pen) {
    int i = 0;
    while (i < glyph->num_points) {
        i += draw_contour(&glyph->points[i], pen);
    }
}

static const glyph_t* find_glyph(char c) {
    for (int i = 0; i < COUNT(glyphs); i++) {
        if (glyphs[i].c == c) {
            return &glyphs[i];
        }
    }
    assert(false && "no outline for this character");
    return NULL;
}

static void draw_text(void) {
    double pen = STRIP_PADDING;
    char previous = 0;
    for (const char* c = TEXT; *c; c++) {
        const glyph_t* glyph = find_glyph(*c);
        if ((previous == 'A') && (*c == 'T')) {
            pen += (double)(KERNING_AT * FONT_SIZE) / FONT_UNITS;
        }
        draw_glyph(glyph, (int)(pen + 0.5));
        pen += (double)(glyph->advance * FONT_SIZE) / FONT_UNITS;
        previous = *c;
    }
    for (int y = 0; y < STRIP_HEIGHT; y++) {
        int cover = 0;
        for (int x = 0; x < STRIP_WIDTH; x++) {
            const int i = y * STRIP_WIDTH + x;
            cover += state.cover[i];
            const int area = 2 * SUBPIXELS * cover - state.area[i];
            state.strip[i] = (float)mini(abs(area) / (2 * SUBPIXELS), 255) / 255.0f;
        }
    }
}

static float strip_pixel(int x, int y) {
    const bool inside = (x >= 0) && (x < STRIP_WIDTH) && (y >= 0) && (y < STRIP_HEIGHT);
    return inside ? state.strip[y * STRIP_WIDTH + x] : 0.0f;
}

static float strip_sample(float x, float y) {
    const int x0 = (int)floorf(x);
    const int y0 = (int)floorf(y);
    const float tx = x - (float)x0;
    const float ty = y - (float)y0;
    const float top = strip_pixel(x0, y0);
    const float bottom = strip_pixel(x0, y0 + 1);
    const float upper = fmaf(tx, strip_pixel(x0 + 1, y0) - top, top);
    const float lower = fmaf(tx, strip_pixel(x0 + 1, y0 + 1) - bottom, bottom);
    return fmaf(ty, lower - upper, upper);
}

static void photocopy(double age) {
    make_grain(state.shift_x, STRIP_WIDTH, STRIP_HEIGHT, paper_slip, COUNT(paper_slip), age);
    make_grain(state.shift_y, STRIP_WIDTH, STRIP_HEIGHT, paper_slip, COUNT(paper_slip), age);
    for (int y = 0; y < STRIP_HEIGHT; y++) {
        for (int x = 0; x < STRIP_WIDTH; x++) {
            const int i = y * STRIP_WIDTH + x;
            state.copy[i] = strip_sample((float)x + state.shift_x[i], (float)y + state.shift_y[i]);
        }
    }
    blur(state.copy, STRIP_WIDTH, STRIP_HEIGHT, COPY_BLUR + COPY_BLUR_GROWTH * age);
    make_grain(state.dirt, STRIP_WIDTH, STRIP_HEIGHT, toner_dirt, COUNT(toner_dirt), age);
    const float threshold = (float)(THRESHOLD + THRESHOLD_GROWTH * age);
    for (int y = 0; y < STRIP_HEIGHT; y++) {
        const float fade = minf((float)mini(y, STRIP_HEIGHT - 1 - y) / STRIP_FADE, 1.0f);
        for (int x = 0; x < STRIP_WIDTH; x++) {
            const int i = y * STRIP_WIDTH + x;
            const float toner = state.copy[i] + state.dirt[i];
            state.strip[i] = 1.0f / (1.0f + exp32((threshold - toner) * TONER_CONTRAST)) * fade;
        }
    }
}

static void paste_strip(double top) {
    const int y0 = (int)lrint(top);
    for (int y = 0; y < STRIP_HEIGHT; y++) {
        for (int x = 0; x < STRIP_WIDTH; x++) {
            float* dst = &state.page[(y0 + y) * IMAGE_SIZE + STRIP_X + x];
            *dst = maxf(*dst, state.strip[y * STRIP_WIDTH + x]);
        }
    }
}

static void print_copies(void) {
    const double distance = (double)(IMAGE_SIZE - 2 * MARGIN - TEXT_HEIGHT) / (NUM_COPIES - 1);
    for (int i = 0; i < NUM_COPIES; i++) {
        paste_strip(MARGIN - TEXT_TOP + i * distance);
        photocopy((double)i / (NUM_COPIES - 1));
    }
}

static void cubic_weights(float t, float* w) {
    const float a = -0.75f;
    const float u = 1.0f - t;
    w[0] = ((a * (t + 1.0f) - 5.0f * a) * (t + 1.0f) + 8.0f * a) * (t + 1.0f) - 4.0f * a;
    w[1] = ((a + 2.0f) * t - (a + 3.0f)) * t * t + 1.0f;
    w[2] = ((a + 2.0f) * u - (a + 3.0f)) * u * u + 1.0f;
    w[3] = 1.0f - w[0] - w[1] - w[2];
}

static float cloud_row(int row, int col, const float* w) {
    const float* src = &state.noise[clampi(row, 0, CLOUD_SIZE - 1) * CLOUD_SIZE];
    const float left = src[clampi(col - 1, 0, CLOUD_SIZE - 1)] * w[0] + src[clampi(col, 0, CLOUD_SIZE - 1)] * w[1];
    const float right = src[clampi(col + 1, 0, CLOUD_SIZE - 1)] * w[2] + src[clampi(col + 2, 0, CLOUD_SIZE - 1)] * w[3];
    return left + right;
}

static float cloud_sample(int x, int y) {
    const float u = ((float)x + 0.5f) / CLOUD_STEP - 0.5f;
    const float v = ((float)y + 0.5f) / CLOUD_STEP - 0.5f;
    const int col = (int)floorf(u);
    const int row = (int)floorf(v);
    float wx[4], wy[4];
    cubic_weights(u - (float)col, wx);
    cubic_weights(v - (float)row, wy);
    const float upper = fmaf(cloud_row(row - 1, col, wx), wy[0], cloud_row(row, col, wx) * wy[1]);
    const float lower = fmaf(cloud_row(row + 1, col, wx), wy[2], cloud_row(row + 2, col, wx) * wy[3]);
    return upper + lower;
}

static void wear_ink(void) {
    blur(state.page, IMAGE_SIZE, IMAGE_SIZE, INK_BLUR);
    make_grain(state.overlay, IMAGE_SIZE, IMAGE_SIZE, ink_grain, COUNT(ink_grain), 0.0);
    make_noise(CLOUD_SIZE, CLOUD_SIZE, ink_clouds.size);
    #pragma omp parallel for
    for (int y = 0; y < IMAGE_SIZE; y++) {
        for (int x = 0; x < IMAGE_SIZE; x++) {
            const int i = y * IMAGE_SIZE + x;
            const float grain = state.overlay[i] + cloud_sample(x, y) * (float)ink_clouds.amount;
            state.page[i] = saturate(state.page[i] * (INK_DENSITY + grain));
        }
    }
}

static void add_specks(void) {
    make_noise(IMAGE_SIZE, IMAGE_SIZE, SPECK_SIZE);
    for (int i = 0; i < NUM_PIXELS; i++) {
        state.overlay[i] = (state.noise[i] > SPECK_THRESHOLD) ? 1.0f : 0.0f;
    }
    blur(state.overlay, IMAGE_SIZE, IMAGE_SIZE, SPECK_BLUR);
    for (int i = 0; i < NUM_PIXELS; i++) {
        state.page[i] = maxf(state.page[i], state.overlay[i] * SPECK_DENSITY);
    }
}

static void develop(void) {
    make_grain(state.overlay, IMAGE_SIZE, IMAGE_SIZE, film_grain, COUNT(film_grain), 0.0);
    for (int i = 0; i < NUM_PIXELS; i++) {
        const float tone = BLACK_LEVEL + (WHITE_LEVEL - BLACK_LEVEL) * state.page[i] + state.overlay[i];
        state.bytes[i] = (uint8_t)maxf(0.0f, minf(255.0f, tone));
    }
}

int main(int argc, char* argv[]) {
    if (argc != 2) {
        fprintf(stderr, "usage: %s <output.png>\n", argv[0]);
        return EXIT_FAILURE;
    }
    ziggurat_init();
    draw_text();
    print_copies();
    wear_ink();
    add_specks();
    develop();
    if (!stbi_write_png(argv[1], IMAGE_SIZE, IMAGE_SIZE, 1, state.bytes, IMAGE_SIZE)) {
        fprintf(stderr, "cannot write %s\n", argv[1]);
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}

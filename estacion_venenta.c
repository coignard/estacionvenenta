#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#define COUNT(array)        ((int)(sizeof(array) / sizeof((array)[0])))

#define IMAGE_SIZE          (3000)
#define NUM_PIXELS          (IMAGE_SIZE * IMAGE_SIZE)
#define SUBPIXELS           (3)

#define COLOR_RED           (0xED)
#define COLOR_GREEN         (0x23)
#define COLOR_BLUE          (0x0D)

#define DRAFT_CENTER        (590.0f)
#define DRAFT_RADIUS        (512.0f)

#define FIELD_SIZE          (2048)
#define FIELD_EXTENT        (1.25f)

#define SYMBOL_SCALE        (0.87f)
#define HALF_DEPTH          (0.042f)
#define BEVEL_SIZE          (0.010f)
#define BEVEL_ROUNDING      (0.006f)

#define MARCH_STEPS         (160)
#define MARCH_SCALE         (0.9f)
#define MARCH_EPSILON       (0.0004f)
#define NORMAL_EPSILON      (0.0015f)

#define EDGE_LIGHT          (0.40f)
#define WALL_LIGHT          (0.40f)
#define WALL_AMBIENT        (0.16f)

#define SOFTNESS            (1.6)
#define GRAIN_SEED          (1792)
#define GRAIN_SIZE          (1.5)
#define GRAIN_BASE          (0.010f)
#define GRAIN_GAIN          (0.030f)
#define GRAIN_UNIFORMS      (12)

#define MAX_BLUR_RADIUS     (16)

typedef struct {
    int x, y;
} point_t;

typedef struct {
    int num_points;
    const point_t* points;
} outline_t;

typedef struct {
    float x, y, z;
} vec3_t;

static const point_t ring_outside[] = {
    {  736,   86 }, {  682,   77 }, {  526,   81 }, {  440,  101 }, {  336,  145 }, {  271,  190 },
    {  220,  232 }, {  189,  266 }, {  145,  329 }, {  103,  410 }, {   89,  458 }, {   77,  521 },
    {   77,  604 }, {   95,  707 }, {  119,  775 }, {  124,  806 }, {  139,  835 }, {  218,  944 },
    {  242,  969 }, {  294, 1008 }, {  374, 1052 }, {  503, 1101 }, {  644, 1099 }, {  738, 1078 },
    {  774, 1066 }, {  825, 1038 }, {  912,  978 }, {  943,  948 }, { 1041,  816 }, { 1081,  734 },
    { 1101,  647 }, { 1101,  543 }, { 1090,  469 }, { 1062,  396 }, { 1005,  297 }, {  963,  237 },
    {  921,  190 }, {  805,  114 },
};

static const point_t ring_inside[] = {
    {  571,  139 }, {  670,  139 }, {  727,  151 }, {  805,  181 }, {  854,  216 }, {  891,  251 },
    {  961,  333 }, {  999,  396 }, { 1021,  458 }, { 1033,  563 }, { 1032,  656 }, { 1019,  714 },
    {  970,  806 }, {  933,  859 }, {  879,  915 }, {  787,  987 }, {  724, 1016 }, {  650, 1030 },
    {  523, 1030 }, {  419, 1004 }, {  342,  964 }, {  260,  889 }, {  187,  797 }, {  156,  733 },
    {  141,  672 }, {  145,  510 }, {  166,  427 }, {  217,  335 }, {  263,  276 }, {  324,  219 },
    {  418,  172 }, {  480,  153 },
};

static const point_t left_dot[] = {
    {  427,  284 }, {  408,  302 }, {  402,  313 }, {  399,  322 }, {  399,  334 }, {  401,  347 },
    {  406,  357 }, {  412,  367 }, {  424,  377 }, {  433,  381 }, {  445,  384 }, {  460,  384 },
    {  475,  381 }, {  487,  376 }, {  495,  370 }, {  504,  360 }, {  509,  348 }, {  511,  341 },
    {  510,  322 }, {  506,  307 }, {  502,  301 }, {  497,  296 }, {  489,  290 }, {  479,  286 },
    {  466,  282 }, {  455,  280 }, {  444,  280 },
};

static const point_t middle_dot[] = {
    {  583,  282 }, {  576,  284 }, {  562,  291 }, {  553,  298 }, {  545,  306 }, {  542,  311 },
    {  539,  323 }, {  540,  342 }, {  543,  353 }, {  548,  361 }, {  556,  369 }, {  561,  373 },
    {  570,  377 }, {  590,  382 }, {  602,  382 }, {  609,  380 }, {  620,  374 }, {  626,  368 },
    {  632,  361 }, {  637,  347 }, {  637,  322 }, {  633,  311 }, {  629,  302 }, {  613,  287 },
    {  602,  282 },
};

static const point_t right_dot[] = {
    {  707,  281 }, {  695,  284 }, {  678,  294 }, {  672,  300 }, {  665,  310 }, {  660,  323 },
    {  659,  329 }, {  659,  347 }, {  666,  364 }, {  670,  370 }, {  679,  377 }, {  689,  382 },
    {  707,  387 }, {  728,  387 }, {  735,  385 }, {  754,  373 }, {  760,  366 }, {  764,  357 },
    {  767,  346 }, {  767,  325 }, {  763,  304 }, {  759,  297 }, {  747,  287 }, {  732,  281 },
};

static const point_t left_ray[] = {
    {  427,  445 }, {  458,  462 }, {  351,  880 }, {  256,  804 },
};

static const point_t middle_ray[] = {
    {  561,  442 }, {  610,  442 }, {  689,  964 }, {  459,  939 },
};

static const point_t right_ray[] = {
    {  743,  426 }, {  900,  835 }, {  790,  924 }, {  709,  458 },
};

static const outline_t outlines[] = {
    { COUNT(ring_outside), ring_outside },
    { COUNT(ring_inside), ring_inside },
    { COUNT(left_dot), left_dot },
    { COUNT(middle_dot), middle_dot },
    { COUNT(right_dot), right_dot },
    { COUNT(left_ray), left_ray },
    { COUNT(middle_ray), middle_ray },
    { COUNT(right_ray), right_ray },
};

static const vec3_t view_dir = { 0.0f, -1.0f, -1.0f };
static const vec3_t edge_light_dir = { -0.6f, -0.8f, 0.0f };
static const vec3_t wall_light_dir = { 0.92f, 0.38f, 0.0f };

static struct {
    uint32_t rnd;
    float field[FIELD_SIZE][FIELD_SIZE];
    float light[NUM_PIXELS];
    float cover[NUM_PIXELS];
    float grain[NUM_PIXELS];
    float scratch[NUM_PIXELS];
    uint8_t bytes[NUM_PIXELS][3];
} state = {
    .rnd = GRAIN_SEED,
};

static float minf(float a, float b) {
    return (a < b) ? a : b;
}

static float maxf(float a, float b) {
    return (a > b) ? a : b;
}

static float clamp(float x, float lo, float hi) {
    return maxf(lo, minf(hi, x));
}

static float mix(float a, float b, float t) {
    return a + (b - a) * t;
}

static float smooth_max(float a, float b, float rounding) {
    const float h = maxf(rounding - fabsf(a - b), 0.0f) / rounding;
    return maxf(a, b) + h * h * rounding * 0.25f;
}

static double exp64(double x) {
    const double small = x / 1024.0;
    double term = 1.0;
    double sum = 1.0;
    for (int i = 1; i < 12; i++) {
        term *= small / i;
        sum += term;
    }
    for (int i = 0; i < 10; i++) {
        sum *= sum;
    }
    return sum;
}

static vec3_t vec3(float x, float y, float z) {
    return (vec3_t){ x, y, z };
}

static vec3_t add(vec3_t a, vec3_t b) {
    return vec3(a.x + b.x, a.y + b.y, a.z + b.z);
}

static vec3_t scale(vec3_t v, float s) {
    return vec3(v.x * s, v.y * s, v.z * s);
}

static float dot(vec3_t a, vec3_t b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

static vec3_t normalize(vec3_t v) {
    return scale(v, 1.0f / sqrtf(dot(v, v)));
}

static float outline_distance(float x, float y) {
    float nearest = INFINITY;
    bool inside = false;
    for (int i = 0; i < COUNT(outlines); i++) {
        const outline_t* outline = &outlines[i];
        for (int k = 0; k < outline->num_points; k++) {
            const point_t a = outline->points[k];
            const point_t b = outline->points[(k + 1) % outline->num_points];
            const float ex = (float)(b.x - a.x);
            const float ey = (float)(b.y - a.y);
            const float px = x - (float)a.x;
            const float py = y - (float)a.y;
            const float t = clamp((px * ex + py * ey) / (ex * ex + ey * ey), 0.0f, 1.0f);
            const float dx = px - ex * t;
            const float dy = py - ey * t;
            nearest = minf(nearest, dx * dx + dy * dy);
            if (((float)a.y > y) != ((float)b.y > y) && (px < ex * py / ey)) {
                inside = !inside;
            }
        }
    }
    return inside ? -sqrtf(nearest) : sqrtf(nearest);
}

static float field_to_draft(int i) {
    const float unit = ((float)i / (FIELD_SIZE - 1) * 2.0f - 1.0f) * FIELD_EXTENT;
    return unit * DRAFT_RADIUS + DRAFT_CENTER;
}

static void field_init(void) {
    #pragma omp parallel for
    for (int y = 0; y < FIELD_SIZE; y++) {
        for (int x = 0; x < FIELD_SIZE; x++) {
            state.field[y][x] = outline_distance(field_to_draft(x), field_to_draft(y)) / DRAFT_RADIUS;
        }
    }
}

static float field_coord(float x) {
    return clamp((x / FIELD_EXTENT + 1.0f) * 0.5f * (FIELD_SIZE - 1), 0.0f, FIELD_SIZE - 1.001f);
}

static float field_sample(float x, float y) {
    const float u = field_coord(x);
    const float v = field_coord(y);
    const int col = (int)u;
    const int row = (int)v;
    const float* top = &state.field[row][col];
    const float* bottom = &state.field[row + 1][col];
    const float t = u - (float)col;
    return mix(mix(top[0], top[1], t), mix(bottom[0], bottom[1], t), v - (float)row);
}

static float symbol_distance(vec3_t p) {
    const float side = field_sample(p.x, p.y);
    const float face = fabsf(p.z) - HALF_DEPTH;
    const float bevel = (side + face + BEVEL_SIZE) * sqrtf(0.5f);
    return smooth_max(maxf(side, face), bevel, BEVEL_ROUNDING);
}

static vec3_t symbol_normal(vec3_t p) {
    const float e = NORMAL_EPSILON;
    return normalize(vec3(
        symbol_distance(vec3(p.x + e, p.y, p.z)) - symbol_distance(vec3(p.x - e, p.y, p.z)),
        symbol_distance(vec3(p.x, p.y + e, p.z)) - symbol_distance(vec3(p.x, p.y - e, p.z)),
        symbol_distance(vec3(p.x, p.y, p.z + e)) - symbol_distance(vec3(p.x, p.y, p.z - e))));
}

static bool march(vec3_t origin, vec3_t dir, vec3_t* hit) {
    float t = (HALF_DEPTH - origin.z) / dir.z;
    const float end = (-HALF_DEPTH - origin.z) / dir.z;
    for (int i = 0; (i < MARCH_STEPS) && (t < end); i++) {
        *hit = add(origin, scale(dir, t));
        const float distance = symbol_distance(*hit);
        if (distance < MARCH_EPSILON) {
            return true;
        }
        t += distance * MARCH_SCALE;
    }
    return false;
}

static float shade(vec3_t p) {
    const vec3_t normal = symbol_normal(p);
    const float front = maxf(normal.z, 0.0f);
    const float edge = maxf(dot(normal, edge_light_dir), 0.0f);
    const float wall = WALL_AMBIENT + WALL_LIGHT * maxf(dot(normal, wall_light_dir), 0.0f);
    return front + edge * front * EDGE_LIGHT + (1.0f - front) * wall;
}

static float to_screen(int pixel, int subpixel) {
    return (((float)pixel + ((float)subpixel + 0.5f) / SUBPIXELS) / IMAGE_SIZE - 0.5f) * 2.0f;
}

static bool trace(float x, float y, vec3_t* hit) {
    const vec3_t face = { x / SYMBOL_SCALE, y / SYMBOL_SCALE, 0.0f };
    return march(add(face, scale(view_dir, -HALF_DEPTH)), normalize(view_dir), hit);
}

static void render_pixel(int x, int y) {
    float light = 0.0f;
    int cover = 0;
    for (int i = 0; i < SUBPIXELS * SUBPIXELS; i++) {
        vec3_t hit;
        if (trace(to_screen(x, i % SUBPIXELS), to_screen(y, i / SUBPIXELS), &hit)) {
            light += shade(hit);
            cover++;
        }
    }
    state.light[y * IMAGE_SIZE + x] = light / (SUBPIXELS * SUBPIXELS);
    state.cover[y * IMAGE_SIZE + x] = (float)cover / (SUBPIXELS * SUBPIXELS);
}

static void render(void) {
    #pragma omp parallel for schedule(dynamic, 16)
    for (int y = 0; y < IMAGE_SIZE; y++) {
        for (int x = 0; x < IMAGE_SIZE; x++) {
            render_pixel(x, y);
        }
    }
}

static uint32_t xorshift32(void) {
    uint32_t x = state.rnd;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return state.rnd = x;
}

static float rnd_normal(void) {
    float sum = 0.0f;
    for (int i = 0; i < GRAIN_UNIFORMS; i++) {
        sum += (float)(xorshift32() >> 8) / 16777216.0f - 0.5f;
    }
    return sum;
}

static int mirror(int i) {
    if (i < 0) {
        return -i;
    }
    return (i < IMAGE_SIZE) ? i : 2 * IMAGE_SIZE - 2 - i;
}

static float blur(float* pixels, double sigma) {
    const int radius = (int)ceil(sigma * 4.0);
    float weights[2 * MAX_BLUR_RADIUS + 1];
    float sum = 0.0f;
    float energy = 0.0f;
    for (int i = -radius; i <= radius; i++) {
        weights[i + radius] = (float)exp64(-0.5 * i * i / (sigma * sigma));
        sum += weights[i + radius];
    }
    for (int i = 0; i <= 2 * radius; i++) {
        weights[i] /= sum;
        energy += weights[i] * weights[i];
    }
    #pragma omp parallel for
    for (int y = 0; y < IMAGE_SIZE; y++) {
        for (int x = 0; x < IMAGE_SIZE; x++) {
            float value = 0.0f;
            for (int i = -radius; i <= radius; i++) {
                value += weights[i + radius] * pixels[y * IMAGE_SIZE + mirror(x + i)];
            }
            state.scratch[y * IMAGE_SIZE + x] = value;
        }
    }
    #pragma omp parallel for
    for (int y = 0; y < IMAGE_SIZE; y++) {
        for (int x = 0; x < IMAGE_SIZE; x++) {
            float value = 0.0f;
            for (int i = -radius; i <= radius; i++) {
                value += weights[i + radius] * state.scratch[mirror(y + i) * IMAGE_SIZE + x];
            }
            pixels[y * IMAGE_SIZE + x] = value;
        }
    }
    return energy;
}

static uint8_t to_byte(float x) {
    return (uint8_t)(clamp(x, 0.0f, 255.0f) + 0.5f);
}

static void develop(void) {
    for (int i = 0; i < NUM_PIXELS; i++) {
        state.grain[i] = rnd_normal();
    }
    blur(state.light, SOFTNESS);
    blur(state.cover, SOFTNESS);
    const float grain_unit = blur(state.grain, GRAIN_SIZE);
    for (int i = 0; i < NUM_PIXELS; i++) {
        const float grain = state.grain[i] / grain_unit * (GRAIN_BASE + GRAIN_GAIN * sqrtf(state.light[i]));
        const float light = state.light[i] + grain * state.cover[i];
        state.bytes[i][0] = to_byte(light * COLOR_RED);
        state.bytes[i][1] = to_byte(light * COLOR_GREEN);
        state.bytes[i][2] = to_byte(light * COLOR_BLUE);
    }
}

int main(int argc, char* argv[]) {
    if (argc != 2) {
        fprintf(stderr, "usage: %s <output.png>\n", argv[0]);
        return EXIT_FAILURE;
    }
    field_init();
    render();
    develop();
    if (!stbi_write_png(argv[1], IMAGE_SIZE, IMAGE_SIZE, 3, state.bytes, IMAGE_SIZE * 3)) {
        fprintf(stderr, "cannot write %s\n", argv[1]);
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}

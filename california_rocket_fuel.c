#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#define PI                  (3.14159265358979323846)
#define LN2_HI              (0.693147180369123816490)
#define LN2_LO              (1.90821492927058770002e-10)
#define SQRT2               (1.41421356237309504880)

#define IMAGE_SIZE          (3000)
#define NUM_PIXELS          (IMAGE_SIZE * IMAGE_SIZE)
#define SUBPIXELS           (2)

#define LAYOUT_SEED         (11)
#define LAYOUT_WARMUP       (40)
#define CENTER              (0.5f)
#define BALL_RADIUS         (0.4f)
#define NUM_LAYERS          (3)
#define LAYER_DEPTH         (0.34f)
#define NUM_OUTER_TABLETS   (345)
#define MAX_TABLETS         (NUM_LAYERS * NUM_OUTER_TABLETS)
#define SPHERE_PER_HEXAGON  (14.5103950f)
#define PACKING             (0.985f)
#define HIDDEN_BELOW        (-0.45f)

#define SPREAD_STEPS        (500)
#define SPREAD_RATE         (0.16f)
#define SPREAD_COOLDOWN     (520.0f)
#define SAME_LAYER_REACH    (1.25f)
#define OUTER_LAYER_REACH   (0.75f)
#define OUTER_LAYER_FORCE   (0.7f)

#define MAX_LEAN            (0.698132f)
#define RADIUS_JITTER       (0.06f)
#define PLACE_ATTEMPTS      (26)
#define OUTER_LEAN_DECAY    (0.80f)
#define OUTER_SINK_AFTER    (15)
#define OUTER_SINK          (0.050f)
#define INNER_LEAN_DECAY    (0.93f)
#define INNER_SINK          (0.045f)
#define NEIGHBOR_DISTANCE   (0.80f)
#define MAX_OVERLAP         (0.012f)

#define TABLET_RADIUS       (0.425f)
#define TABLET_HALF_HEIGHT  (0.135f)
#define TABLET_BOUND_SQ     (0.21f)
#define TABLET_BOUND_Z      (0.46f)
#define BEVEL_SIZE          (0.040f)
#define BEVEL_OFFSET        (TABLET_HALF_HEIGHT + (TABLET_RADIUS - BEVEL_SIZE))
#define BEVEL_ROUNDING      (0.012f)
#define SCORE_HALF_WIDTH    (0.030f)
#define SCORE_DEPTH         (0.032f)
#define SCORE_SLOPE         (0.0219f)
#define SCORE_ROUNDING      (0.005f)
#define SQRT_HALF           (0.7071f)

#define NUM_PROBE_RINGS     (5)
#define NUM_RING_PROBES     (32)
#define NUM_PROBES          (NUM_PROBE_RINGS * NUM_RING_PROBES)

#define MARCH_START         (0.47f)
#define MARCH_STEPS         (70)
#define MARCH_SCALE         (0.9f)
#define MARCH_EPSILON       (0.0006f)
#define NORMAL_EPSILON      (0.002f)
#define CORE_DEPTH          (1.9f)
#define FAR_AWAY            (-1e9f)

#define LIGHT_X             (-0.46f)
#define LIGHT_Y             (-0.56f)
#define LIGHT_Z             (0.69f)
#define LIGHT_WRAP          (0.30f)
#define AMBIENT_LIGHT       (0.05f)
#define NIGHT_SIDE_LIGHT    (0.10f)
#define DUSK_BEGIN          (0.40f)
#define DUSK_END            (-0.45f)
#define CAVITY_LIGHT        (0.07f)
#define CAVITY_DEPTH        (0.75f)
#define CAVITY_TOP          (0.10f)
#define SCORE_DARKNESS      (0.62f)
#define SCORE_DARK_WIDTH    (0.034f)
#define SCORE_DARK_DEPTH    (0.026f)
#define SCORE_DARK_RADIUS   (0.400f)
#define SCORE_DARK_FADE     (0.022f)

#define EXPOSURE            (1.45f)
#define WHITE_POINT         (1.6)
#define SOFTNESS            (2.4)
#define BLACK_LEVEL         (0.012f)
#define GRAIN_SIZE          (1.5)
#define GRAIN_BASE          (0.012f)
#define GRAIN_GAIN          (0.026f)

#define ZIGGURAT_LAYERS     (256)
#define ZIGGURAT_EDGE       (3.6541528853610087963519472518)
#define ZIGGURAT_AREA       (0.0049286732339746549)
#define ZIGGURAT_ONE        (8388608.0)

#define MAX_BLUR_RADIUS     (16)

typedef struct {
    uint64_t hi, lo;
} u128_t;

typedef struct {
    float scale;
    float density;
    uint32_t inside;
} ziggurat_t;

typedef union {
    float value;
    uint32_t bits;
} float_bits_t;

typedef struct {
    float x, y, z;
} vec3_t;

typedef struct {
    vec3_t x, y, z;
} basis_t;

typedef struct {
    vec3_t pos;
    basis_t basis;
    float light;
} tablet_t;

typedef struct {
    float radius;
    int num_dirs;
    vec3_t dirs[NUM_OUTER_TABLETS];
} layer_t;

typedef struct {
    vec3_t right, down, toward;
} view_t;

static struct {
    uint32_t layout_rnd;
    struct {
        u128_t state;
        u128_t increment;
        uint32_t spare;
        bool has_spare;
        ziggurat_t ziggurat[ZIGGURAT_LAYERS];
    } grain_rnd;
    float pitch;
    float per_pitch;
    layer_t layers[NUM_LAYERS];
    vec3_t probes[NUM_PROBES];
    int num_tablets;
    tablet_t tablets[MAX_TABLETS];
    float pixels[NUM_PIXELS];
    float grain[NUM_PIXELS];
    float scratch[NUM_PIXELS];
    uint8_t bytes[NUM_PIXELS];
} state = {
    .layout_rnd = LAYOUT_SEED,
    .grain_rnd = {
        .state = { 0x2788818B6FCD6AFC, 0xFAFC625509CD1379 },
        .increment = { 0x143C0551A8803739, 0x104A433B7FA0D1C1 },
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

static void sincos32(float angle, float* s, float* c) {
    const int quadrant = (int)floor(angle * (2.0 / PI) + 0.5);
    const double x = angle - quadrant * (PI / 2.0);
    const double xx = x * x;
    double p = -0x1.994eb3774cf24p-13;
    p = p * xx + 0x1.1107605230bc4p-7;
    p = p * xx - 0x1.555545995a603p-3;
    const double sine = x + x * xx * p;
    double q = 0x1.99343027bf8c3p-16;
    q = q * xx - 0x1.6c087e89a359dp-10;
    q = q * xx + 0x1.55553e1068f19p-5;
    q = q * xx - 0x1.ffffffd0c621cp-2;
    const double cosine = 1.0 + xx * q;
    const float sines[4] = { (float)sine, (float)cosine, (float)-sine, (float)-cosine };
    *s = sines[quadrant & 3];
    *c = sines[(quadrant + 1) & 3];
}

static float hypot32(float x, float y) {
    return (float)sqrt((double)x * x + (double)y * y);
}

static float inverse_sqrt(float x) {
    float_bits_t cell = { .value = x };
    cell.bits = (cell.bits & 0xFFFFE000) | 0x1000;
    float_bits_t guess = { .value = (float)(1.0 / sqrt(cell.value)) };
    guess.bits = (guess.bits + 0x400) & 0xFFFFF800;
    const float g = guess.value;
    return fmaf(g, x * g, -3.0f) * (g * -0.5f);
}

static float smoothstep_between(float lo, float hi, float t) {
    return fmaf((hi - lo) * fmaf(t, -2.0f, 3.0f), t * t, lo);
}

static float smooth_max(float a, float b, float rounding) {
    const float h = maxf(rounding - fabsf(a - b), 0.0f) * (1.0f / rounding);
    return fmaf(h * h, rounding * 0.25f, maxf(a, b));
}

static uint32_t xorshift32(void) {
    uint32_t x = state.layout_rnd;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return state.layout_rnd = x;
}

static float rnd(void) {
    return (float)(xorshift32() & 0xFFFFFF) / 16777216.0f;
}

static float rnd_angle(void) {
    return (float)(xorshift32() & 0xFFFFFF) * (float)(2.0 * PI / 16777216.0);
}

static vec3_t vec3(float x, float y, float z) {
    return (vec3_t){ x, y, z };
}

static vec3_t add(vec3_t a, vec3_t b) {
    return vec3(a.x + b.x, a.y + b.y, a.z + b.z);
}

static vec3_t sub(vec3_t a, vec3_t b) {
    return vec3(a.x - b.x, a.y - b.y, a.z - b.z);
}

static vec3_t scale(vec3_t v, float s) {
    return vec3(v.x * s, v.y * s, v.z * s);
}

static vec3_t add_scaled(vec3_t a, vec3_t b, float s) {
    return vec3(fmaf(b.x, s, a.x), fmaf(b.y, s, a.y), fmaf(b.z, s, a.z));
}

static float dot(vec3_t a, vec3_t b) {
    return fmaf(a.z, b.z, fmaf(a.x, b.x, a.y * b.y));
}

static vec3_t to_world(const basis_t* b, vec3_t v) {
    return add_scaled(add_scaled(scale(b->y, v.y), b->x, v.x), b->z, v.z);
}

static vec3_t to_local(const basis_t* b, vec3_t v) {
    return vec3(dot(b->x, v), dot(b->y, v), dot(b->z, v));
}

static basis_t basis_facing(vec3_t n) {
    const float h = 1.0f / (1.0f + n.z);
    const float xy = -n.x * n.y * h;
    return (basis_t){
        .x = { fmaf(-(n.x * n.x), h, 1.0f), xy, -n.x },
        .y = { xy, fmaf(-(n.y * n.y), h, 1.0f), -n.y },
        .z = n,
    };
}

static basis_t basis_leaning(float angle, float heading_sin, float heading_cos) {
    float s, c;
    sincos32(angle, &s, &c);
    const float xx = heading_cos * heading_cos;
    const float yy = heading_sin * heading_sin;
    const float xy = heading_sin * heading_cos * (c - 1.0f);
    return (basis_t){
        .x = { fmaf(xx, c, yy), xy, -(s * heading_cos) },
        .y = { xy, fmaf(yy, c, xx), -(s * heading_sin) },
        .z = { s * heading_cos, s * heading_sin, c },
    };
}

static basis_t basis_spun(basis_t b, float s, float c) {
    return (basis_t){
        .x = { fmaf(c, b.x.x, s * b.y.x), fmaf(s, b.y.y, c * b.x.y), fmaf(c, b.x.z, s * b.y.z) },
        .y = { fmaf(-s, b.x.x, c * b.y.x), fmaf(c, b.y.y, -s * b.x.y), fmaf(-s, b.x.z, c * b.y.z) },
        .z = b.z,
    };
}

static basis_t basis_mul(basis_t parent, basis_t child) {
    return (basis_t){
        .x = to_world(&parent, child.x),
        .y = to_world(&parent, child.y),
        .z = to_world(&parent, child.z),
    };
}

static float tablet_distance(vec3_t p) {
    const float r = hypot32(p.x, p.y);
    const float height = fabsf(p.z);
    const float body = maxf(r - TABLET_RADIUS, height - TABLET_HALF_HEIGHT);
    const float bevel = (height - BEVEL_OFFSET + r) * SQRT_HALF;
    const float across = fmaf(-fabsf(p.x), 1.0f / SCORE_HALF_WIDTH, 1.0f);
    const float score = fmaf(p.z - TABLET_HALF_HEIGHT, 1.0f / SCORE_DEPTH, across) * SCORE_SLOPE;
    return smooth_max(smooth_max(body, bevel, BEVEL_ROUNDING), score, SCORE_ROUNDING);
}

static void probes_init(void) {
    static const struct { float radius, height; } rings[NUM_PROBE_RINGS] = {
        { 0.42f, -0.100f },
        { 0.42f,  0.100f },
        { 0.42f,  0.000f },
        { 0.24f,  0.134f },
        { 0.24f, -0.134f },
    };
    for (int i = 0; i < NUM_PROBES; i++) {
        const int ring = i % NUM_PROBE_RINGS;
        float s, c;
        sincos32((float)(i / NUM_PROBE_RINGS) * (float)(2.0 * PI / NUM_RING_PROBES), &s, &c);
        state.probes[i] = vec3(rings[ring].radius * c, rings[ring].radius * s, rings[ring].height);
    }
}

static vec3_t tablet_offset(const tablet_t* from, const tablet_t* to) {
    const vec3_t offset = sub(to->pos, from->pos);
    return vec3(offset.x * state.per_pitch, offset.y * state.per_pitch, offset.z);
}

static bool tablet_pokes_into(const tablet_t* a, const tablet_t* b) {
    const vec3_t offset = tablet_offset(b, a);
    for (int i = 0; i < NUM_PROBES; i++) {
        const vec3_t p = add(offset, to_world(&a->basis, state.probes[i]));
        if (tablet_distance(to_local(&b->basis, p)) < -MAX_OVERLAP) {
            return true;
        }
    }
    return false;
}

static bool tablet_fits(const tablet_t* t) {
    for (int i = 0; i < state.num_tablets; i++) {
        const tablet_t* other = &state.tablets[i];
        const vec3_t offset = tablet_offset(other, t);
        if (dot(offset, offset) > NEIGHBOR_DISTANCE) {
            continue;
        }
        if (tablet_pokes_into(t, other) || tablet_pokes_into(other, t)) {
            return false;
        }
    }
    return true;
}

static float ball_light(vec3_t dir) {
    const float side = fmaf(dir.x, LIGHT_X, dir.z * LIGHT_Z) + fmaf(dir.y, LIGHT_Y, -DUSK_END);
    return smoothstep_between(NIGHT_SIDE_LIGHT, 1.0f, saturate(side * (1.0f / (DUSK_BEGIN - DUSK_END))));
}

static void tablet_place(int layer_index, vec3_t dir) {
    float spin_sin, spin_cos, heading_sin, heading_cos;
    sincos32(rnd_angle(), &spin_sin, &spin_cos);
    sincos32(rnd_angle(), &heading_sin, &heading_cos);
    float lean = sqrtf(rnd()) * MAX_LEAN;
    float radius = fmaf((rnd() - 0.5f) * RADIUS_JITTER, state.pitch, state.layers[layer_index].radius);
    const basis_t facing = basis_facing(dir);

    for (int attempt = 0; attempt < PLACE_ATTEMPTS; attempt++) {
        const basis_t leaning = basis_leaning(lean, heading_sin, heading_cos);
        const tablet_t tablet = {
            .pos = {
                .x = fmaf(dir.x, radius, CENTER),
                .y = fmaf(dir.y, radius, CENTER),
                .z = radius * (dir.z * state.per_pitch),
            },
            .basis = basis_mul(facing, basis_spun(leaning, spin_sin, spin_cos)),
            .light = ball_light(dir),
        };
        if (tablet_fits(&tablet)) {
            state.tablets[state.num_tablets++] = tablet;
            return;
        }
        if (layer_index > 0) {
            lean *= INNER_LEAN_DECAY;
            radius -= state.pitch * INNER_SINK;
        }
        else {
            lean *= OUTER_LEAN_DECAY;
            if (attempt >= OUTER_SINK_AFTER) {
                radius = fmaf(state.pitch, -OUTER_SINK, radius);
            }
        }
    }
}

static vec3_t repel(vec3_t force, vec3_t p, const layer_t* layer, int skip, float reach, float strength) {
    for (int i = 0; i < layer->num_dirs; i++) {
        if (i == skip) {
            continue;
        }
        const vec3_t away = sub(p, layer->dirs[i]);
        const float distance = sqrtf(dot(away, away)) + 1e-6f;
        if (distance < reach) {
            force = add_scaled(force, away, (reach - distance) / distance * strength);
        }
    }
    return force;
}

static void layer_scatter(layer_t* layer) {
    for (int i = 0; i < layer->num_dirs; i++) {
        const float z = 2.0f * rnd() - 1.0f;
        const float r = sqrtf(fmaf(-z, z, 1.0f));
        float s, c;
        sincos32(rnd_angle(), &s, &c);
        layer->dirs[i] = vec3(r * c, r * s, z);
    }
}

static void layer_spread(layer_t* layer, const layer_t* outer) {
    const float spacing = state.pitch * (1.0f / BALL_RADIUS);
    for (int step = 0; step < SPREAD_STEPS; step++) {
        const float rate = fmaf((float)-step, 1.0f / SPREAD_COOLDOWN, 1.0f) * SPREAD_RATE;
        for (int i = 0; i < layer->num_dirs; i++) {
            const vec3_t p = layer->dirs[i];
            vec3_t force = { 0 };
            if (outer) {
                force = repel(force, p, outer, -1, spacing * OUTER_LAYER_REACH, OUTER_LAYER_FORCE);
            }
            force = repel(force, p, layer, i, spacing * SAME_LAYER_REACH, 1.0f);
            const vec3_t moved = add_scaled(p, force, rate);
            layer->dirs[i] = scale(moved, inverse_sqrt(dot(moved, moved)));
        }
    }
}

static void ball_init(void) {
    const float root = sqrtf(SPHERE_PER_HEXAGON / NUM_OUTER_TABLETS);
    state.pitch = root * (BALL_RADIUS * PACKING);
    state.per_pitch = 1.0f / (BALL_RADIUS * PACKING) / root;
    for (int i = 0; i < LAYOUT_WARMUP; i++) {
        xorshift32();
    }
    probes_init();
    for (int i = 0; i < NUM_LAYERS; i++) {
        layer_t* layer = &state.layers[i];
        layer->radius = fmaf((float)-i, state.pitch * LAYER_DEPTH, BALL_RADIUS);
        const float shrink = layer->radius / BALL_RADIUS;
        layer->num_dirs = (int)(NUM_OUTER_TABLETS * shrink * shrink);
        layer_scatter(layer);
        layer_spread(layer, (i > 0) ? layer - 1 : NULL);
        for (int k = 0; k < layer->num_dirs; k++) {
            if (layer->dirs[k].z >= HIDDEN_BELOW) {
                tablet_place(i, layer->dirs[k]);
            }
        }
    }
}

static view_t tablet_view(const basis_t* b) {
    return (view_t){
        .right = { b->x.x, b->y.x, b->z.x },
        .down = { b->x.y, b->y.y, b->z.y },
        .toward = { b->x.z, b->y.z, b->z.z },
    };
}

static vec3_t push_in(vec3_t p, vec3_t toward, float z) {
    return vec3(p.x + toward.x * z, p.y + toward.y * z, fmaf(toward.z, z, p.z));
}

static bool march(vec3_t start, vec3_t toward, float* z) {
    *z = MARCH_START;
    for (int i = 0; i < MARCH_STEPS; i++) {
        const float distance = tablet_distance(add_scaled(start, toward, *z));
        if (distance < MARCH_EPSILON) {
            return true;
        }
        *z = fmaf(distance, -MARCH_SCALE, *z);
        if (*z < -MARCH_START) {
            return false;
        }
    }
    return false;
}

static float diffuse_light(const view_t* view, float x, float y, float z) {
    const float e = NORMAL_EPSILON;
    const vec3_t from_right = scale(view->right, x);
    const vec3_t from_down = scale(view->down, y);
    const vec3_t start = add(from_down, from_right);
    const float nx = tablet_distance(push_in(add_scaled(from_down, view->right, x + e), view->toward, z))
                   - tablet_distance(push_in(add_scaled(from_down, view->right, x - e), view->toward, z));
    const float ny = tablet_distance(push_in(add_scaled(from_right, view->down, y + e), view->toward, z))
                   - tablet_distance(push_in(add_scaled(from_right, view->down, y - e), view->toward, z));
    const float nz = tablet_distance(add_scaled(start, view->toward, z + e))
                   - tablet_distance(add_scaled(start, view->toward, z - e));
    const float unit = inverse_sqrt(fmaf(nx, nx, ny * ny) + fmaf(nz, nz, 1e-12f));
    const float facing = fmaf(ny * unit, LIGHT_Y, unit * fmaf(nx, LIGHT_X, nz * LIGHT_Z));
    const float wrapped = maxf((facing + LIGHT_WRAP) * (1.0f / (1.0f + LIGHT_WRAP)), 0.0f);
    return fmaf(wrapped, sqrtf(wrapped) * (1.0f - AMBIENT_LIGHT), AMBIENT_LIGHT);
}

static float score_light(vec3_t p) {
    if ((p.z <= 0.0f) || (fabsf(p.x) >= SCORE_DARK_WIDTH)) {
        return 1.0f;
    }
    const float depth = saturate((TABLET_HALF_HEIGHT - p.z) * (1.0f / SCORE_DARK_DEPTH));
    const float rim = saturate((SCORE_DARK_RADIUS - hypot32(p.x, p.y)) * (1.0f / SCORE_DARK_FADE));
    return fmaf(-rim, depth * SCORE_DARKNESS, 1.0f);
}

static float cavity_light(float x, float y, float z) {
    const float distance = sqrtf(fmaf(z, z, fmaf(x, x, y * y)));
    const float height = distance + (CAVITY_DEPTH - BALL_RADIUS / state.pitch);
    return smoothstep_between(CAVITY_LIGHT, 1.0f, saturate(height * (1.0f / (CAVITY_DEPTH + CAVITY_TOP))));
}

static float trace(const tablet_t** tablets, int num_tablets, float x, float y) {
    const float per_pitch = 1.0f / state.pitch;
    const float core_radius = fmaf(state.pitch, -CORE_DEPTH, BALL_RADIUS);
    const float cx = x - CENTER;
    const float cy = y - CENTER;
    const float core = fmaf(-cx, cx, -cy * cy) + core_radius * core_radius;
    float nearest = (core > 0.0f) ? sqrtf(core) * per_pitch : FAR_AWAY;
    float light = 0.0f;
    for (int i = 0; i < num_tablets; i++) {
        const tablet_t* t = tablets[i];
        const float tx = (x - t->pos.x) * per_pitch;
        const float ty = (y - t->pos.y) * per_pitch;
        if ((fmaf(tx, tx, ty * ty) > TABLET_BOUND_SQ) || (t->pos.z + TABLET_BOUND_Z < nearest)) {
            continue;
        }
        const view_t view = tablet_view(&t->basis);
        const vec3_t start = add(scale(view.down, ty), scale(view.right, tx));
        float z;
        if (!march(start, view.toward, &z) || (t->pos.z + z < nearest)) {
            continue;
        }
        nearest = t->pos.z + z;
        const float surface = diffuse_light(&view, tx, ty, z) * t->light;
        const float score = score_light(push_in(start, view.toward, z));
        const float cavity = cavity_light(cx * per_pitch, cy * per_pitch, nearest);
        light = surface * (score * cavity);
    }
    return light;
}

static float to_scene(int pixel, int subpixel) {
    return fmaf((float)subpixel + 0.5f, 1.0f / SUBPIXELS, (float)pixel) * (1.0f / IMAGE_SIZE);
}

static void render_row(int y) {
    const float reach = state.pitch * TABLET_BOUND_Z;
    const tablet_t* visible[MAX_TABLETS];
    int num_visible = 0;
    for (int i = 0; i < state.num_tablets; i++) {
        const tablet_t* t = &state.tablets[i];
        if ((t->pos.y > to_scene(y, 0) - reach) && (t->pos.y < to_scene(y, SUBPIXELS - 1) + reach)) {
            visible[num_visible++] = t;
        }
    }
    for (int x = 0; x < IMAGE_SIZE; x++) {
        float sum = 0.0f;
        for (int i = 0; i < SUBPIXELS * SUBPIXELS; i++) {
            sum += trace(visible, num_visible, to_scene(x, i % SUBPIXELS), to_scene(y, i / SUBPIXELS));
        }
        state.pixels[y * IMAGE_SIZE + x] = sum * (1.0f / (SUBPIXELS * SUBPIXELS));
    }
}

static void render(void) {
    #pragma omp parallel for schedule(dynamic, 16)
    for (int y = 0; y < IMAGE_SIZE; y++) {
        render_row(y);
    }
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
    const u128_t s = state.grain_rnd.state;
    const u128_t inc = state.grain_rnd.increment;
    u128_t next = mul64(s.lo, multiplier.lo);
    next.hi += s.hi * multiplier.lo + s.lo * multiplier.hi + inc.hi;
    next.lo += inc.lo;
    next.hi += next.lo < inc.lo;
    state.grain_rnd.state = next;
    const uint64_t bits = next.hi ^ next.lo;
    const int rotation = (int)(next.hi >> 58);
    return (bits >> rotation) | (bits << ((64 - rotation) & 63));
}

static uint32_t pcg32(void) {
    if (state.grain_rnd.has_spare) {
        state.grain_rnd.has_spare = false;
        return state.grain_rnd.spare;
    }
    const uint64_t bits = pcg64();
    state.grain_rnd.spare = (uint32_t)(bits >> 32);
    state.grain_rnd.has_spare = true;
    return (uint32_t)bits;
}

static float grain_uniform(void) {
    return (float)(pcg32() >> 8) / 16777216.0f;
}

static double bell(double x) {
    return exp64(-0.5 * x * x);
}

static void ziggurat_init(void) {
    const int last = ZIGGURAT_LAYERS - 1;
    double edges[ZIGGURAT_LAYERS];
    edges[last] = ZIGGURAT_EDGE;
    for (int i = last - 1; i > 0; i--) {
        edges[i] = sqrt(-2.0 * log64(ZIGGURAT_AREA / edges[i + 1] + bell(edges[i + 1])));
    }
    edges[0] = ZIGGURAT_AREA / bell(ZIGGURAT_EDGE);
    for (int i = 0; i < ZIGGURAT_LAYERS; i++) {
        const double inner = (i == 0) ? ZIGGURAT_EDGE : (i == 1) ? 0.0 : edges[i - 1];
        state.grain_rnd.ziggurat[i] = (ziggurat_t){
            .scale = (float)(edges[i] / ZIGGURAT_ONE),
            .density = (i == 0) ? 1.0f : (float)bell(edges[i]),
            .inside = (uint32_t)(inner / edges[i] * ZIGGURAT_ONE + 0.5),
        };
    }
}

static float grain_tail(void) {
    while (true) {
        const float x = -(float)(1.0 / ZIGGURAT_EDGE) * (float)log64(1.0 - grain_uniform());
        const float y = -(float)log64(1.0 - grain_uniform());
        if (2.0f * y > x * x) {
            return (float)ZIGGURAT_EDGE + x;
        }
    }
}

static float grain_normal(void) {
    while (true) {
        const uint32_t bits = pcg32();
        const uint32_t mantissa = bits >> 9;
        const float sign = (bits & 0x100) ? -1.0f : 1.0f;
        const int i = (int)(bits & 0xFF);
        const ziggurat_t* z = &state.grain_rnd.ziggurat[i];
        const float x = (float)mantissa * z->scale;
        if (mantissa < z->inside) {
            return sign * x;
        }
        if (i == 0) {
            return (mantissa & 0x100) ? -grain_tail() : grain_tail();
        }
        if ((z[-1].density - z->density) * grain_uniform() + z->density < bell(x)) {
            return sign * x;
        }
    }
}

static int mirror(int i) {
    if (i < 0) {
        return -i;
    }
    return (i < IMAGE_SIZE) ? i : 2 * IMAGE_SIZE - 2 - i;
}

static void blur(float* pixels, double sigma) {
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
    for (int y = 0; y < IMAGE_SIZE; y++) {
        const float* src = &pixels[y * IMAGE_SIZE];
        for (int x = 0; x < IMAGE_SIZE; x++) {
            float value = src[mirror(x - radius)] * weights[0];
            for (int i = 1; i < diameter; i++) {
                value = fmaf(src[mirror(x - radius + i)], weights[i], value);
            }
            state.scratch[y * IMAGE_SIZE + x] = value;
        }
    }
    #pragma omp parallel for
    for (int y = 0; y < IMAGE_SIZE; y++) {
        for (int x = 0; x < IMAGE_SIZE; x++) {
            float value = state.scratch[y * IMAGE_SIZE + x] * weights[radius];
            for (int i = 1; i <= radius; i++) {
                const float above = state.scratch[mirror(y - i) * IMAGE_SIZE + x];
                const float below = state.scratch[mirror(y + i) * IMAGE_SIZE + x];
                value = fmaf(below + above, weights[radius + i], value);
            }
            pixels[y * IMAGE_SIZE + x] = value;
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

static void develop(void) {
    const double white = 1.0 - exp64(-WHITE_POINT);
    for (int i = 0; i < NUM_PIXELS; i++) {
        state.pixels[i] = (float)((1.0f - exp32(-EXPOSURE * state.pixels[i])) / white);
        state.grain[i] = grain_normal();
    }
    blur(state.pixels, SOFTNESS);
    blur(state.grain, GRAIN_SIZE);
    const float unit = deviation(state.grain, NUM_PIXELS);
    for (int i = 0; i < NUM_PIXELS; i++) {
        const float tone = state.pixels[i] + BLACK_LEVEL;
        const float grain = state.grain[i] / unit * (GRAIN_BASE + GRAIN_GAIN * sqrtf(saturate(tone)));
        state.bytes[i] = (uint8_t)(saturate(tone + grain + BLACK_LEVEL) * 255.0f + 0.5f);
    }
}

int main(int argc, char* argv[]) {
    if (argc != 2) {
        fprintf(stderr, "usage: %s <output.png>\n", argv[0]);
        return EXIT_FAILURE;
    }
    ziggurat_init();
    ball_init();
    render();
    develop();
    if (!stbi_write_png(argv[1], IMAGE_SIZE, IMAGE_SIZE, 1, state.bytes, IMAGE_SIZE)) {
        fprintf(stderr, "cannot write %s\n", argv[1]);
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}

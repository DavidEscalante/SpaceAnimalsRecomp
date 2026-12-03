// macOS: the Arwing drawn live as lines on the loading screen. The method is that of "Cel Lines", a small renderer
// written for this port: normals and depth go to a buffer at 2x size, then each point is compared with a disc of
// neighbours as wide as the line (silhouette, bends, one part passing in front of another). The view is an
// orthographic camera and one slow barrel roll.
// Metal is reached through the Objective-C runtime, like the rest of the loading screen (present.cpp), so the build
// needs no Objective-C compiler and no framework to link.
#ifdef __APPLE__
#include "loading_live.h"

#include <dlfcn.h>
#include <pthread.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <thread>
#include <tuple>
#include <vector>

namespace hos {
namespace {

// the look and the camera (the settings of the Cel Lines render this port's author chose)
constexpr double kLoopSeconds = 60.0;              // one full roll
constexpr int kDirection = 1;                      // 1 or -1
constexpr float kLineWidth = 0.5f, kOutline = 1.0f;   // pixels in a 1080-line picture
constexpr float kAngleMin = 0.f, kAngleMax = 90.f;    // bends: nothing below, full strength above (degrees)
constexpr float kSmoothing = 35.f;                    // bends softer than this are shaded as one surface
constexpr float kOverlapGap = 0.02f;                   // in % of the model size
constexpr float kLineLinear = 1.f, kOutlineLinear = 0.6308f;   // white and #d0d0d0, in linear light
constexpr float kView[4] = {0.31609f, -0.07041f, -0.30338f, 0.89160f};   // camera turn (quaternion)
constexpr float kPan[2] = {-1.7015f, 1.348f}, kHeight = 19.615f;   // model units
constexpr int kSuper = 2, kMaxSide = 1600;
// Smoothing: sub-pixel positions averaged in each picture, as many as fit in kBudget seconds of the graphics card.
constexpr int kMaxSamples = 8;
constexpr double kBudget = 0.011;

const char* kShaders = R"MSL(
#include <metal_stdlib>
using namespace metal;
struct Vertex { packed_float3 p, n, f; };
struct Frame { float3x3 R; float4 pan_half;  /* pan x y, half height, depth radius */ float4 jitter; /* x y, step */ };
struct V { float4 pos [[position]]; float3 n; float z; float3 f [[flat]]; };
vertex V mesh_v(uint i [[vertex_id]], const device Vertex* v [[buffer(0)]], constant Frame& u [[buffer(1)]]) {
    float3 P = u.R * float3(v[i].p) + float3(u.pan_half.xy, 0);
    V o;
    o.pos = float4(P.xy / u.pan_half.z + u.jitter.xy, 0.5 - 0.5 * P.z / u.pan_half.w, 1);
    o.n = u.R * float3(v[i].n);
    o.f = u.R * float3(v[i].f);
    o.z = P.z;
    return o;
}
struct G { float4 a [[color(0)]]; float4 b [[color(1)]]; };
fragment G mesh_f(V in [[stage_in]], constant Frame& u [[buffer(1)]]) {
    float3 F = normalize(in.f), N = normalize(in.n);
    if (F.z < 0) { F = -F; N = -N; }
    G o;
    o.a = float4(N, 1);
    // depth, and the slope of its own polygon per pixel (rows go down)
    float2 s = F.xy / max(F.z, 1e-4) * u.jitter.z;
    o.b = float4(in.z, -s.x, s.y, 0);
    return o;
}
struct Edge { float rIn, rOut, phase, thr; float2 dith, ang; float lineL, outlineL, weight; };
vertex float4 quad_v(uint i [[vertex_id]]) { return float4(i == 1 ? 3 : -1, i == 2 ? 3 : -1, 0, 1); }
fragment float4 edge_f(float4 at [[position]], texture2d<float, access::read> A [[texture(0)]],
                       texture2d<float, access::read> B [[texture(1)]], constant Edge& u [[buffer(0)]]) {
    const int ss = 2;
    const float TAU = 6.2831853;
    int2 base = int2(at.xy) * ss, last = int2(A.get_width(), A.get_height()) - 1;
    float2 acc = float2(0);   // line, outline
    for (int j = 0; j < ss * ss; j++) {
        int2 p = base + int2(j % ss, j / ss);
        float4 a = A.read(uint2(p)), b = B.read(uint2(p));
        bool inside = a.w > .5;
        float L = 0, O = 0;
        // one ring of six neighbours: the lines are thin, and more smoothing passes are worth more than more neighbours
        for (int k = 0; k < 6; k++) {
            float t = (float(k) + u.phase + float(j) * .25) * TAU / 6.;
            int2 q = clamp(p + int2(floor(float2(cos(t), sin(t)) * u.rOut + u.dith)), int2(0), last);
            if ((A.read(uint2(q)).w > .5) != inside) { O = 1; break; }
        }
        if (inside && O < 1) {
            for (int k = 0; k < 6; k++) {
                float t = (float(k) + u.phase + float(j) * .25) * TAU / 6.;
                int2 d = int2(floor(float2(cos(t), sin(t)) * u.rIn + u.dith));
                int2 q = clamp(p + d, int2(0), last);
                float4 c = A.read(uint2(q));
                if (c.w < .5) continue;
                float e = 57.29578 * 2. * asin(min(1., .5 * length(a.xyz - c.xyz)));
                L = max(L, clamp((e - u.ang.x) / (u.ang.y - u.ang.x), 0., 1.));
                float4 other = B.read(uint2(q));
                float gap = min(abs(b.x + dot(b.yz, float2(d)) - other.x), abs(other.x - dot(other.yz, float2(d)) - b.x));
                L = max(L, smoothstep(u.thr, u.thr * 2., gap));
            }
        }
        acc += float2(pow(L, 2.2), O);
    }
    acc /= float(ss * ss);
    float c = acc.x * u.lineL + acc.y * u.outlineL;
    return float4(float3(c * u.weight), 1);
}
)MSL";

struct FrameU { float R[12]; float pan_half[4]; float jitter[4]; };
struct EdgeU { float rIn, rOut, phase, thr, dith[2], ang[2], lineL, outlineL, weight, pad; };

// ---- Objective-C ----
using Id = void*;
Id (*g_msg)(Id, Id) = nullptr;
Id (*g_sel)(const char*) = nullptr;
Id (*g_cls)(const char*) = nullptr;
template <class R = Id, class... A> R send(Id obj, const char* name, A... args) {
    return ((R (*)(Id, Id, A...))g_msg)(obj, g_sel(name), args...);
}
struct Pool {   // autorelease pool, one per frame
    Id p = send(g_cls("NSAutoreleasePool"), "new");
    ~Pool() { send<void>(p, "drain"); }
};
double send_double(Id obj, const char* name) { return ((double (*)(Id, Id))g_msg)(obj, g_sel(name)); }
Id text(const char* s) { return send(g_cls("NSString"), "stringWithUTF8String:", s); }

enum : unsigned long { kRGBA16Float = 115, kRGBA32Float = 125, kBGRA8sRGB = 81, kDepth32 = 252 };

float halton(int i, int b) {
    float f = 1, r = 0;
    while (i) f /= b, r += f * (i % b), i /= b;
    return r;
}

struct Vec { float x, y, z; };
Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

// camera turn (view quaternion times a roll about the nose-tail axis) as a column-major 3x3 in Metal's 16-byte columns
void rotation(double t, float R[12]) {
    const double half = 3.14159265358979323846 * t * kDirection;
    const float b[4] = {(float)std::sin(half), 0, 0, (float)std::cos(half)};
    const float* a = kView;
    float q[4] = {a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1], a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0],
                  a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3], a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2]};
    const float n = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    const float x = q[0] / n, y = q[1] / n, z = q[2] / n, w = q[3] / n;
    const float m[12] = {1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w), 0,
                         2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w), 0,
                         2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y), 0};
    std::memcpy(R, m, sizeof m);
}

// The saved shape → three vertices per triangle: position, smoothed normal, polygon normal.
bool read_mesh(const std::string& path, std::vector<float>& out, float& radius, float& size) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    char magic[4];
    uint32_t nv = 0, nt = 0;
    std::vector<Vec> V;
    std::vector<uint32_t> T;
    bool ok = std::fread(magic, 1, 4, f) == 4 && !std::memcmp(magic, "ARW1", 4) && std::fread(&nv, 4, 1, f) == 1 &&
              std::fread(&nt, 4, 1, f) == 1 && nv && nt && nv < 2000000 && nt < 2000000;
    if (ok) {
        V.resize(nv), T.resize((size_t)nt * 3);
        ok = std::fread(V.data(), sizeof(Vec), nv, f) == nv && std::fread(T.data(), 4, T.size(), f) == T.size();
    }
    std::fclose(f);
    if (!ok) return false;
    for (uint32_t i : T)
        if (i >= nv) return false;
    Vec lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
    radius = 0;
    for (const Vec& v : V) {
        lo = {std::min(lo.x, v.x), std::min(lo.y, v.y), std::min(lo.z, v.z)};
        hi = {std::max(hi.x, v.x), std::max(hi.y, v.y), std::max(hi.z, v.z)};
        radius = std::max({radius, std::fabs(v.x), std::fabs(v.y), std::fabs(v.z)});
    }
    radius *= 1.75f;
    size = std::sqrt(dot(hi - lo, hi - lo));
    // welded by position: the meshes split vertices at texture seams, which would show up as false edges
    std::map<std::tuple<long, long, long>, uint32_t> seen;
    std::vector<uint32_t> weld(nv);
    const float g = size * 5e-5f;
    for (uint32_t i = 0; i < nv; i++)
        weld[i] = seen.emplace(std::make_tuple(std::lround(V[i].x / g), std::lround(V[i].y / g), std::lround(V[i].z / g)),
                               (uint32_t)seen.size()).first->second;
    std::vector<Vec> FN(nt);
    std::vector<float> area(nt, 0);
    std::vector<std::vector<uint32_t>> at(seen.size());
    std::vector<uint32_t> keep;
    for (uint32_t t = 0; t < nt; t++) {
        const Vec a = V[T[3 * t]], e1 = V[T[3 * t + 1]] - a, e2 = V[T[3 * t + 2]] - a;
        const Vec c{e1.y * e2.z - e1.z * e2.y, e1.z * e2.x - e1.x * e2.z, e1.x * e2.y - e1.y * e2.x};
        const float L = std::sqrt(dot(c, c));
        if (L < size * size * 1e-12f) continue;
        FN[t] = {c.x / L, c.y / L, c.z / L};
        area[t] = L / 2;
        keep.push_back(t);
        for (int k = 0; k < 3; k++) at[weld[T[3 * t + k]]].push_back(t);
    }
    // needle-thin triangles have unreliable normals and would sparkle: they borrow the one of their biggest neighbour
    const std::vector<Vec> src = FN;
    for (uint32_t t : keep) {
        float longest = 0;
        for (int k = 0; k < 3; k++) {
            const Vec e = V[T[3 * t + k]] - V[T[3 * t + (k + 1) % 3]];
            longest = std::max(longest, std::sqrt(dot(e, e)));
        }
        if (2 * area[t] / longest > size * 2e-4f) continue;
        float best = area[t];
        uint32_t from = t;
        const uint32_t W[3] = {weld[T[3 * t]], weld[T[3 * t + 1]], weld[T[3 * t + 2]]};
        for (uint32_t q : W)
            for (uint32_t o : at[q]) {
                if (area[o] <= best || dot(src[t], src[o]) <= .3f) continue;
                int shared = 0;
                for (int k = 0; k < 3; k++)
                    for (int j = 0; j < 3; j++)
                        if (W[k] == weld[T[3 * o + j]]) { shared++; break; }
                if (shared > 1) best = area[o], from = o;
            }
        FN[t] = src[from];
    }
    const float limit = std::cos(kSmoothing * 3.14159265f / 180);
    out.reserve(keep.size() * 27);
    for (uint32_t t : keep)
        for (int k = 0; k < 3; k++) {
            const uint32_t i = T[3 * t + k];
            Vec n{0, 0, 0};
            for (uint32_t o : at[weld[i]])
                if (o == t || dot(FN[o], FN[t]) >= limit) n = {n.x + FN[o].x * area[o], n.y + FN[o].y * area[o], n.z + FN[o].z * area[o]};
            const float L = std::max(std::sqrt(dot(n, n)), 1e-20f);
            for (float x : {V[i].x, V[i].y, V[i].z, n.x / L, n.y / L, n.z / L, FN[t].x, FN[t].y, FN[t].z}) out.push_back(x);
        }
    return !out.empty();
}

}  // namespace

struct LiveArwing {
    Id device = nullptr, queue = nullptr, vertices = nullptr, mesh_pipe = nullptr, edge_pipe = nullptr, depth_state = nullptr;
    Id layer = nullptr, tex_a = nullptr, tex_b = nullptr, tex_z = nullptr;
    unsigned long count = 0;
    float radius = 1, size = 1;
    int side = 0;                       // side of the buffers (drawing thread, or the caller of a still)
    std::atomic<int> wanted{0};         // side of the layer, in pixels
    std::atomic<bool> stop{false};
    std::thread thread;
};

namespace {

Id texture(Id device, unsigned long format, int w, int h, unsigned long usage, unsigned long storage) {
    Id d = send(g_cls("MTLTextureDescriptor"), "texture2DDescriptorWithPixelFormat:width:height:mipmapped:", format,
                (unsigned long)w, (unsigned long)h, (signed char)0);
    send<void>(d, "setUsage:", usage);
    send<void>(d, "setStorageMode:", storage);
    return send(device, "newTextureWithDescriptor:", d);
}

void release(Id& o) {
    if (o) send<void>(o, "release");
    o = nullptr;
}

bool buffers(LiveArwing* a, int side) {
    if (side == a->side && a->tex_a) return true;
    release(a->tex_a), release(a->tex_b), release(a->tex_z);
    const int w = side * kSuper;
    a->tex_a = texture(a->device, kRGBA16Float, w, w, 1 | 4, 2);   // read + render target, private
    a->tex_b = texture(a->device, kRGBA32Float, w, w, 1 | 4, 2);
    a->tex_z = texture(a->device, kDepth32, w, w, 4, 2);
    a->side = side;
    return a->tex_a && a->tex_b && a->tex_z;
}

Id pass_descriptor(Id colour0, Id colour1, Id depth, unsigned long load0) {
    Id d = send(g_cls("MTLRenderPassDescriptor"), "renderPassDescriptor");
    Id all = send(d, "colorAttachments");
    int i = 0;
    for (Id t : {colour0, colour1}) {
        if (!t) break;
        Id c = send(all, "objectAtIndexedSubscript:", (unsigned long)i);
        send<void>(c, "setTexture:", t);
        send<void>(c, "setLoadAction:", i == 0 ? load0 : 2ul);   // 1 keep, 2 clear (to transparent black by default)
        send<void>(c, "setStoreAction:", 1ul);
        struct Clear { double r, g, b, a; };
        send<void>(c, "setClearColor:", Clear{0, 0, 0, 0});
        i++;
    }
    if (depth) {
        Id z = send(d, "depthAttachment");
        send<void>(z, "setTexture:", depth);
        send<void>(z, "setLoadAction:", 2ul);
        send<void>(z, "setStoreAction:", 0ul);
        send<void>(z, "setClearDepth:", 1.0);
    }
    return d;
}

// one picture at loop position t into `target` (side x side); `samples` sub-pixel positions are averaged
void draw(LiveArwing* a, Id commands, Id target, int side, double t, int samples) {
    FrameU f{};
    rotation(t, f.R);
    const float half = kHeight / 2, px = side / 1080.f;
    f.pan_half[0] = kPan[0], f.pan_half[1] = kPan[1], f.pan_half[2] = half, f.pan_half[3] = a->radius;
    for (int n = 0; n < samples; n++) {
        const int w = side * kSuper;
        f.jitter[0] = samples > 1 ? (halton(n + 1, 2) - .5f) * 2 / w : 0;
        f.jitter[1] = samples > 1 ? (halton(n + 1, 3) - .5f) * 2 / w : 0;
        f.jitter[2] = kHeight / w;
        Id e = send(commands, "renderCommandEncoderWithDescriptor:", pass_descriptor(a->tex_a, a->tex_b, a->tex_z, 2ul));
        send<void>(e, "setRenderPipelineState:", a->mesh_pipe);
        send<void>(e, "setDepthStencilState:", a->depth_state);
        send<void>(e, "setVertexBuffer:offset:atIndex:", a->vertices, 0ul, 0ul);
        send<void>(e, "setVertexBytes:length:atIndex:", (const void*)&f, (unsigned long)sizeof f, 1ul);
        send<void>(e, "setFragmentBytes:length:atIndex:", (const void*)&f, (unsigned long)sizeof f, 1ul);
        send<void>(e, "drawPrimitives:vertexStart:vertexCount:", 3ul, 0ul, a->count);
        send<void>(e, "endEncoding");

        EdgeU u{};
        u.rIn = std::max(kLineWidth * px / 2, .35f) * kSuper;
        u.rOut = kOutline * px / 2 * kSuper;
        u.phase = halton(n + 1, 5);
        u.thr = kOverlapGap / 100 * a->size;
        u.dith[0] = halton(n + 1, 7), u.dith[1] = halton(n + 1, 11);
        u.ang[0] = kAngleMin, u.ang[1] = std::max(kAngleMax, kAngleMin + .5f);
        u.lineL = kLineLinear, u.outlineL = kOutlineLinear, u.weight = 1.f / samples;
        e = send(commands, "renderCommandEncoderWithDescriptor:",
                 pass_descriptor(target, nullptr, nullptr, n == 0 ? 2ul : 1ul));
        send<void>(e, "setRenderPipelineState:", a->edge_pipe);
        send<void>(e, "setFragmentTexture:atIndex:", a->tex_a, 0ul);
        send<void>(e, "setFragmentTexture:atIndex:", a->tex_b, 1ul);
        send<void>(e, "setFragmentBytes:length:atIndex:", (const void*)&u, (unsigned long)sizeof u, 0ul);
        send<void>(e, "drawPrimitives:vertexStart:vertexCount:", 3ul, 0ul, 3ul);
        send<void>(e, "endEncoding");
    }
}

Id pipeline(Id device, Id library, const char* vs, const char* fs, std::initializer_list<unsigned long> colours,
            unsigned long depth, bool add) {
    Id d = send(send(g_cls("MTLRenderPipelineDescriptor"), "alloc"), "init");
    Id v = send(library, "newFunctionWithName:", text(vs)), f = send(library, "newFunctionWithName:", text(fs));
    send<void>(d, "setVertexFunction:", v);
    send<void>(d, "setFragmentFunction:", f);
    Id all = send(d, "colorAttachments");
    unsigned long i = 0;
    for (unsigned long format : colours) {
        Id c = send(all, "objectAtIndexedSubscript:", i++);
        send<void>(c, "setPixelFormat:", format);
        if (add) {   // passes of one picture are added together
            send<void>(c, "setBlendingEnabled:", (signed char)1);
            send<void>(c, "setSourceRGBBlendFactor:", 1ul);
            send<void>(c, "setDestinationRGBBlendFactor:", 1ul);
        }
    }
    if (depth) send<void>(d, "setDepthAttachmentPixelFormat:", depth);
    Id error = nullptr;
    Id state = send(device, "newRenderPipelineStateWithDescriptor:error:", d, &error);
    if (v) send<void>(v, "release");
    if (f) send<void>(f, "release");
    send<void>(d, "release");
    return state;
}

}  // namespace

LiveArwing* live_arwing_create(const std::string& mesh_path) {
    if (access(mesh_path.c_str(), R_OK) != 0) return nullptr;
    g_msg = (Id (*)(Id, Id))dlsym(RTLD_DEFAULT, "objc_msgSend");
    g_sel = (Id (*)(const char*))dlsym(RTLD_DEFAULT, "sel_registerName");
    g_cls = (Id (*)(const char*))dlsym(RTLD_DEFAULT, "objc_getClass");
    void* metal = dlopen("/System/Library/Frameworks/Metal.framework/Metal", RTLD_NOW);
    dlopen("/System/Library/Frameworks/QuartzCore.framework/QuartzCore", RTLD_NOW);
    auto make = metal ? (Id (*)())dlsym(metal, "MTLCreateSystemDefaultDevice") : nullptr;
    if (!g_msg || !g_sel || !g_cls || !make) return nullptr;
    std::vector<float> vertices;
    float radius = 0, size = 0;
    if (!read_mesh(mesh_path, vertices, radius, size)) return nullptr;
    Pool pool;
    LiveArwing* a = new LiveArwing;
    a->radius = radius, a->size = size, a->count = vertices.size() / 9;
    a->device = make();
    if (a->device) {
        a->queue = send(a->device, "newCommandQueue");
        a->vertices = send(a->device, "newBufferWithBytes:length:options:", (const void*)vertices.data(),
                           (unsigned long)(vertices.size() * sizeof(float)), 0ul);
        Id error = nullptr;
        Id library = send(a->device, "newLibraryWithSource:options:error:", text(kShaders), (Id) nullptr, &error);
        if (library) {
            a->mesh_pipe = pipeline(a->device, library, "mesh_v", "mesh_f", {kRGBA16Float, kRGBA32Float}, kDepth32, false);
            a->edge_pipe = pipeline(a->device, library, "quad_v", "edge_f", {kBGRA8sRGB}, 0, true);
            send<void>(library, "release");
        } else if (error) {
            std::fprintf(stderr, "loading screen: %s\n",
                         send<const char*>(send(error, "localizedDescription"), "UTF8String"));
        }
        Id d = send(send(g_cls("MTLDepthStencilDescriptor"), "alloc"), "init");
        send<void>(d, "setDepthCompareFunction:", 1ul);   // less
        send<void>(d, "setDepthWriteEnabled:", (signed char)1);
        a->depth_state = send(a->device, "newDepthStencilStateWithDescriptor:", d);
        send<void>(d, "release");
    }
    if (!a->queue || !a->vertices || !a->mesh_pipe || !a->edge_pipe || !a->depth_state) {
        live_arwing_destroy(a);
        return nullptr;
    }
    return a;
}

void* live_arwing_layer(LiveArwing* a) {
    if (!a->layer) {
        Id l = send(g_cls("CAMetalLayer"), "layer");
        if (!l) return nullptr;
        a->layer = send(l, "retain");
        send<void>(l, "setDevice:", a->device);
        send<void>(l, "setPixelFormat:", (unsigned long)kBGRA8sRGB);
        send<void>(l, "setOpaque:", (signed char)1);
        send<void>(l, "setAllowsNextDrawableTimeout:", (signed char)1);
    }
    return a->layer;
}

void live_arwing_size(LiveArwing* a, int pixels) {
    const int side = std::max(64, std::min(pixels, kMaxSide));
    if (a->layer) {
        struct Size { double w, h; };
        send<void>(a->layer, "setDrawableSize:", Size{(double)side, (double)side});
    }
    a->wanted = side;
}

void live_arwing_start(LiveArwing* a) {
    if (a->thread.joinable() || !a->layer) return;
    a->stop = false;
    a->thread = std::thread([a] {
        pthread_setname_np("loading arwing");
        const auto start = std::chrono::steady_clock::now();
        auto next = start;
        int samples = 2, pictures = 0;
        while (!a->stop) {
            {
                Pool pool;
                const int side = a->wanted;
                Id drawable = side > 0 && buffers(a, side) ? send(a->layer, "nextDrawable") : nullptr;
                if (drawable) {
                    Id target = send(drawable, "texture");
                    // the layer may have been resized between the two: the next picture will fit
                    if ((int)send<unsigned long>(target, "width") == side) {
                        const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
                        Id commands = send(a->queue, "commandBuffer");
                        draw(a, commands, target, side, std::fmod(s / kLoopSeconds, 1.0), samples);
                        send<void>(commands, "presentDrawable:", drawable);
                        send<void>(commands, "commit");
                        send<void>(commands, "waitUntilCompleted");
                        const double each = (send_double(commands, "GPUEndTime") - send_double(commands, "GPUStartTime")) / samples;
                        if (each > 0) samples = std::max(1, std::min(kMaxSamples, (int)(kBudget / each)));
                        if (std::getenv("RECOMP_LOADING_TIME") && ++pictures % 60 == 0)
                            std::fprintf(stderr, "loading screen: %d pictures, %d samples, %.1f ms each\n", pictures, samples,
                                         each * 1000);
                    }
                }
            }
            next = std::max(next + std::chrono::microseconds(16667), std::chrono::steady_clock::now());
            std::this_thread::sleep_until(next);   // 60 pictures a second at most
        }
    });
}

void live_arwing_destroy(LiveArwing* a) {
    if (!a) return;
    a->stop = true;
    if (a->thread.joinable()) a->thread.join();
    release(a->tex_a), release(a->tex_b), release(a->tex_z), release(a->layer), release(a->depth_state);
    release(a->edge_pipe), release(a->mesh_pipe), release(a->vertices), release(a->queue), release(a->device);
    delete a;
}

bool live_arwing_still(LiveArwing* a, double t, int side, void* bgra) {
    Pool pool;
    Id target = texture(a->device, kBGRA8sRGB, side, side, 4, 1);   // managed: read back by the processor
    if (!target || !buffers(a, side)) return false;
    int samples = 1;
    if (const char* e = std::getenv("RECOMP_LOADING_SAMPLES")) samples = std::max(1, std::atoi(e));
    Id commands = send(a->queue, "commandBuffer");
    draw(a, commands, target, side, t, samples);
    Id blit = send(commands, "blitCommandEncoder");
    send<void>(blit, "synchronizeResource:", target);
    send<void>(blit, "endEncoding");
    send<void>(commands, "commit");
    send<void>(commands, "waitUntilCompleted");
    struct Region { unsigned long x, y, z, w, h, d; };
    send<void>(target, "getBytes:bytesPerRow:fromRegion:mipmapLevel:", bgra, (unsigned long)side * 4,
               Region{0, 0, 0, (unsigned long)side, (unsigned long)side, 1}, 0ul);
    release(target);
    return true;
}

}  // namespace hos
#endif

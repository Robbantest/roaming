#pragma once
#include "core.hpp"

namespace ra {

static constexpr float PI = 3.14159265358979323846f;
static constexpr float TWO_PI = 6.28318530717958647692f;
static constexpr float HALF_PI = 1.57079632679489661923f;
static constexpr float INV_PI = 0.31830988618379067154f;
static constexpr float DEG2RAD = 0.01745329251994329577f;

inline float m_fabsf(float x) { return __builtin_fabsf(x); }
inline float m_sqrtf(float x) { return x <= 0.0f ? 0.0f : __builtin_sqrtf(x); }
inline float m_floorf(float x) { return __builtin_floorf(x); }
inline float m_fract(float x) { return x - m_floorf(x); }
inline float m_ceilf(float x) { return __builtin_ceilf(x); }

inline float m_minf(float a, float b) { return a < b ? a : b; }
inline float m_maxf(float a, float b) { return a > b ? a : b; }
inline float m_clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline int m_mini(int a, int b) { return a < b ? a : b; }
inline int m_maxi(int a, int b) { return a > b ? a : b; }
inline int m_clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float m_lerp(float a, float b, float t) { return a + (b - a) * t; }
inline float m_smoothstep(float e0, float e1, float x) {
    float t = m_clampf((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

inline float m_fmodf(float x, float y) {
    if (y == 0.0f) return 0.0f;
    float q = x / y;
    float t = (q >= 0.0f) ? m_floorf(q) : m_ceilf(q);
    return x - t * y;
}

inline float m_wrapAngle(float a) {
    a = m_fmodf(a + PI, TWO_PI);
    if (a < 0.0f) a += TWO_PI;
    return a - PI;
}

inline float m_lerpAngle(float a, float b, float t) {
    float diff = m_wrapAngle(b - a);
    return a + diff * t;
}

// High-precision range-reduced sin/cos using degree-11 minimax polynomial on [-pi/2, pi/2]
inline void m_sincosf(float x, float& outS, float& outC) {
    // Reduce to [-pi, pi] using double precision for clean large-angle accuracy
    double xd = static_cast<double>(x);
    constexpr double inv2pi = 0.15915494309189533576888;
    constexpr double p2 = 6.28318530717958647692528;
    double k = __builtin_floor(xd * inv2pi + 0.5);
    double r = xd - k * p2;

    // Map sin(r) onto [-pi/2, pi/2]
    double sr = r;
    if (sr > 1.57079632679489661923) sr = 3.14159265358979323846 - sr;
    else if (sr < -1.57079632679489661923) sr = -3.14159265358979323846 - sr;

    double s2 = sr * sr;
    double s = sr * (1.0 + s2 * (-1.66666666666666324348e-1 +
                s2 * (8.33333333332248946124e-3 +
                s2 * (-1.98412698298579493134e-4 +
                s2 * (2.75573137070700676789e-6 +
                s2 * -2.50507602534068634195e-8)))));

    // Map cos(r) = sin(r + pi/2)
    double cr = r + 1.57079632679489661923;
    if (cr > 3.14159265358979323846) cr -= p2;
    if (cr > 1.57079632679489661923) cr = 3.14159265358979323846 - cr;
    else if (cr < -1.57079632679489661923) cr = -3.14159265358979323846 - cr;

    double c2 = cr * cr;
    double c = cr * (1.0 + c2 * (-1.66666666666666324348e-1 +
                c2 * (8.33333333332248946124e-3 +
                c2 * (-1.98412698298579493134e-4 +
                c2 * (2.75573137070700676789e-6 +
                c2 * -2.50507602534068634195e-8)))));

    outS = static_cast<float>(s);
    outC = static_cast<float>(c);
}

inline float m_sinf(float x) { float s, c; m_sincosf(x, s, c); return s; }
inline float m_cosf(float x) { float s, c; m_sincosf(x, s, c); return c; }
inline float m_tanf(float x) { float s, c; m_sincosf(x, s, c); return s / (m_fabsf(c) < 1e-6f ? 1e-6f : c); }

inline float m_atanf(float z) {
    // High-accuracy atan approximation on all R (< 1e-6 error)
    bool neg = z < 0.0f;
    float x = neg ? -z : z;
    bool inv = x > 1.0f;
    if (inv) x = 1.0f / x;
    bool split = x > 0.4142135623730950488f; // tan(pi/8)
    if (split) x = (x - 1.0f) / (x + 1.0f);
    double d = static_cast<double>(x);
    double d2 = d * d;
    double a = d * (1.0 + d2 * (-0.3333333333 + d2 * (0.2 - d2 * (0.1428571429 - d2 * (0.1111111111 - d2 * 0.0909090909)))));
    if (split) a += 0.78539816339744830962;
    if (inv) a = 1.57079632679489661923 - a;
    if (neg) a = -a;
    return static_cast<float>(a);
}

inline float m_atan2f(float y, float x) {
    if (x > 0.0f) return m_atanf(y / x);
    if (x < 0.0f) return (y >= 0.0f) ? m_atanf(y / x) + PI : m_atanf(y / x) - PI;
    if (y > 0.0f) return HALF_PI;
    if (y < 0.0f) return -HALF_PI;
    return 0.0f;
}

inline float m_asinf(float x) {
    x = m_clampf(x, -1.0f, 1.0f);
    return m_atan2f(x, m_sqrtf(m_maxf(0.0f, 1.0f - x * x)));
}

inline float m_acosf(float x) {
    x = m_clampf(x, -1.0f, 1.0f);
    return m_atan2f(m_sqrtf(m_maxf(0.0f, 1.0f - x * x)), x);
}

inline float m_expf(float x) {
    if (x < -80.0f) return 0.0f;
    if (x > 80.0f) return 1e34f;
    double xd = static_cast<double>(x);
    constexpr double invLn2 = 1.44269504088896340736;
    constexpr double ln2 = 0.69314718055994530942;
    int k = static_cast<int>(__builtin_floor(xd * invLn2 + 0.5));
    double r = xd - static_cast<double>(k) * ln2;
    double e = 1.0 + r * (1.0 + r * (0.5 + r * (1.6666666666666666e-1 +
               r * (4.1666666666666664e-2 + r * (8.3333333333333332e-3 +
               r * (1.3888888888888889e-3 + r * 1.9841269841269841e-4))))));
    if (k >= 0) {
        while (k >= 30) { e *= 1073741824.0; k -= 30; }
        e *= static_cast<double>(1u << k);
    } else {
        int nk = -k;
        while (nk >= 30) { e /= 1073741824.0; nk -= 30; }
        e /= static_cast<double>(1u << nk);
    }
    return static_cast<float>(e);
}

inline float m_logf(float x) {
    if (x <= 0.0f) return -80.0f;
    union { float f; uint32_t u; } v{x};
    int exp = static_cast<int>((v.u >> 23) & 0xFF) - 127;
    v.u = (v.u & 0x007FFFFFu) | 0x3F800000u;
    double m = static_cast<double>(v.f);
    if (m > 1.4142135623730950488) { m *= 0.5; exp += 1; }
    double t = (m - 1.0) / (m + 1.0);
    double t2 = t * t;
    double l = 2.0 * t * (1.0 + t2 * (0.3333333333333 + t2 * (0.2 + t2 * (0.1428571428571 + t2 * 0.1111111111111))));
    return static_cast<float>(l + static_cast<double>(exp) * 0.69314718055994530942);
}

inline float m_powf(float base, float e) {
    if (base <= 0.0f) return 0.0f;
    return m_expf(e * m_logf(base));
}

struct Vec2 {
    float x = 0.0f, y = 0.0f;
    Vec2() = default;
    Vec2(float x_, float y_) : x(x_), y(y_) {}
    Vec2 operator+(const Vec2& o) const { return {x + o.x, y + o.y}; }
    Vec2 operator-(const Vec2& o) const { return {x - o.x, y - o.y}; }
    Vec2 operator*(float s) const { return {x * s, y * s}; }
    float lenSq() const { return x * x + y * y; }
    float len() const { return m_sqrtf(lenSq()); }
};

struct Vec3 {
    float x = 0.0f, y = 0.0f, z = 0.0f;
    Vec3() = default;
    Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator-() const { return {-x, -y, -z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    Vec3 operator*(const Vec3& o) const { return {x * o.x, y * o.y, z * o.z}; }
    Vec3& operator+=(const Vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
    Vec3& operator-=(const Vec3& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
    Vec3& operator*=(float s) { x *= s; y *= s; z *= s; return *this; }
    float lenSq() const { return x * x + y * y + z * z; }
    float len() const { return m_sqrtf(lenSq()); }
    float lenXZ() const { return m_sqrtf(x * x + z * z); }
};

inline Vec3 operator*(float s, const Vec3& v) { return {v.x * s, v.y * s, v.z * s}; }
inline float dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(const Vec3& a, const Vec3& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline Vec3 normalize(const Vec3& v) {
    float l = v.len();
    if (l < 1e-6f) return {0.0f, 1.0f, 0.0f};
    float inv = 1.0f / l;
    return {v.x * inv, v.y * inv, v.z * inv};
}
inline Vec3 lerp(const Vec3& a, const Vec3& b, float t) {
    return {m_lerp(a.x, b.x, t), m_lerp(a.y, b.y, t), m_lerp(a.z, b.z, t)};
}

struct Vec4 {
    float x = 0.0f, y = 0.0f, z = 0.0f, w = 0.0f;
    Vec4() = default;
    Vec4(float x_, float y_, float z_, float w_) : x(x_), y(y_), z(z_), w(w_) {}
};

// Column-major 4x4 matrix matching OpenGL/WebGL conventions.
struct Mat4 {
    float m[16];

    static Mat4 identity() {
        Mat4 r{};
        r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1.0f;
        return r;
    }

    static Mat4 translate(float x, float y, float z) {
        Mat4 r = identity();
        r.m[12] = x; r.m[13] = y; r.m[14] = z;
        return r;
    }

    static Mat4 translate(const Vec3& v) { return translate(v.x, v.y, v.z); }

    static Mat4 scale(float x, float y, float z) {
        Mat4 r{};
        r.m[0] = x; r.m[5] = y; r.m[10] = z; r.m[15] = 1.0f;
        return r;
    }

    static Mat4 scale(float s) { return scale(s, s, s); }

    static Mat4 rotateX(float a) {
        float s, c; m_sincosf(a, s, c);
        Mat4 r = identity();
        r.m[5] = c; r.m[6] = s;
        r.m[9] = -s; r.m[10] = c;
        return r;
    }

    static Mat4 rotateY(float a) {
        float s, c; m_sincosf(a, s, c);
        Mat4 r = identity();
        r.m[0] = c; r.m[2] = -s;
        r.m[8] = s; r.m[10] = c;
        return r;
    }

    static Mat4 rotateZ(float a) {
        float s, c; m_sincosf(a, s, c);
        Mat4 r = identity();
        r.m[0] = c; r.m[1] = s;
        r.m[4] = -s; r.m[5] = c;
        return r;
    }

    static Mat4 perspective(float fovyRad, float aspect, float zn, float zf) {
        Mat4 r{};
        float f = 1.0f / m_tanf(fovyRad * 0.5f);
        r.m[0] = f / (aspect < 0.01f ? 1.0f : aspect);
        r.m[5] = f;
        r.m[10] = (zf + zn) / (zn - zf);
        r.m[11] = -1.0f;
        r.m[14] = (2.0f * zf * zn) / (zn - zf);
        return r;
    }

    static Mat4 ortho(float l, float r_, float b, float t, float zn, float zf) {
        Mat4 r{};
        r.m[0] = 2.0f / (r_ - l);
        r.m[5] = 2.0f / (t - b);
        r.m[10] = -2.0f / (zf - zn);
        r.m[12] = -(r_ + l) / (r_ - l);
        r.m[13] = -(t + b) / (t - b);
        r.m[14] = -(zf + zn) / (zf - zn);
        r.m[15] = 1.0f;
        return r;
    }

    static Mat4 lookAt(const Vec3& eye, const Vec3& target, const Vec3& up) {
        Vec3 f = normalize(target - eye);
        Vec3 s = normalize(cross(f, up));
        Vec3 u = cross(s, f);
        Mat4 r = identity();
        r.m[0] = s.x; r.m[4] = s.y; r.m[8]  = s.z;
        r.m[1] = u.x; r.m[5] = u.y; r.m[9]  = u.z;
        r.m[2] = -f.x; r.m[6] = -f.y; r.m[10] = -f.z;
        r.m[12] = -dot(s, eye);
        r.m[13] = -dot(u, eye);
        r.m[14] = dot(f, eye);
        return r;
    }

    static Mat4 mul(const Mat4& a, const Mat4& b) {
        Mat4 r{};
        for (int col = 0; col < 4; ++col) {
            for (int row = 0; row < 4; ++row) {
                r.m[col * 4 + row] =
                    a.m[0 * 4 + row] * b.m[col * 4 + 0] +
                    a.m[1 * 4 + row] * b.m[col * 4 + 1] +
                    a.m[2 * 4 + row] * b.m[col * 4 + 2] +
                    a.m[3 * 4 + row] * b.m[col * 4 + 3];
            }
        }
        return r;
    }

    Vec4 transform(const Vec4& v) const {
        return {
            m[0] * v.x + m[4] * v.y + m[8]  * v.z + m[12] * v.w,
            m[1] * v.x + m[5] * v.y + m[9]  * v.z + m[13] * v.w,
            m[2] * v.x + m[6] * v.y + m[10] * v.z + m[14] * v.w,
            m[3] * v.x + m[7] * v.y + m[11] * v.z + m[15] * v.w
        };
    }

    Vec3 transformPoint(const Vec3& v) const {
        Vec4 r = transform({v.x, v.y, v.z, 1.0f});
        float invW = m_fabsf(r.w) > 1e-6f ? 1.0f / r.w : 1.0f;
        return {r.x * invW, r.y * invW, r.z * invW};
    }

    Vec3 transformDir(const Vec3& v) const {
        return {
            m[0] * v.x + m[4] * v.y + m[8]  * v.z,
            m[1] * v.x + m[5] * v.y + m[9]  * v.z,
            m[2] * v.x + m[6] * v.y + m[10] * v.z
        };
    }
};

inline Mat4 operator*(const Mat4& a, const Mat4& b) { return Mat4::mul(a, b); }

inline bool invertMat4(const Mat4& in, Mat4& out) {
    const float* m = in.m;
    float inv[16];
    inv[0]  =  m[5]*m[10]*m[15] - m[5]*m[11]*m[14] - m[9]*m[6]*m[15] + m[9]*m[7]*m[14] + m[13]*m[6]*m[11] - m[13]*m[7]*m[10];
    inv[4]  = -m[4]*m[10]*m[15] + m[4]*m[11]*m[14] + m[8]*m[6]*m[15] - m[8]*m[7]*m[14] - m[12]*m[6]*m[11] + m[12]*m[7]*m[10];
    inv[8]  =  m[4]*m[9]*m[15]  - m[4]*m[11]*m[13] - m[8]*m[5]*m[15] + m[8]*m[7]*m[13] + m[12]*m[5]*m[11] - m[12]*m[7]*m[9];
    inv[12] = -m[4]*m[9]*m[14]  + m[4]*m[10]*m[13] + m[8]*m[5]*m[14] - m[8]*m[6]*m[13] - m[12]*m[5]*m[10] + m[12]*m[6]*m[9];
    inv[1]  = -m[1]*m[10]*m[15] + m[1]*m[11]*m[14] + m[9]*m[2]*m[15] - m[9]*m[3]*m[14] - m[13]*m[2]*m[11] + m[13]*m[3]*m[10];
    inv[5]  =  m[0]*m[10]*m[15] - m[0]*m[11]*m[14] - m[8]*m[2]*m[15] + m[8]*m[3]*m[14] + m[12]*m[2]*m[11] - m[12]*m[3]*m[10];
    inv[9]  = -m[0]*m[9]*m[15]  + m[0]*m[11]*m[13] + m[8]*m[1]*m[15] - m[8]*m[3]*m[13] - m[12]*m[1]*m[11] + m[12]*m[3]*m[9];
    inv[13] =  m[0]*m[9]*m[14]  - m[0]*m[10]*m[13] - m[8]*m[1]*m[14] + m[8]*m[2]*m[13] + m[12]*m[1]*m[10] - m[12]*m[2]*m[9];
    inv[2]  =  m[1]*m[6]*m[15]  - m[1]*m[7]*m[14]  - m[5]*m[2]*m[15] + m[5]*m[3]*m[14] + m[13]*m[2]*m[7]  - m[13]*m[3]*m[6];
    inv[6]  = -m[0]*m[6]*m[15]  + m[0]*m[7]*m[14]  + m[4]*m[2]*m[15] - m[4]*m[3]*m[14] - m[12]*m[2]*m[7]  + m[12]*m[3]*m[6];
    inv[10] =  m[0]*m[5]*m[15]  - m[0]*m[7]*m[13]  - m[4]*m[1]*m[15] + m[4]*m[3]*m[13] + m[12]*m[1]*m[7]  - m[12]*m[3]*m[5];
    inv[14] = -m[0]*m[5]*m[14]  + m[0]*m[6]*m[13]  + m[4]*m[1]*m[14] - m[4]*m[2]*m[13] - m[12]*m[1]*m[6]  + m[12]*m[2]*m[5];
    inv[3]  = -m[1]*m[6]*m[11]  + m[1]*m[7]*m[10]  + m[5]*m[2]*m[11] - m[5]*m[3]*m[10] - m[9]*m[2]*m[7]   + m[9]*m[3]*m[6];
    inv[7]  =  m[0]*m[6]*m[11]  - m[0]*m[7]*m[10]  - m[4]*m[2]*m[11] + m[4]*m[3]*m[10] + m[8]*m[2]*m[7]   - m[8]*m[3]*m[6];
    inv[11] = -m[0]*m[5]*m[11]  + m[0]*m[7]*m[9]   + m[4]*m[1]*m[11] - m[4]*m[3]*m[9]  - m[8]*m[1]*m[7]   + m[8]*m[3]*m[5];
    inv[15] =  m[0]*m[5]*m[10]  - m[0]*m[6]*m[9]   - m[4]*m[1]*m[10] + m[4]*m[2]*m[9]  + m[8]*m[1]*m[6]   - m[8]*m[2]*m[5];

    float det = m[0]*inv[0] + m[1]*inv[4] + m[2]*inv[8] + m[3]*inv[12];
    if (m_fabsf(det) < 1e-8f) return false;
    float invDet = 1.0f / det;
    for (int i = 0; i < 16; ++i) out.m[i] = inv[i] * invDet;
    return true;
}

inline Mat4 trs(const Vec3& p, float yaw, float sx, float sy, float sz) {
    float s, c; m_sincosf(yaw, s, c);
    Mat4 r{};
    r.m[0] = c * sx;  r.m[2] = -s * sx;
    r.m[5] = sy;
    r.m[8] = s * sz;  r.m[10] = c * sz;
    r.m[12] = p.x; r.m[13] = p.y; r.m[14] = p.z; r.m[15] = 1.0f;
    return r;
}

inline Mat4 trs(const Vec3& p, float yaw, float s) { return trs(p, yaw, s, s, s); }

struct Frustum {
    Vec4 planes[6];

    void extract(const Mat4& vp) {
        const float* m = vp.m;
        auto setP = [&](int i, float a, float b, float c, float d) {
            float l = m_sqrtf(a*a + b*b + c*c);
            float inv = l > 1e-6f ? 1.0f / l : 1.0f;
            planes[i] = {a*inv, b*inv, c*inv, d*inv};
        };
        setP(0, m[3]+m[0], m[7]+m[4], m[11]+m[8],  m[15]+m[12]); // left
        setP(1, m[3]-m[0], m[7]-m[4], m[11]-m[8],  m[15]-m[12]); // right
        setP(2, m[3]+m[1], m[7]+m[5], m[11]+m[9],  m[15]+m[13]); // bottom
        setP(3, m[3]-m[1], m[7]-m[5], m[11]-m[9],  m[15]-m[13]); // top
        setP(4, m[3]+m[2], m[7]+m[6], m[11]+m[10], m[15]+m[14]); // near
        setP(5, m[3]-m[2], m[7]-m[6], m[11]-m[10], m[15]-m[14]); // far
    }

    bool testSphere(const Vec3& c, float r) const {
        for (int i = 0; i < 6; ++i) {
            const Vec4& p = planes[i];
            if (p.x * c.x + p.y * c.y + p.z * c.z + p.w < -r) return false;
        }
        return true;
    }
};

struct Ray {
    Vec3 origin;
    Vec3 dir;

    static Ray fromNdc(const Mat4& invViewProj, float ndcX, float ndcY) {
        Vec3 n = invViewProj.transformPoint({ndcX, ndcY, -1.0f});
        Vec3 f = invViewProj.transformPoint({ndcX, ndcY,  1.0f});
        return {n, normalize(f - n)};
    }

    bool hitSphere(const Vec3& center, float radius, float& outT) const {
        Vec3 oc = origin - center;
        float b = dot(oc, dir);
        float c = dot(oc, oc) - radius * radius;
        float disc = b * b - c;
        if (disc < 0.0f) return false;
        float t = -b - m_sqrtf(disc);
        if (t < 0.0f) t = -b + m_sqrtf(disc);
        if (t < 0.0f) return false;
        outT = t;
        return true;
    }
};

struct Rng {
    uint32_t state = 0x12345678u;
    void seed(uint32_t s) { state = s ? s : 0xA341316Cu; }
    uint32_t nextU32() {
        uint32_t x = state;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        state = x;
        return x;
    }
    float next01() { return static_cast<float>(nextU32() & 0x00FFFFFFu) * (1.0f / 16777216.0f); }
    float range(float lo, float hi) { return lo + (hi - lo) * next01(); }
    int rangeInt(int lo, int hi) {
        if (hi <= lo) return lo;
        return lo + static_cast<int>(nextU32() % static_cast<uint32_t>(hi - lo + 1));
    }
};

inline uint32_t hash2(int x, int z) {
    uint32_t h = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(z) * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

inline float hash2f(int x, int z) {
    return static_cast<float>(hash2(x, z) & 0x00FFFFFFu) * (1.0f / 16777216.0f);
}

inline float valueNoise2(float x, float z) {
    int ix = static_cast<int>(m_floorf(x));
    int iz = static_cast<int>(m_floorf(z));
    float fx = x - static_cast<float>(ix);
    float fz = z - static_cast<float>(iz);
    float u = fx * fx * (3.0f - 2.0f * fx);
    float v = fz * fz * (3.0f - 2.0f * fz);
    float a = hash2f(ix, iz);
    float b = hash2f(ix + 1, iz);
    float c = hash2f(ix, iz + 1);
    float d = hash2f(ix + 1, iz + 1);
    return m_lerp(m_lerp(a, b, u), m_lerp(c, d, u), v);
}

inline float fbm2(float x, float z, int octaves = 4) {
    float sum = 0.0f;
    float amp = 0.5f;
    float freq = 1.0f;
    float norm = 0.0f;
    for (int i = 0; i < octaves; ++i) {
        sum += amp * valueNoise2(x * freq, z * freq);
        norm += amp;
        // Slight rotation/offset reduces axis alignment
        float nx = 0.8f * x - 0.6f * z + 17.3f;
        float nz = 0.6f * x + 0.8f * z + 31.7f;
        x = nx; z = nz;
        freq *= 2.03f;
        amp *= 0.5f;
    }
    return norm > 0.0f ? sum / norm : 0.0f;
}

inline float ridgeNoise2(float x, float z, int octaves = 4) {
    float sum = 0.0f;
    float amp = 0.55f;
    float freq = 1.0f;
    float norm = 0.0f;
    for (int i = 0; i < octaves; ++i) {
        float n = valueNoise2(x * freq, z * freq);
        float r = 1.0f - m_fabsf(n * 2.0f - 1.0f);
        r *= r;
        sum += amp * r;
        norm += amp;
        float nx = 0.8f * x - 0.6f * z + 23.1f;
        float nz = 0.6f * x + 0.8f * z + 41.9f;
        x = nx; z = nz;
        freq *= 2.07f;
        amp *= 0.48f;
    }
    return norm > 0.0f ? sum / norm : 0.0f;
}

} // namespace ra

#include "world_gen.hpp"

namespace ra {

namespace {

static uint32_t g_activeRealm = 0;

struct FlatSite {
    float x, z;
    float radius;
    float blend;
    float targetY;
};

// Precomputed flat sites for Realm 0 (Gröna dalen) so nothing floats (lakes carved separately below!).
static const FlatSite kFlatSitesR0[] = {
    {   0.0f,    0.0f, 10.0f, 22.0f,  18.2f }, // Solängskullen (spawn hill)
    { -54.0f,  -64.0f, 13.0f, 18.0f,  14.2f }, // Vindbrunnens Gård
    {  66.0f,  -48.0f, 12.0f, 18.0f,  13.5f }, // Skogshuggarens Glänta
    { -42.0f,   48.0f, 12.0f, 16.0f,  16.2f }, // Eko-ruinen
    { 138.0f, -108.0f, 16.0f, 20.0f,  15.0f }, // Gnomernas Glänta
    { 108.0f,   72.0f, 13.0f, 18.0f,  10.2f }, // Silverforsen mill
    {-198.0f, -188.0f, 16.0f, 18.0f,  39.5f }, // Silverfallet upper cliff
    { 210.0f,   12.0f, 15.0f, 20.0f,  17.8f }, // Djupskymningsgruvan entrance
    { 156.0f, -224.0f, 20.0f, 24.0f,  32.0f }, // Stenvalvet plateau
    {-188.0f,   22.0f, 14.0f, 20.0f,  16.4f }, // Dimskogen shrine
    { -62.0f, -218.0f, 14.0f, 18.0f,  12.5f }, // Trollbron
    { 245.0f, -238.0f, 14.0f, 24.0f,  52.0f }, // Gyllene Toppen summit
    {-308.0f,    6.0f, 13.5f, 10.0f, 106.0f }, // Everesttoppen wide summit launch plateau
    { -82.0f,  140.0f, 10.0f, 14.0f,  15.2f }, // Secluded forest cottage A (south-west)
    {-146.0f, -110.0f, 10.0f, 14.0f,  16.4f }, // Secluded forest cottage B (north-west)
    { 254.0f, -120.0f, 10.0f, 14.0f,  17.5f }, // Secluded forest cottage A (east)
    { 244.0f,  170.0f, 10.0f, 14.0f,  15.8f }, // Secluded forest cottage B (south-east)
    {-218.0f, -100.0f,  9.5f, 13.0f,  18.5f }, // Secluded forest cottage B (deep west)
};
static constexpr int kFlatSiteCountR0 = sizeof(kFlatSitesR0) / sizeof(kFlatSitesR0[0]);

// Precomputed flat sites for Realm 1 (Glöddalen — full-size yellow/red/wine-red world).
static const FlatSite kFlatSitesR1[] = {
    { 215.0f,  -24.0f, 14.0f, 22.0f,  14.8f }, // Tvillinggrottans Utgång
    {  95.0f,  -10.0f, 16.0f, 24.0f,  15.6f }, // Saffransslätten
    { -48.0f,   28.0f, 14.0f, 20.0f,  16.0f }, // Röda Klyftan overlook
    {  30.0f,   56.0f, 13.0f, 18.0f,  10.8f }, // Bärnstensfloden crossing
    {-198.0f, -188.0f, 16.0f, 18.0f,  39.5f }, // Gyllenfallet upper cliff
    { -85.0f,  -95.0f, 16.0f, 22.0f,  17.5f }, // Höstlunden glade
    {-162.0f,   18.0f, 16.0f, 22.0f,  23.5f }, // Soltemplet plateau
    { 118.0f, -128.0f, 15.0f, 20.0f,  15.2f }, // Karmosinbyn
    { 148.0f,  112.0f, 15.0f, 20.0f,  19.0f }, // Eldstenarna
    {-238.0f, -110.0f, 16.0f, 26.0f,  46.0f }, // Solkungens Krön
    { 308.0f,    6.0f, 13.5f, 10.0f, 106.0f }, // Mirrored Everest eastern summit plateau
    {-224.0f, -182.0f, 10.0f, 14.0f,  20.5f }, // Secluded forest cottage B (NW)
    {-264.0f,  152.0f, 10.0f, 14.0f,  18.2f }, // Secluded forest cottage A (SW wine-red)
    { 182.0f,  194.0f, 10.0f, 14.0f,  16.5f }, // Secluded forest cottage B (SE golden)
};
static constexpr int kFlatSiteCountR1 = sizeof(kFlatSitesR1) / sizeof(kFlatSitesR1[0]);

struct Waypoint { float x, z, y; };
static const Waypoint kEverestTrail[] = {
    { -218.0f,  44.0f,  22.0f },
    { -248.0f,  66.0f,  38.0f },
    { -282.0f,  58.0f,  56.0f },
    { -306.0f,  44.0f,  74.0f },
    { -312.0f,  26.0f,  91.0f },
    { -308.0f,  12.0f, 105.8f },
};
static constexpr int kEverestTrailCount = sizeof(kEverestTrail) / sizeof(kEverestTrail[0]);

inline float baseMountainMask(float x, float z) {
    float r = m_sqrtf(x * x + z * z);
    float outer = m_smoothstep(380.0f, 595.0f, r);
    // Keep majestic mountain wall directly behind Twin Peaks while leaving valley wide open on opposite side
    float backX = (g_activeRealm == 1u) ? m_smoothstep(300.0f, 440.0f, x) : m_smoothstep(-300.0f, -440.0f, x);
    float farSide = (g_activeRealm == 1u) ? m_smoothstep(-410.0f, -580.0f, x) : m_smoothstep(410.0f, 580.0f, x);
    float nsEdge = m_smoothstep(370.0f, 560.0f, m_fabsf(z));
    return m_clampf(m_maxf(outer, m_maxf(backX * 0.90f, m_maxf(farSide * 0.95f, nsEdge * 0.92f))), 0.0f, 1.15f);
}

inline float gaussianHill(float x, float z, float cx, float cz, float rx, float rz, float height) {
    float dx = (x - cx) / rx;
    float dz = (z - cz) / rz;
    float d2 = dx * dx + dz * dz;
    if (d2 > 9.0f) return 0.0f;
    return height * m_expf(-d2);
}

static void applyOpenField(float x, float z, float cx, float cz, float rad, float targetY, float& h) {
    float dx = x - cx;
    float dz = z - cz;
    float d = m_sqrtf(dx * dx + dz * dz);
    if (d < rad + 26.0f) {
        float t = 1.0f - m_smoothstep(rad * 0.62f, rad + 26.0f, d);
        h = m_lerp(h, targetY, t * 0.92f);
    }
}

// 7 elevated rim highlands/peaks around the entire perimeter (64..84m, strictly BELOW Everest's 106m!)
static void evalRimHighlands(float x, float z, float wx, float wz, uint32_t realm, float vMask, float& h) {
    static const float kPeaksR0[7][4] = {
        {  140.0f, -495.0f, 92.0f, 52.0f }, // North-East ridge
        { -135.0f, -485.0f, 88.0f, 50.0f }, // North-West bluff
        {  495.0f, -210.0f, 85.0f, 52.0f }, // East-North peak
        {  505.0f,  215.0f, 88.0f, 54.0f }, // East-South peak
        {  185.0f,  495.0f, 94.0f, 48.0f }, // South-East ridge
        { -170.0f,  485.0f, 90.0f, 50.0f }, // South-West highland
        { -475.0f,  265.0f, 82.0f, 46.0f }, // West-South shoulder
    };
    static const float kPeaksR1[7][4] = {
        { -145.0f, -495.0f, 92.0f, 52.0f }, // North-West wine-red ridge
        {  135.0f, -485.0f, 88.0f, 48.0f }, // North-East golden bluff
        { -505.0f, -215.0f, 88.0f, 54.0f }, // West-North burgundy peak
        { -500.0f,  220.0f, 88.0f, 52.0f }, // West-South burgundy peak
        { -185.0f,  495.0f, 94.0f, 50.0f }, // South-West ridge
        {  170.0f,  485.0f, 90.0f, 48.0f }, // South-East amber highland
        {  475.0f,  265.0f, 82.0f, 44.0f }, // East-South shoulder
    };
    const float (*tbl)[4] = (realm == 1u) ? kPeaksR1 : kPeaksR0;
    float add = 0.0f;
    for (int i = 0; i < 7; ++i) {
        add += gaussianHill(wx, wz, tbl[i][0], tbl[i][1], tbl[i][2], tbl[i][2] * 0.85f, tbl[i][3]);
    }
    if (add > 0.01f) {
        float crag = 0.85f + 0.30f * ridgeNoise2(wx * 0.011f + realm * 5.0f, wz * 0.011f, 3);
        h += add * crag * (1.0f - vMask * 0.95f);
    }
    // Keep non-Everest perimeter peaks clearly below Mount Everest's 106m summit!
    float evX = (realm == 1u) ? 312.0f : -312.0f;
    float dEv = m_sqrtf((x - evX) * (x - evX) + (z - 4.0f) * (z - 4.0f));
    if (dEv > 96.0f && h > 84.0f) {
        h = 84.0f + (h - 84.0f) * 0.12f;
    }
}

static float smaxTrail(float a, float b) {
    if (a <= 0.001f) return b;
    if (b <= 0.001f) return a;
    float k = 0.34f;
    float h = m_maxf(0.0f, k - m_fabsf(a - b)) / k;
    return m_clampf(m_maxf(a, b) + h * h * k * 0.16f, 0.0f, 1.0f);
}

static float evalDistToSeg(float x, float z, const Vec2& a, const Vec2& b) {
    float abx = b.x - a.x;
    float abz = b.y - a.y;
    float len2 = abx * abx + abz * abz;
    float t = len2 > 1e-5f ? m_clampf(((x - a.x) * abx + (z - a.y) * abz) / len2, 0.0f, 1.0f) : 0.0f;
    float px = a.x + abx * t;
    float pz = a.y + abz * t;
    return m_sqrtf((x - px) * (x - px) + (z - pz) * (z - pz));
}

static float evalSmoothTrail(float x, float z, const Vec2* pts, int count, float halfW, bool fadeEnd = false) {
    if (count < 2) return 0.0f;
    float minD = 1e9f;
    for (int i = 0; i < count - 1; ++i) {
        const Vec2& p0 = pts[i > 0 ? i - 1 : i];
        const Vec2& p1 = pts[i];
        const Vec2& p2 = pts[i + 1];
        const Vec2& p3 = pts[i + 2 < count ? i + 2 : i + 1];
        Vec2 prev = p1;
        for (int s = 1; s <= 4; ++s) {
            float t = static_cast<float>(s) * 0.25f;
            float t2 = t * t, t3 = t2 * t;
            Vec2 cur{
                0.5f * ((2.0f * p1.x) + (-p0.x + p2.x) * t + (2.0f * p0.x - 5.0f * p1.x + 4.0f * p2.x - p3.x) * t2 + (-p0.x + 3.0f * p1.x - 3.0f * p2.x + p3.x) * t3),
                0.5f * ((2.0f * p1.y) + (-p0.y + p2.y) * t + (2.0f * p0.y - 5.0f * p1.y + 4.0f * p2.y - p3.y) * t2 + (-p0.y + 3.0f * p1.y - 3.0f * p2.y + p3.y) * t3)
            };
            float d = evalDistToSeg(x, z, prev, cur);
            if (d < minD) minD = d;
            prev = cur;
        }
    }
    if (minD > halfW + 1.8f) return 0.0f;
    float rough = (fbm2(x * 0.11f + 3.7f, z * 0.11f - 2.3f, 2) - 0.5f) * 0.72f;
    float m = 1.0f - m_smoothstep(halfW * 0.34f, halfW * 1.12f, minD + rough);
    if (fadeEnd) {
        const Vec2& last = pts[count - 1];
        float dl = m_sqrtf((x - last.x) * (x - last.x) + (z - last.y) * (z - last.y));
        m *= m_smoothstep(0.0f, 3.8f, dl + 2.2f);
    }
    return m;
}

static void applyBridgeApproach(float x, float z, float& h, float brX, float brZ, float brYaw, float halfSpan, float deckEndY) {
    float dx = x - brX;
    float dz = z - brZ;
    float sa, ca; m_sincosf(brYaw, sa, ca);
    float lx = dx * ca - dz * sa;
    float lz = dx * sa + dz * ca;
    float alx = m_fabsf(lx);
    float alz = m_fabsf(lz);
    // Keep terrain cleanly below the bridge deck across the entire span so no bank spike pokes through!
    if (alx <= halfSpan - 0.5f && alz < 5.6f) {
        float tzSpan = 1.0f - m_smoothstep(3.0f, 5.6f, alz);
        float capY = deckEndY - 0.50f;
        if (h > capY) h = m_lerp(h, capY, tzSpan);
    }
    // Smoothly level both bank approaches flush with the bridge end aprons
    if (alx > halfSpan - 1.6f && alx < halfSpan + 18.0f && alz < 12.5f) {
        float tx = m_smoothstep(halfSpan - 1.6f, halfSpan - 0.1f, alx) * (1.0f - m_smoothstep(halfSpan + 4.5f, halfSpan + 18.0f, alx));
        float tz = 1.0f - m_smoothstep(3.6f, 12.5f, alz);
        h = m_lerp(h, deckEndY - 0.02f, tx * tz);
    }
}

static void applyUpdraftPad(float x, float z, float& h, uint32_t realm) {
    for (int i = 0; i < 3; ++i) {
        float ux = 0.0f, uz = 0.0f;
        getUpdraftSite(realm, i, ux, uz);
        float dx = x - ux;
        float dz = z - uz;
        float d = m_sqrtf(dx * dx + dz * dz);
        if (d < 19.0f) {
            float targetY = (realm == 1u) ? (i == 0 ? 14.5f : (i == 1 ? 15.2f : 12.8f))
                                          : (i == 0 ? 14.2f : (i == 1 ? 14.8f : 13.4f));
            float t = 1.0f - m_smoothstep(9.0f, 19.0f, d);
            h = m_lerp(h, targetY, t);
        }
    }
}

} // namespace

float mainTrailZ(uint32_t realm, float x) {
    if (realm == 1u) {
        float tz = -24.0f + m_smoothstep(290.0f, 80.0f, x) * 16.0f + 12.0f * m_sinf(x * 0.018f);
        float cavePull = m_smoothstep(245.0f, 286.0f, x);
        return m_lerp(tz, -24.0f, cavePull);
    }
    float tz = 14.0f * m_sinf(x * 0.022f + 0.15f) - 2.0f + m_smoothstep(-8.0f, -150.0f, x) * -18.0f;
    float cavePull = m_smoothstep(-235.0f, -284.0f, x);
    return m_lerp(tz, -24.0f, cavePull);
}

bool isInUpperSpring(float x, float z, float& outWaterY) {
    outWaterY = 36.2f;
    float dPool = m_sqrtf((x + 205.0f) * (x + 205.0f) + (z + 185.0f) * (z + 185.0f));
    if (dPool < 10.6f) return true;
    // Narrow rock overflow spillway channel from (-205,-185) straight to waterfall cliff lip (-192.5,-172.5)
    float abx = 12.5f, abz = 12.5f;
    float len2 = abx * abx + abz * abz;
    float t = m_clampf(((x + 205.0f) * abx + (z + 185.0f) * abz) / len2, 0.0f, 1.0f);
    float px = -205.0f + abx * t;
    float pz = -185.0f + abz * t;
    float dCh = m_sqrtf((x - px) * (x - px) + (z - pz) * (z - pz));
    if (dCh < 3.6f && t >= 0.0f && t <= 1.04f) {
        outWaterY = m_lerp(36.2f, 35.8f, t);
        return true;
    }
    return false;
}

void setActiveRealm(uint32_t realm) {
    g_activeRealm = (realm == 1u) ? 1u : 0u;
}

uint32_t getActiveRealm() {
    return g_activeRealm;
}

float caveLocalZ(float lx) {
    float u = m_clampf(lx / 24.0f, -1.0f, 1.0f);
    float e = 1.0f - u * u;
    return 3.6f * m_sinf(u * PI) * e + 1.4f * m_sinf(u * TWO_PI) * e * e;
}

void getUpdraftSite(uint32_t realm, int idx, float& outX, float& outZ) {
    static const float kR0[3][2] = { {-62.0f, 12.0f}, {58.0f, -108.0f}, {18.0f, 108.0f} };
    static const float kR1[3][2] = { { 82.0f,-42.0f}, {-16.0f, -52.0f}, {-68.0f, 88.0f} };
    int i = m_clampi(idx, 0, 2);
    const float (*tbl)[2] = (realm == 1u) ? kR1 : kR0;
    outX = tbl[i][0];
    outZ = tbl[i][1];
}

float twinPeakVolcanoCenterX() {
    return (g_activeRealm == 1u) ? 312.0f : -312.0f;
}

float twinPeakEverestCenterX() {
    return (g_activeRealm == 1u) ? 312.0f : -312.0f;
}

// Smooth Glöddalen gradient: 0.0 = bright golden-yellow (east), 0.5 = crimson-red (center), 1.0 = wine-red/burgundy (west)
float realm1ColorBand(float x, float z) {
    float warp = (fbm2(x * 0.0045f, z * 0.0045f, 2) - 0.5f) * 0.14f;
    return m_clampf((240.0f - x) / 620.0f + warp, 0.0f, 1.0f);
}

float volcanoMaskAt(float x, float z) {
    float cx = twinPeakVolcanoCenterX();
    float dx = x - cx;
    float dz = z + 52.0f;
    float dv = m_sqrtf(dx * dx + dz * dz);
    float radial = 1.0f - m_smoothstep(30.0f, 74.0f, dv);
    float northGate = m_smoothstep(-20.0f, -32.0f, z);
    return radial * northGate;
}

static void evalTwinPeaksAndCave(float x, float z, float wx, float wz, float centerX, float caveX, float& h) {
    float vGate = m_smoothstep(-16.0f, -30.0f, z);
    float evGate = m_smoothstep(-32.0f, -14.0f, z);

    // Volcano exact half height of Everest FROM GROUND LEVEL (~60.0m rim over ~15m ground vs ~106m Everest!)
    float pVolc = gaussianHill(x, z, centerX, -52.0f, 44.0f, 36.0f, 36.4f);
    float shVolc = gaussianHill(x, z, centerX + (centerX < 0 ? 8.0f : -8.0f), -88.0f, 34.0f, 30.0f, 6.2f);
    float volcPart = (pVolc + shVolc) * (1.0f + 0.10f * ridgeNoise2(wx * 0.024f, wz * 0.024f, 3)) * vGate;
    float dxV = x - centerX;
    float dzV = z + 52.0f;
    float dv = m_sqrtf(dxV * dxV + dzV * dzV);
    if (dv < 32.0f) {
        float rimT = (dv - 14.5f) / 4.6f;
        volcPart += 8.4f * m_expf(-rimT * rimT) * vGate;
        volcPart -= 18.8f * (1.0f - m_smoothstep(4.0f, 14.0f, dv)) * vGate;
    }

    // Mount Everest towering glacial summit (~106m)
    float pEv = gaussianHill(x, z, centerX, 4.0f, 52.0f, 38.0f, 104.0f);
    float shEv = gaussianHill(x, z, centerX + (centerX < 0 ? 6.0f : -6.0f), 46.0f, 42.0f, 36.0f, 44.0f);
    float evPart = (pEv + shEv) * (1.0f + 0.20f * ridgeNoise2(wx * 0.024f, wz * 0.024f, 3)) * evGate;

    float twin = volcPart + evPart;
    // Narrow saddle slot hugging the winding cave so mountain flanks wrap tightly around portals!
    float lxCave = x - caveX;
    float czCave = -24.0f + caveLocalZ(lxCave);
    float dzGap = m_fabsf(z - czCave);
    float dxGap = m_fabsf(lxCave);
    if (dxGap < 40.0f && dzGap < 7.8f) {
        float cutZ = 1.0f - m_smoothstep(2.9f, 7.8f, dzGap);
        float cutX = 1.0f - m_smoothstep(22.0f, 40.0f, dxGap);
        twin *= (1.0f - cutZ * cutX * 0.90f);
    }
    h += twin;
}

bool everestTrailEval(float x, float z, float& outDist, float& outY) {
    outDist = 1e9f;
    outY = 0.0f;
    if (g_activeRealm != 0u) return false;
    // Fast bounding reject
    if (x > -206.0f || x < -336.0f || z < -34.0f || z > 82.0f) return false;

    for (int i = 0; i < kEverestTrailCount - 1; ++i) {
        const Waypoint& a = kEverestTrail[i];
        const Waypoint& b = kEverestTrail[i + 1];
        float abx = b.x - a.x;
        float abz = b.z - a.z;
        float len2 = abx * abx + abz * abz;
        float t = len2 > 1e-5f ? m_clampf(((x - a.x) * abx + (z - a.z) * abz) / len2, 0.0f, 1.0f) : 0.0f;
        float px = a.x + abx * t;
        float pz = a.z + abz * t;
        float d = m_sqrtf((x - px) * (x - px) + (z - pz) * (z - pz));
        if (d < outDist) {
            outDist = d;
            outY = m_lerp(a.y, b.y, t);
        }
    }
    return outDist < 14.0f;
}

float riverCenterX(float z) {
    if (g_activeRealm == 1u) {
        return 28.0f * m_sinf(z * 0.010f - 0.6f) - 20.0f * m_cosf(z * 0.006f + 0.5f) - z * 0.12f - 10.0f;
    }
    // Graceful S-curve running past Spegelbäcken (32, 34), Silverforsen (108, 72), and Trollbron (-62, -218)
    return 24.0f * m_sinf(z * 0.011f + 0.5f) + 18.0f * m_cosf(z * 0.0055f - 0.8f) + z * 0.14f + 22.0f;
}

static float riverCenterXForRealm(uint32_t realm, float z) {
    if (realm == 1u) {
        return 28.0f * m_sinf(z * 0.010f - 0.6f) - 20.0f * m_cosf(z * 0.006f + 0.5f) - z * 0.12f - 10.0f;
    }
    return 24.0f * m_sinf(z * 0.011f + 0.5f) + 18.0f * m_cosf(z * 0.0055f - 0.8f) + z * 0.14f + 22.0f;
}

float riverHalfWidth(float z) {
    float mouthN = (1.0f - m_smoothstep(-268.0f, -236.0f, z)) * 10.5f;
    float mouthS = m_smoothstep(206.0f, 238.0f, z) * 11.5f;
    return 6.2f + 1.8f * m_sinf(z * 0.025f) + (z > 40.0f && z < 110.0f ? 2.5f : 0.0f) + mouthN + mouthS;
}

float riverWaterHeight(float z) {
    float base = 8.4f;
    if (z > 45.0f) base -= m_smoothstep(45.0f, 95.0f, z) * 2.1f;
    if (z < -120.0f) base += m_smoothstep(-120.0f, -240.0f, z) * 1.8f;
    return base;
}

void getRiverTerminalLake(uint32_t realm, int endIdx, float& outX, float& outZ, float& outRx, float& outRz, float& outWaterY) {
    if (endIdx == 0) {
        outZ = -282.0f;
        outX = riverCenterXForRealm(realm, -262.0f);
        outRx = 38.0f;
        outRz = 30.0f;
        outWaterY = riverWaterHeight(-262.0f); // 10.20m
    } else {
        outZ = 252.0f;
        outX = riverCenterXForRealm(realm, 232.0f);
        outRx = 40.0f;
        outRz = 30.0f;
        outWaterY = riverWaterHeight(232.0f); // 6.30m
    }
}

float evalTerminalLakeNormDist(float x, float z, float cx, float cz, float rx, float rz) {
    float dx = x - cx;
    float dz = z - cz;
    float ang = m_atan2f(dz, dx);
    float wob = 1.0f + 0.12f * m_sinf(3.0f * ang + 0.6f) + 0.07f * m_cosf(5.0f * ang - 0.9f);
    float nx = dx / rx;
    float nz = dz / rz;
    return m_sqrtf(nx * nx + nz * nz) / wob;
}

static void carveTerminalLakes(uint32_t realm, float x, float z, float& h) {
    for (int e = 0; e < 2; ++e) {
        float lx, lz, rx, rz, lwy;
        getRiverTerminalLake(realm, e, lx, lz, rx, rz, lwy);
        float nd = evalTerminalLakeNormDist(x, z, lx, lz, rx, rz);
        if (nd < 1.95f) {
            if (nd <= 1.0f) {
                float bedY = m_lerp(lwy - 3.2f, lwy - 0.50f, m_smoothstep(0.68f, 1.0f, nd));
                h = m_minf(h, bedY);
            } else {
                float bankProf = m_lerp(lwy - 0.50f, lwy + 6.2f, m_smoothstep(1.0f, 1.95f, nd));
                float pull = (1.0f - m_smoothstep(1.0f, 1.95f, nd)) * 0.95f;
                float pulled = m_lerp(h, m_minf(h, bankProf), pull);
                if (nd > 1.08f) {
                    float minShore = lwy + 0.42f * m_smoothstep(1.08f, 1.24f, nd);
                    h = m_maxf(pulled, minShore);
                } else {
                    h = m_lerp(lwy - 0.50f, m_maxf(pulled, lwy + 0.04f), m_smoothstep(1.0f, 1.08f, nd));
                }
            }
        }
    }
}

static void carveWaterfallGorgeAndSpring(float x, float z, float& h) {
    // Smooth organic bowl for upper mountain spring pool ("Källsjön", water=36.2m)
    float dSp = m_sqrtf((x + 205.0f) * (x + 205.0f) + (z + 185.0f) * (z + 185.0f));
    if (dSp < 24.0f) {
        float t = 1.0f - m_smoothstep(11.0f, 24.0f, dSp);
        float bowlY = m_lerp(33.9f, 36.8f, m_smoothstep(6.5f, 13.0f, dSp));
        h = m_lerp(h, bowlY, t * 0.96f);
    }
    // Gentle rock overflow lip & spillway connecting spring pool to gorge mouth
    {
        float tCh = m_clampf(((x + 205.0f) * 12.5f + (z + 185.0f) * 12.5f) / (2.0f * 12.5f * 12.5f), 0.0f, 1.0f);
        float cpx = -205.0f + 12.5f * tCh, cpz = -185.0f + 12.5f * tCh;
        float dCh = m_sqrtf((x - cpx) * (x - cpx) + (z - cpz) * (z - cpz));
        if (dCh < 7.2f) {
            float ct = 1.0f - m_smoothstep(2.6f, 7.2f, dCh);
            h = m_lerp(h, m_lerp(34.7f, 35.2f, tCh), ct * 0.94f);
        }
    }
    // Concave U-shaped rocky amphitheater gorge nesting the waterfall inside the hill
    {
        float ax = -193.0f, az = -173.0f;
        float bx = -181.0f, bz = -161.0f;
        float abx = bx - ax, abz = bz - az;
        float tG = m_clampf(((x - ax) * abx + (z - az) * abz) / (abx * abx + abz * abz), 0.0f, 1.0f);
        float gx = ax + abx * tG, gz = az + abz * tG;
        float dG = m_sqrtf((x - gx) * (x - gx) + (z - gz) * (z - gz));
        if (dG < 14.5f) {
            float sideT = m_smoothstep(2.8f, 14.5f, dG);
            float gFloor = m_lerp(34.8f, 9.2f, m_smoothstep(0.0f, 1.0f, tG));
            float notch = (1.0f - sideT) * m_smoothstep(0.0f, 0.14f, tG) * (1.0f - m_smoothstep(0.88f, 1.0f, tG));
            h = m_lerp(h, m_minf(h, gFloor + 1.2f * sideT), notch * 0.86f);
        }
    }
}

bool isInRiver(float x, float z, float& outWaterY, float& outBankDist) {
    if (z < -275.0f || z > 245.0f) {
        outWaterY = 0.0f;
        outBankDist = 100.0f;
        return false;
    }
    float cx = riverCenterX(z);
    float hw = riverHalfWidth(z);
    float dist = m_fabsf(x - cx);
    outBankDist = dist - hw;
    outWaterY = riverWaterHeight(z);
    return dist < hw + 0.6f;
}

static float terrainHeightR1(float x, float z) {
    // Low-frequency domain warp for unpredictable organic ridges and rolling hills
    float wx = x + (fbm2(x * 0.0085f + 3.1f, z * 0.0085f - 5.4f, 2) - 0.5f) * 32.0f;
    float wz = z + (fbm2(x * 0.0085f - 9.2f, z * 0.0085f + 2.7f, 2) - 0.5f) * 32.0f;

    // Full-size yellow/red/wine-red highland world ("Glöddalen") with richer rolling hills ("mer kuperat")
    float n1 = fbm2(wx * 0.0062f - 18.4f, wz * 0.0062f + 9.1f, 4);
    float n2 = fbm2(wx * 0.017f + 5.3f, wz * 0.017f - 11.7f, 3);
    float n3 = fbm2(x * 0.036f - 2.1f, z * 0.036f + 6.4f, 2);
    float h = 8.4f + n1 * 15.0f + (n2 - 0.5f) * 8.4f + (n3 - 0.5f) * 2.0f;

    // Dramatic stepped golden mesas and crimson/wine-red canyon bluffs + expanded outer knolls
    h += gaussianHill(wx, wz,  95.0f,  -10.0f, 46.0f, 38.0f, 5.2f);
    h += gaussianHill(wx, wz, -48.0f,   28.0f, 38.0f, 34.0f, 8.2f);
    h += gaussianHill(wx, wz, -162.0f,  18.0f, 42.0f, 36.0f, 12.5f);
    h += gaussianHill(wx, wz, -85.0f,  -95.0f, 44.0f, 40.0f, 8.0f);
    h += gaussianHill(wx, wz,  148.0f, 112.0f, 40.0f, 36.0f, 9.5f);
    h += gaussianHill(wx, wz, -238.0f,-110.0f, 56.0f, 48.0f, 30.0f);
    h += gaussianHill(wx, wz,  185.0f, 175.0f, 52.0f, 44.0f, 20.0f);
    h += gaussianHill(wx, wz, -310.0f, -210.0f, 54.0f, 46.0f, 16.0f);
    h += gaussianHill(wx, wz, -295.0f,  255.0f, 58.0f, 50.0f, 18.0f);
    h += gaussianHill(wx, wz,  125.0f, -290.0f, 48.0f, 44.0f, 14.5f);

    // Attenuate outer mountain ring behind mirrored eastern volcano so both realms share the exact Twin Peaks silhouette!
    float vMask = volcanoMaskAt(x, z);
    float mMask = baseMountainMask(x, z) * (1.0f - vMask * 0.98f);
    if (mMask > 0.001f) {
        float ridge = ridgeNoise2(wx * 0.0080f - 5.1f, wz * 0.0080f + 4.7f, 4);
        float detail = fbm2(wx * 0.026f + 1.9f, wz * 0.026f, 3);
        h += mMask * (14.0f + ridge * 38.0f + detail * 8.0f);
    }

    // Symmetrical Twin Peaks on eastern horizon (Volcano at +312,-52 half height of Everest from ground level)
    evalTwinPeaksAndCave(x, z, wx, wz, 312.0f, 308.0f, h);

    // Elevated perimeter peaks around entire rim (strictly below Everest's 106m!)
    evalRimHighlands(x, z, wx, wz, 1u, vMask, h);

    // Stepped red-rock mesa terraces across mid-elevation cliffs (outside Twin Peaks)
    if (h > 19.0f && h < 58.0f && x < 245.0f) {
        float terrace = m_sinf(h * 0.62f) * 0.90f;
        h += terrace * m_smoothstep(19.0f, 28.0f, h) * (1.0f - m_smoothstep(48.0f, 58.0f, h));
    }

    // Multi-lobed organic rounded granite bluff supporting upper spring pool ("Källsjön") feeding Gyllenfallet!
    float spWarp = (fbm2(x * 0.022f + 2.3f, z * 0.022f - 4.1f, 2) - 0.5f) * 14.0f;
    h += gaussianHill(x + spWarp, z - spWarp * 0.7f, -208.0f, -196.0f, 40.0f, 36.0f, 27.5f);
    h += gaussianHill(x + spWarp * 0.5f, z, -222.0f, -180.0f, 28.0f, 26.0f, 12.0f);
    h += gaussianHill(x, z + spWarp * 0.5f, -196.0f, -212.0f, 30.0f, 26.0f, 11.5f);

    // 3 wide open sunlit Troll/Dino meadows across Glöddalen (south field shifted clear of south terminal lake)
    applyOpenField(x, z, -345.0f,   62.0f, 40.0f, 16.5f, h);
    applyOpenField(x, z, -130.0f,  290.0f, 38.0f, 15.8f, h);
    applyOpenField(x, z,  -85.0f, -285.0f, 38.0f, 16.2f, h);

    // Blend Realm 1 flat pads & open updraft meadows BEFORE carving deep rivers and lakes
    for (int i = 0; i < kFlatSiteCountR1; ++i) {
        const FlatSite& fs = kFlatSitesR1[i];
        float dx = x - fs.x;
        float dz = z - fs.z;
        float d = m_sqrtf(dx * dx + dz * dz);
        if (d < fs.radius + fs.blend) {
            float t = 1.0f - m_smoothstep(fs.radius, fs.radius + fs.blend, d);
            h = m_lerp(h, fs.targetY, t);
        }
    }
    applyUpdraftPad(x, z, h, 1u);

    // Carve transparent Bärnstensfloden river channel w/ wide, low, softly rounded meadow banks
    float wy = 0.0f, bankDist = 100.0f;
    isInRiver(x, z, wy, bankDist);
    if (bankDist < 32.0f) {
        if (bankDist <= 0.0f) {
            float bedY = m_lerp(wy - 2.30f, wy - 0.48f, m_smoothstep(-4.5f, 0.0f, bankDist));
            h = m_minf(h, bedY);
        } else if (bankDist < 1.5f) {
            float tShore = m_smoothstep(0.0f, 1.5f, bankDist);
            float target = m_lerp(wy - 0.48f, wy + 0.48f, tShore);
            h = target;
        } else {
            float bankProfile = wy + 0.48f + m_smoothstep(1.5f, 32.0f, bankDist) * 5.0f;
            float pull = (1.0f - m_smoothstep(1.5f, 32.0f, bankDist)) * 0.92f;
            float pulled = m_lerp(h, m_minf(h, bankProfile), pull);
            h = m_maxf(pulled, wy + 0.44f);
        }
    }

    // Carve both terminal river lakes so the river empties organically into broad lakes (zero dead-end walls!)
    carveTerminalLakes(1u, x, z, h);

    // Carve smooth continuous Saffranskällan geothermal oasis (3.0m bed under 5.25m water, gently sloped shores)
    float dMarsh = m_sqrtf((x + 132.0f) * (x + 132.0f) + (z - 122.0f) * (z - 122.0f));
    if (dMarsh < 44.0f) {
        float t = 1.0f - m_smoothstep(12.0f, 44.0f, dMarsh);
        float target = m_lerp(3.0f, 5.1f, m_smoothstep(13.0f, 25.0f, dMarsh));
        h = m_lerp(h, m_minf(h, target), t * 0.96f);
    }

    // Carve smooth continuous Gyllenfallet waterfall lagoon (7.3m bed under 10.6m water — never dry, rounded outer rim)
    float dLag = m_sqrtf((x + 178.0f) * (x + 178.0f) + (z + 158.0f) * (z + 158.0f));
    if (dLag < 42.0f) {
        float t = 1.0f - m_smoothstep(12.0f, 42.0f, dLag);
        float target = m_lerp(7.3f, 10.4f, m_smoothstep(14.0f, 25.0f, dLag));
        h = m_lerp(h, m_minf(h, target), t * 0.98f);
    }

    // Carve upper spring pool ("Källsjön"), gentle spillway lip & concave rocky waterfall gorge
    carveWaterfallGorgeAndSpring(x, z, h);

    // Level bank approaches for Bärnstensfloden stone bridge
    {
        float brZ = 56.0f;
        float brX = riverCenterX(brZ);
        float deckEndY = riverWaterHeight(brZ) + 1.80f;
        applyBridgeApproach(x, z, h, brX, brZ, -0.12f, 8.8f * 1.35f, deckEndY);
    }

    // Walkable winding return cave floor along x in [272 .. 336] centered on z = -24 + caveLocalZ(x - 308)
    if (x > 268.0f && x < 344.0f) {
        float lx = x - 308.0f;
        float dzCave = m_fabsf(z - (-24.0f + caveLocalZ(lx)));
        if (dzCave < 14.0f) {
            float mx = m_smoothstep(268.0f, 284.0f, x) * (1.0f - m_smoothstep(328.0f, 344.0f, x));
            float mz = 1.0f - m_smoothstep(5.4f, 14.0f, dzCave);
            float floorY = 10.6f;
            h = m_lerp(h, floorY, mx * mz * 0.99f);
        }
    }

    float edgeDist = m_maxf(m_fabsf(x), m_fabsf(z));
    if (edgeDist > 530.0f) {
        h += m_smoothstep(530.0f, 625.0f, edgeDist) * 20.0f;
    }
    return h;
}

float terrainHeight(float x, float z) {
    if (g_activeRealm == 1u) return terrainHeightR1(x, z);

    // Low-frequency domain warp for unpredictable organic hills, valleys & mountain ridges
    float wx = x + (fbm2(x * 0.0085f + 3.1f, z * 0.0085f - 5.4f, 2) - 0.5f) * 32.0f;
    float wz = z + (fbm2(x * 0.0085f - 9.2f, z * 0.0085f + 2.7f, 2) - 0.5f) * 32.0f;

    // More rolling emerald hills ("mer kuperat") without making normal peaks overly tall
    float n1 = fbm2(wx * 0.0065f + 12.1f, wz * 0.0065f - 4.3f, 4);
    float n2 = fbm2(wx * 0.017f - 7.7f, wz * 0.017f + 19.2f, 3);
    float n3 = fbm2(x * 0.036f + 4.3f, z * 0.036f - 8.1f, 2);
    float h = 8.0f + n1 * 14.8f + (n2 - 0.5f) * 8.8f + (n3 - 0.5f) * 2.1f;

    // Solängskullen hero hilltop & soft organic valley knolls + expanded outer hills
    h += gaussianHill(x, z, 0.0f, 0.0f, 34.0f, 30.0f, 6.2f);
    h += gaussianHill(wx, wz, -42.0f, 48.0f, 28.0f, 26.0f, 5.2f);
    h += gaussianHill(wx, wz, -82.0f, -15.0f, 40.0f, 35.0f, 6.5f);
    h += gaussianHill(wx, wz, 96.0f, -135.0f, 50.0f, 44.0f, 5.8f);
    h += gaussianHill(wx, wz, -125.0f, -95.0f, 42.0f, 38.0f, 7.2f);
    h += gaussianHill(wx, wz, 156.0f, -224.0f, 44.0f, 38.0f, 16.0f);
    h += gaussianHill(wx, wz, 245.0f, -238.0f, 55.0f, 52.0f, 28.0f);
    h += gaussianHill(wx, wz, 295.0f,  150.0f, 54.0f, 46.0f, 14.5f);
    h += gaussianHill(wx, wz, -125.0f, 275.0f, 56.0f, 48.0f, 15.0f);
    h += gaussianHill(wx, wz, 345.0f, -120.0f, 52.0f, 44.0f, 16.0f);

    // Attenuate outer mountain ring behind the volcano so right peak stays EXACTLY half the height of Everest!
    float vMask = volcanoMaskAt(x, z);
    float mMask = baseMountainMask(x, z) * (1.0f - vMask * 0.98f);
    if (mMask > 0.001f) {
        float ridge = ridgeNoise2(wx * 0.0075f + 3.2f, wz * 0.0075f - 8.4f, 4);
        float detail = fbm2(wx * 0.028f, wz * 0.028f, 3);
        h += mMask * (13.0f + ridge * 38.0f + detail * 8.0f);
    }

    // Twin Peaks transformed:
    // - Left/South (-312, +4): Towering icy/snowy Mount Everest ("Everesttoppen", 106m)
    // - Right/North (-312, -52): Exact half-height smoking caldera Volcano FROM GROUND LEVEL (~60.5m rim)
    evalTwinPeaksAndCave(x, z, wx, wz, -312.0f, -308.0f, h);

    // Elevated perimeter peaks around entire rim (strictly below Everest's 106m!)
    evalRimHighlands(x, z, wx, wz, 0u, vMask, h);

    // Flanking western valley bluffs (moderate organic heights)
    h += gaussianHill(wx, wz, -115.0f,  66.0f, 36.0f, 28.0f, 19.0f);
    h += gaussianHill(wx, wz, -135.0f, -96.0f, 38.0f, 30.0f, 17.5f);

    if (h > 22.0f && h < 54.0f) {
        float terrace = m_sinf(h * 0.55f) * 0.50f;
        h += terrace * m_smoothstep(22.0f, 32.0f, h) * (1.0f - m_smoothstep(44.0f, 54.0f, h));
    }

    // Multi-lobed organic rounded granite bluff supporting upper spring pool ("Källsjön") feeding Silverfallet!
    float spWarp = (fbm2(x * 0.022f + 2.3f, z * 0.022f - 4.1f, 2) - 0.5f) * 14.0f;
    h += gaussianHill(x + spWarp, z - spWarp * 0.7f, -208.0f, -196.0f, 40.0f, 36.0f, 27.5f);
    h += gaussianHill(x + spWarp * 0.5f, z, -222.0f, -180.0f, 28.0f, 26.0f, 12.0f);
    h += gaussianHill(x, z + spWarp * 0.5f, -196.0f, -212.0f, 30.0f, 26.0f, 11.5f);
    h += gaussianHill(x, z,  248.0f,   12.0f, 34.0f, 48.0f, 22.0f); // Djupskymningsgruvan bluff

    // 3 wide open sunlit meadows for peaceful Valheim Forest Trolls (south field shifted clear of south terminal lake)
    applyOpenField(x, z, -32.0f,  295.0f, 40.0f, 15.2f, h);
    applyOpenField(x, z, 355.0f,   36.0f, 40.0f, 16.0f, h);
    applyOpenField(x, z,  48.0f, -290.0f, 38.0f, 15.6f, h);

    // Blend walkable switchback trail up Everesttoppen
    float trailD = 1e9f, trailY = 0.0f;
    if (everestTrailEval(x, z, trailD, trailY) && trailD < 11.0f) {
        float tb = (1.0f - m_smoothstep(2.4f, 11.0f, trailD)) * 0.72f;
        h = m_lerp(h, trailY, tb);
    }

    // Blend flat building/landmark pads & open-field updraft meadows BEFORE carving deep rivers and lakes
    for (int i = 0; i < kFlatSiteCountR0; ++i) {
        const FlatSite& fs = kFlatSitesR0[i];
        float dx = x - fs.x;
        float dz = z - fs.z;
        float d = m_sqrtf(dx * dx + dz * dz);
        if (d < fs.radius + fs.blend) {
            float t = 1.0f - m_smoothstep(fs.radius, fs.radius + fs.blend, d);
            h = m_lerp(h, fs.targetY, t);
        }
    }
    applyUpdraftPad(x, z, h, 0u);

    // Carve transparent winding river channel w/ wide, low, softly rounded meadow banks
    float wy = 0.0f, bankDist = 100.0f;
    isInRiver(x, z, wy, bankDist);
    if (bankDist < 32.0f) {
        if (bankDist <= 0.0f) {
            float bedY = m_lerp(wy - 2.30f, wy - 0.48f, m_smoothstep(-4.5f, 0.0f, bankDist));
            h = m_minf(h, bedY);
        } else if (bankDist < 1.5f) {
            float tShore = m_smoothstep(0.0f, 1.5f, bankDist);
            float target = m_lerp(wy - 0.48f, wy + 0.48f, tShore);
            h = target;
        } else {
            float bankProfile = wy + 0.48f + m_smoothstep(1.5f, 32.0f, bankDist) * 5.0f;
            float pull = (1.0f - m_smoothstep(1.5f, 32.0f, bankDist)) * 0.92f;
            float pulled = m_lerp(h, m_minf(h, bankProfile), pull);
            h = m_maxf(pulled, wy + 0.44f);
        }
    }

    // Carve both terminal river lakes so the river empties organically into broad lakes (zero dead-end walls!)
    carveTerminalLakes(0u, x, z, h);

    // Carve smooth continuous Smaragdträsket marsh pond basin (3.0m bed under 5.25m water, gently sloped shores)
    float dMarsh = m_sqrtf((x + 132.0f) * (x + 132.0f) + (z - 122.0f) * (z - 122.0f));
    if (dMarsh < 44.0f) {
        float t = 1.0f - m_smoothstep(12.0f, 44.0f, dMarsh);
        float target = m_lerp(3.0f, 5.1f, m_smoothstep(13.0f, 25.0f, dMarsh));
        h = m_lerp(h, m_minf(h, target), t * 0.96f);
    }

    // Carve smooth continuous Silverfallet waterfall lagoon (7.3m bed under 10.6m water — never dry, rounded outer rim)
    float dLag = m_sqrtf((x + 178.0f) * (x + 178.0f) + (z + 158.0f) * (z + 158.0f));
    if (dLag < 42.0f) {
        float t = 1.0f - m_smoothstep(12.0f, 42.0f, dLag);
        float target = m_lerp(7.3f, 10.4f, m_smoothstep(14.0f, 25.0f, dLag));
        h = m_lerp(h, m_minf(h, target), t * 0.98f);
    }

    // Carve upper spring pool ("Källsjön"), gentle spillway lip & concave rocky waterfall gorge
    carveWaterfallGorgeAndSpring(x, z, h);

    // Level bank approaches on BOTH sides of Spegelbäcken wood bridge & Trollbron stone bridge!
    {
        float brZ = 34.0f;
        float brX = riverCenterX(brZ);
        applyBridgeApproach(x, z, h, brX, brZ, 0.14f, 8.2f * 1.25f, riverWaterHeight(brZ) + 0.85f);

        float tbZ = -218.0f;
        float tbX = riverCenterX(tbZ);
        applyBridgeApproach(x, z, h, tbX, tbZ, 0.14f, 8.8f * 1.40f, riverWaterHeight(tbZ) + 1.85f);
    }

    // Walkable winding cave floor between Everesttoppen & Vulkanen (Tvillinggrottan)
    if (x < -268.0f && x > -344.0f) {
        float lx = x + 308.0f;
        float dzCave = m_fabsf(z - (-24.0f + caveLocalZ(lx)));
        if (dzCave < 14.0f) {
            float mx = m_smoothstep(-268.0f, -284.0f, x) * (1.0f - m_smoothstep(-328.0f, -344.0f, x));
            float mz = 1.0f - m_smoothstep(5.4f, 14.0f, dzCave);
            float floorY = 10.6f;
            h = m_lerp(h, floorY, mx * mz * 0.99f);
        }
    }

    float edgeDist = m_maxf(m_fabsf(x), m_fabsf(z));
    if (edgeDist > 530.0f) {
        h += m_smoothstep(530.0f, 625.0f, edgeDist) * 20.0f;
    }

    return h;
}

float trailMask(float x, float z) {
    float mask = 0.0f;
    float edgeRough = (fbm2(x * 0.11f + 3.7f, z * 0.11f - 2.3f, 2) - 0.5f) * 0.68f;
    if (g_activeRealm == 1u) {
        // Golden highway sweeping west from the Glöddalen cave exit toward Saffransslätten & Soltemplet
        if (x < 306.0f && x > -172.0f) {
            float tz = mainTrailZ(1u, x);
            float d = m_fabsf(z - tz) + edgeRough;
            float w = 3.4f + 0.6f * m_sinf(x * 0.055f);
            float fadeEnd = (1.0f - m_smoothstep(-142.0f, -172.0f, x)) * m_smoothstep(306.0f, 286.0f, x);
            mask = smaxTrail(mask, (1.0f - m_smoothstep(w * 0.36f, w * 1.12f, d)) * fadeEnd);
        }
        // Continuous curved approach across Bärnstensfloden stone bridge (z=56) peeling gently from highway
        {
            float brZ = 56.0f;
            float brX = riverCenterX(brZ);
            float jX = brX + 26.0f;
            float jZ = mainTrailZ(1u, jX);
            const Vec2 kR1Bridge[] = {
                {jX, jZ},
                {brX + 22.0f, m_lerp(jZ, brZ, 0.58f)},
                {brX + 16.0f, brZ},
                {brX - 18.0f, brZ},
                {brX - 30.0f, brZ + 2.0f}
            };
            mask = smaxTrail(mask, evalSmoothTrail(x, z, kR1Bridge, 5, 3.0f, true));
        }
        // 3 smooth tangent-aligned Y-fork trails to secluded forest cottages in Glöddalen
        {
            const Vec2 kR1B0[] = {{-120.0f, mainTrailZ(1u, -120.0f)}, {-156.0f, -56.0f}, {-196.0f, -124.0f}, {-224.0f, -176.0f}};
            const Vec2 kR1B1[] = {{-148.0f, mainTrailZ(1u, -148.0f)}, {-188.0f,  26.0f}, {-230.0f,   94.0f}, {-262.0f,  146.0f}};
            const Vec2 kR1B2[] = {{  46.0f, 56.0f},                    {  88.0f,  84.0f}, { 138.0f,  142.0f}, { 178.0f,  188.0f}};
            mask = smaxTrail(mask, evalSmoothTrail(x, z, kR1B0, 4, 2.9f));
            mask = smaxTrail(mask, evalSmoothTrail(x, z, kR1B1, 4, 2.9f));
            mask = smaxTrail(mask, evalSmoothTrail(x, z, kR1B2, 4, 2.9f));
        }
        return m_clampf(mask, 0.0f, 1.0f);
    }

    // Main winding sunlit trail heading west from Solängskullen all the way to Tvillinggrottan entrance!
    if (x < 6.0f && x > -296.0f) {
        float tz = mainTrailZ(0u, x);
        float d = m_fabsf(z - tz) + edgeRough;
        float w = 3.2f + 0.7f * m_sinf(x * 0.06f);
        float fadeEnd = (1.0f - m_smoothstep(-288.0f, -296.0f, x)) * m_smoothstep(6.0f, -6.0f, x);
        mask = smaxTrail(mask, (1.0f - m_smoothstep(w * 0.36f, w * 1.12f, d)) * fadeEnd);
    }
    // Single continuous curving spline from Solängskullen smoothly across Spegelbäcken wood bridge (z=34)
    {
        float brZ = 34.0f;
        float brX = riverCenterX(brZ);
        const Vec2 kR0Bridge[] = {
            {-2.0f, mainTrailZ(0u, -2.0f)},
            {brX - 24.0f, 24.0f},
            {brX - 16.0f, brZ},
            {brX + 16.0f, brZ},
            {brX + 32.0f, brZ + 2.0f}
        };
        mask = smaxTrail(mask, evalSmoothTrail(x, z, kR0Bridge, 5, 3.0f, true));
    }
    // Smooth Y-fork curving north-west to Vindbrunnens Gård (-54, -64)
    {
        const Vec2 kR0Vind[] = {{-22.0f, mainTrailZ(0u, -22.0f)}, {-32.0f, -26.0f}, {-44.0f, -48.0f}, {-52.0f, -62.0f}};
        mask = smaxTrail(mask, evalSmoothTrail(x, z, kR0Vind, 4, 2.7f));
    }
    // 5 smooth Y-fork branch trails connecting main highway / eastern approach to secluded forest cottages!
    {
        const Vec2 kR0B0[] = {{-56.0f, mainTrailZ(0u, -56.0f)},   {-62.0f,  26.0f}, {-72.0f,  84.0f}, {-82.0f, 134.0f}};
        const Vec2 kR0B1[] = {{-118.0f, mainTrailZ(0u, -118.0f)}, {-128.0f,-48.0f}, {-146.0f,-104.0f}};
        const Vec2 kR0B2[] = {{ 62.0f, -48.0f},                   {124.0f, -68.0f}, {190.0f, -96.0f}, {248.0f, -118.0f}};
        const Vec2 kR0B3[] = {{ 48.0f,  34.0f},                   {106.0f,  68.0f}, {174.0f, 118.0f}, {238.0f,  166.0f}};
        const Vec2 kR0B4[] = {{-210.0f, mainTrailZ(0u, -210.0f)}, {-214.0f,-52.0f}, {-218.0f, -94.0f}};
        mask = smaxTrail(mask, evalSmoothTrail(x, z, kR0B0, 4, 2.9f));
        mask = smaxTrail(mask, evalSmoothTrail(x, z, kR0B1, 3, 2.9f));
        mask = smaxTrail(mask, evalSmoothTrail(x, z, kR0B2, 4, 2.9f));
        mask = smaxTrail(mask, evalSmoothTrail(x, z, kR0B3, 4, 2.9f));
        mask = smaxTrail(mask, evalSmoothTrail(x, z, kR0B4, 3, 2.9f));
    }
    // Smooth approach trail on BOTH sides of Trollbron stone bridge (z=-218)
    {
        float tbZ = -218.0f;
        float tbX = riverCenterX(tbZ);
        const Vec2 kR0TB[] = {{tbX - 28.0f, tbZ + 1.0f}, {tbX - 16.0f, tbZ}, {tbX + 16.0f, tbZ}, {tbX + 28.0f, tbZ - 1.0f}};
        mask = smaxTrail(mask, evalSmoothTrail(x, z, kR0TB, 4, 3.0f, true));
    }
    // Visible alpine switchback trail climbing Everesttoppen
    float trailD = 1e9f, trailY = 0.0f;
    if (everestTrailEval(x, z, trailD, trailY)) {
        mask = smaxTrail(mask, 1.0f - m_smoothstep(1.8f, 3.8f, trailD + edgeRough * 0.5f));
    }
    return m_clampf(mask, 0.0f, 1.0f);
}

Vec3 terrainNormal(float x, float z) {
    float e = 0.75f;
    float hl = terrainHeight(x - e, z);
    float hr = terrainHeight(x + e, z);
    float hd = terrainHeight(x, z - e);
    float hu = terrainHeight(x, z + e);
    return normalize({hl - hr, 2.0f * e, hd - hu});
}

float waterLevelAt(float x, float z, bool& outHasWater) {
    outHasWater = false;
    float wy = 0.0f, bankDist = 100.0f;
    if (isInRiver(x, z, wy, bankDist) && bankDist < 0.85f) {
        outHasWater = true;
        return wy;
    }
    float dMarsh = m_sqrtf((x + 132.0f) * (x + 132.0f) + (z - 122.0f) * (z - 122.0f));
    if (dMarsh < 23.0f) {
        outHasWater = true;
        return 5.25f;
    }
    float dLag = m_sqrtf((x + 178.0f) * (x + 178.0f) + (z + 158.0f) * (z + 158.0f));
    if (dLag < 23.5f) {
        outHasWater = true;
        return 10.6f;
    }
    float spWy = 36.2f;
    if (isInUpperSpring(x, z, spWy)) {
        outHasWater = true;
        return spWy;
    }
    for (int e = 0; e < 2; ++e) {
        float lx, lz, rx, rz, lwy;
        getRiverTerminalLake(g_activeRealm, e, lx, lz, rx, rz, lwy);
        if (evalTerminalLakeNormDist(x, z, lx, lz, rx, rz) <= 1.04f) {
            outHasWater = true;
            return lwy;
        }
    }
    return -100.0f;
}

BiomeSample sampleBiome(float x, float z) {
    BiomeSample b{};
    float h = terrainHeight(x, z);
    Vec3 n = terrainNormal(x, z);
    float slope = 1.0f - n.y;

    bool hasWater = false;
    float wl = waterLevelAt(x, z, hasWater);
    if (hasWater && h < wl + 0.1f) {
        b.waterDepth = wl - h;
        b.sand = 1.0f;
        return b;
    }

    float dMarsh = m_sqrtf((x + 132.0f) * (x + 132.0f) + (z - 122.0f) * (z - 122.0f));
    b.marsh = 1.0f - m_smoothstep(14.0f, 38.0f, dMarsh);

    // Organic breakup noise eliminates hard contour rings between mountain rock and meadow grass!
    float rN = (fbm2(x * 0.028f + 7.1f, z * 0.028f - 3.9f, 3) - 0.5f) * 0.22f;
    float fNoise = fbm2(x * 0.011f + 50.0f, z * 0.011f - 30.0f, 3);
    b.volcano = volcanoMaskAt(x, z);
    if (g_activeRealm == 1u) {
        float grove1 = 1.0f - m_smoothstep(18.0f, 75.0f, m_sqrtf((x + 85.0f)*(x + 85.0f) + (z + 95.0f)*(z + 95.0f)));
        float grove2 = 1.0f - m_smoothstep(18.0f, 75.0f, m_sqrtf((x - 118.0f)*(x - 118.0f) + (z + 128.0f)*(z + 128.0f)));
        b.forest = m_clampf(m_smoothstep(0.50f, 0.72f, fNoise) + grove1 * 0.85f + grove2 * 0.65f, 0.0f, 1.0f);
        float slopeRock = m_smoothstep(0.13f, 0.42f, slope + rN * 0.45f);
        float elevRock = m_smoothstep(26.0f, 54.0f, h + rN * 18.0f) * 0.85f;
        b.rock = m_clampf(m_maxf(slopeRock, elevRock), 0.0f, 1.0f);
        b.rock = m_maxf(b.rock, b.volcano * 0.96f);
    } else {
        float dimForest = 1.0f - m_smoothstep(18.0f, 75.0f, m_sqrtf((x + 188.0f)*(x + 188.0f) + (z - 22.0f)*(z - 22.0f)));
        float eastForest = 1.0f - m_smoothstep(18.0f, 75.0f, m_sqrtf((x - 120.0f)*(x - 120.0f) + (z + 90.0f)*(z + 90.0f)));
        b.forest = m_clampf(m_smoothstep(0.52f, 0.72f, fNoise) + dimForest * 0.85f + eastForest * 0.65f, 0.0f, 1.0f);

        float dSpawn = m_sqrtf(x * x + z * z);
        b.forest *= m_smoothstep(24.0f, 52.0f, dSpawn);

        float slopeRock = m_smoothstep(0.13f, 0.42f, slope + rN * 0.45f);
        float elevRock = m_smoothstep(28.0f, 58.0f, h + rN * 18.0f) * 0.85f;
        b.rock = m_clampf(m_maxf(slopeRock, elevRock), 0.0f, 1.0f);
        b.rock = m_maxf(b.rock, b.volcano * 0.96f);
    }
    // Force rugged wet cliff rock around waterfall escarpment & upper mountain spring rim (never bare grass!)
    {
        float dFall = m_sqrtf((x + 196.0f) * (x + 196.0f) + (z + 176.0f) * (z + 176.0f));
        if (dFall < 28.0f && h > 11.2f) {
            float cliffMask = (1.0f - m_smoothstep(16.0f, 28.0f, dFall)) * m_smoothstep(11.2f, 16.5f, h);
            b.rock = m_maxf(b.rock, cliffMask * 0.98f);
        }
    }

    // Symmetrical Mount Everest snow & icy summit glacier in BOTH realms so the Twin Peaks match!
    float evCx = twinPeakEverestCenterX();
    float dEv = m_sqrtf((x - evCx) * (x - evCx) + (z - 4.0f) * (z - 4.0f));
    float evMask = (1.0f - m_smoothstep(48.0f, 98.0f, dEv)) * m_smoothstep(-26.0f, -14.0f, z);
    float snowNoise = (fbm2(x * 0.04f, z * 0.04f, 2) - 0.5f) * 12.0f;
    float baseSnow = (g_activeRealm == 0u) ? m_smoothstep(58.0f, 76.0f, h) * (1.0f - m_smoothstep(0.32f, 0.55f, slope) * 0.4f) : 0.0f;
    b.snow = m_maxf(baseSnow, evMask * m_smoothstep(34.0f, 54.0f, h + snowNoise));
    float slopeIce = evMask * m_smoothstep(44.0f, 64.0f, h) * m_smoothstep(0.14f, 0.42f, slope);
    float summitGlacier = evMask * m_smoothstep(72.0f, 96.0f, h) * (0.55f + 0.45f * fbm2(x * 0.06f, z * 0.06f, 2));
    b.ice = m_clampf(m_maxf(slopeIce, summitGlacier), 0.0f, 1.0f);
    // Volcano stays completely snow- and ice-free in both realms!
    b.snow *= (1.0f - b.volcano);
    b.ice *= (1.0f - b.volcano);

    float wy = 0.0f, bankDist = 100.0f;
    isInRiver(x, z, wy, bankDist);
    if (bankDist < 3.6f) {
        b.sand = m_maxf(b.sand, 1.0f - m_smoothstep(-0.2f, 3.6f, bankDist));
    }

    b.meadow = m_clampf(1.0f - b.rock * 0.9f - b.sand * 0.8f - b.marsh * 0.7f - b.forest * 0.45f - b.snow * 0.9f - b.volcano * 0.95f, 0.0f, 1.0f);
    return b;
}

bool isNearWaterSource(const WorldData& world, float x, float z, bool& outIsWell) {
    outIsWell = false;
    for (uint32_t i = 0; i < world.wellCount; ++i) {
        float dx = x - world.wells[i].pos.x;
        float dz = z - world.wells[i].pos.z;
        if (dx * dx + dz * dz < 4.5f * 4.5f) {
            outIsWell = true;
            return true;
        }
    }
    float wy = 0.0f, bankDist = 100.0f;
    if (isInRiver(x, z, wy, bankDist) && bankDist < 4.5f) return true;
    float dLag = m_sqrtf((x + 178.0f) * (x + 178.0f) + (z + 158.0f) * (z + 158.0f));
    if (dLag < 19.5f) return true;
    float dMarsh = m_sqrtf((x + 132.0f) * (x + 132.0f) + (z - 122.0f) * (z - 122.0f));
    if (dMarsh < 22.0f) return true;
    for (int e = 0; e < 2; ++e) {
        float lx, lz, rx, rz, lwy;
        getRiverTerminalLake(g_activeRealm, e, lx, lz, rx, rz, lwy);
        if (evalTerminalLakeNormDist(x, z, lx, lz, rx, rz) <= 1.12f) return true;
    }
    return false;
}

float fastGrassDensityAt(float x, float z, float h, float ny) {
    if (m_fabsf(x) > 520.0f || m_fabsf(z) > 520.0f) return 0.0f;
    float edgeN = (fbm2(x * 0.032f + 1.4f, z * 0.032f - 5.2f, 2) - 0.5f) * 0.14f;
    float d = 1.0f - m_smoothstep(26.0f, 46.0f, h + edgeN * 36.0f);
    if (d <= 0.01f) return 0.0f;

    bool hasWater = false;
    float wl = waterLevelAt(x, z, hasWater);
    if (hasWater) {
        if (h < wl + 0.15f) return 0.0f;
        d *= m_smoothstep(wl + 0.15f, wl + 0.95f, h);
    }

    d *= m_smoothstep(0.68f, 0.90f, ny + edgeN * 0.6f);
    if (d <= 0.01f) return 0.0f;
    d *= (1.0f - m_smoothstep(0.14f, 0.56f, trailMask(x, z)));
    if (d <= 0.01f) return 0.0f;

    if (g_activeRealm == 0u) {
        d *= (1.0f - m_smoothstep(0.15f, 0.55f, volcanoMaskAt(x, z)));
        for (int i = 1; i < kFlatSiteCountR0; ++i) {
            if (i == 6 || i == 7 || i == 11) continue;
            float dx = x - kFlatSitesR0[i].x;
            float dz = z - kFlatSitesR0[i].z;
            float dist = m_sqrtf(dx * dx + dz * dz);
            if (dist < 8.8f) d *= m_smoothstep(5.0f, 8.8f, dist);
        }
    } else {
        for (int i = 0; i < kFlatSiteCountR1; ++i) {
            if (i == 4 || i == 6) continue;
            float dx = x - kFlatSitesR1[i].x;
            float dz = z - kFlatSitesR1[i].z;
            float dist = m_sqrtf(dx * dx + dz * dz);
            if (dist < 8.8f) d *= m_smoothstep(5.0f, 8.8f, dist);
        }
    }
    return m_clampf(d, 0.0f, 1.0f);
}

float grassDensityAt(float x, float z) {
    if (m_fabsf(x) > 520.0f || m_fabsf(z) > 520.0f) return 0.0f;
    float h = terrainHeight(x, z);
    float ny = terrainNormal(x, z).y;
    return fastGrassDensityAt(x, z, h, ny);
}

float grassHeightScaleAt(float x, float z) {
    float boost = 0.0f;
    if (g_activeRealm == 1u) {
        static const float kZonesR1[3][3] = { {72.0f, -16.0f, 42.0f}, {-64.0f, -76.0f, 38.0f}, {-14.0f, 72.0f, 36.0f} };
        for (int i = 0; i < 3; ++i) {
            float dx = x - kZonesR1[i][0], dz = z - kZonesR1[i][1];
            float d = m_sqrtf(dx * dx + dz * dz);
            boost = m_maxf(boost, (1.0f - m_smoothstep(kZonesR1[i][2] * 0.45f, kZonesR1[i][2], d)) * 0.68f);
        }
    } else {
        static const float kZonesR0[4][3] = { {-58.0f, 18.0f, 38.0f}, {74.0f, 12.0f, 34.0f}, {28.0f, -96.0f, 36.0f}, {-92.0f, 94.0f, 32.0f} };
        for (int i = 0; i < 4; ++i) {
            float dx = x - kZonesR0[i][0], dz = z - kZonesR0[i][1];
            float d = m_sqrtf(dx * dx + dz * dz);
            boost = m_maxf(boost, (1.0f - m_smoothstep(kZonesR0[i][2] * 0.45f, kZonesR0[i][2], d)) * 0.72f);
        }
    }
    float pn = fbm2(x * 0.018f + 4.1f, z * 0.018f - 2.3f, 2);
    boost = m_maxf(boost, m_smoothstep(0.56f, 0.78f, pn) * 0.48f);
    return 1.0f + boost;
}

float bridgeDeckHeightAt(const WorldData& world, float x, float z, float refY) {
    float bestY = -1e9f;
    for (uint32_t i = 0; i < world.buildingCount; ++i) {
        const Building& b = world.buildings[i];
        if (b.kind != BLD_BRIDGE_WOOD && b.kind != BLD_BRIDGE_STONE) continue;
        float dx = x - b.pos.x;
        float dz = z - b.pos.z;
        float sa, ca; m_sincosf(b.yaw, sa, ca);
        float lx = dx * ca - dz * sa;
        float lz = dx * sa + dz * ca;
        float halfLen = bridgeHalfSpanLocal(b.kind) * b.scale;
        float deckHalfZ = bridgeDeckHalfZLocal(b.kind) * b.scale;
        float railZ = bridgeRailCenterZLocal(b.kind) * b.scale;
        float railHT = bridgeRailHalfThickLocal(b.kind) * b.scale;
        if (m_fabsf(lx) <= halfLen + 0.45f) {
            float u = m_clampf(lx / halfLen, -1.0f, 1.0f);
            float deckY = b.pos.y + bridgeDeckTopYLocal(b.kind, u) * b.scale;
            float railTopY = b.pos.y + bridgeRailTopYLocal(b.kind, u) * b.scale;
            if (m_fabsf(m_fabsf(lz) - railZ) <= railHT + 0.28f && refY >= railTopY - 0.36f) {
                bestY = m_maxf(bestY, railTopY);
            } else if (m_fabsf(lz) <= deckHalfZ + 0.12f) {
                bestY = m_maxf(bestY, deckY);
            }
        }
    }
    return bestY;
}

bool isValidYetiSpot(float x, float z) {
    if (m_fabsf(x) > 485.0f || m_fabsf(z) > 465.0f) return false;
    bool hasW = false;
    waterLevelAt(x, z, hasW);
    if (hasW) return false;
    float y = terrainHeight(x, z);
    if (y < 28.0f || y > 74.0f) return false;
    float cx = (g_activeRealm == 1u) ? 312.0f : -312.0f;
    float dxV = x - cx, dzV = z + 52.0f;
    if (dxV * dxV + dzV * dzV < 28.0f * 28.0f) return false;
    float dxE = x - cx, dzE = z - 4.0f;
    if (dxE * dxE + dzE * dzE < 28.0f * 28.0f) return false;
    return true;
}

float dockDeckHeightAt(const WorldData& world, float x, float z) {
    float bestY = -1e9f;
    for (uint32_t i = 0; i < world.dockCount; ++i) {
        const FishingDock& d = world.docks[i];
        float dx = x - d.pos.x;
        float dz = z - d.pos.z;
        float s, c; m_sincosf(d.yaw, s, c);
        float lx = dx * c - dz * s;
        float lz = dx * s + dz * c;
        if (lx >= -2.65f && lx <= 6.75f && m_fabsf(lz) <= 1.50f) {
            if (lx < -0.45f) {
                float t = m_clampf((lx - (-2.65f)) / 2.20f, 0.0f, 1.0f);
                bestY = m_maxf(bestY, d.pos.y + m_lerp(-0.15f, 0.52f, t));
            } else {
                bestY = m_maxf(bestY, d.pos.y + 0.52f);
            }
        }
    }
    return bestY;
}

float rockTopHeightAt(const WorldData& world, float x, float z, float curY) {
    float bestTop = -1e9f;
    for (uint32_t i = 0; i < world.rockCount; ++i) {
        const Rock& r = world.rocks[i];
        float dx = x - r.pos.x;
        float dz = z - r.pos.z;
        float maxR = m_maxf(r.sx, r.sz) * 1.25f;
        if (m_fabsf(dx) > maxR || m_fabsf(dz) > maxR) continue;
        float ca, sa; m_sincosf(-r.yaw, sa, ca);
        float lx = dx * ca - dz * sa;
        float lz = dx * sa + dz * ca;
        float rx = m_maxf(0.25f, r.sx * 0.92f);
        float rz = m_maxf(0.25f, r.sz * 0.92f);
        float e2 = (lx * lx) / (rx * rx) + (lz * lz) / (rz * rz);
        if (e2 < 1.0f) {
            float topY = r.pos.y + r.sy * 1.10f;
            if (curY >= topY - 0.42f && topY > bestTop) {
                bestTop = topY;
            }
        }
    }
    return bestTop;
}

bool isGrassAllowed(float x, float z) {
    return grassDensityAt(x, z) > 0.08f;
}

float getCutFactor(const WorldData& world, float x, float z) {
    int gx = static_cast<int>((x + CUT_WORLD_SPAN * 0.5f) / CUT_CELL_SIZE);
    int gz = static_cast<int>((z + CUT_WORLD_SPAN * 0.5f) / CUT_CELL_SIZE);
    if (gx < 0 || gz < 0 || gx >= CUT_GRID_RES || gz >= CUT_GRID_RES) return 0.0f;
    return world.cutGrid[gz * CUT_GRID_RES + gx] ? 1.0f : 0.0f;
}

void cutGrassCone(WorldData& world, const Vec3& origin, const Vec3& forward, float radius, float cosHalfAngle, uint32_t& outCutCells) {
    outCutCells = 0;
    Vec2 fwd{forward.x, forward.z};
    float fl = fwd.len();
    if (fl > 1e-4f) { fwd.x /= fl; fwd.y /= fl; }
    else { fwd = {0.0f, -1.0f}; }

    int minX = m_clampi(static_cast<int>((origin.x - radius + CUT_WORLD_SPAN * 0.5f) / CUT_CELL_SIZE), 0, CUT_GRID_RES - 1);
    int maxX = m_clampi(static_cast<int>((origin.x + radius + CUT_WORLD_SPAN * 0.5f) / CUT_CELL_SIZE), 0, CUT_GRID_RES - 1);
    int minZ = m_clampi(static_cast<int>((origin.z - radius + CUT_WORLD_SPAN * 0.5f) / CUT_CELL_SIZE), 0, CUT_GRID_RES - 1);
    int maxZ = m_clampi(static_cast<int>((origin.z + radius + CUT_WORLD_SPAN * 0.5f) / CUT_CELL_SIZE), 0, CUT_GRID_RES - 1);

    for (int gz = minZ; gz <= maxZ; ++gz) {
        float cz = (gz + 0.5f) * CUT_CELL_SIZE - CUT_WORLD_SPAN * 0.5f;
        for (int gx = minX; gx <= maxX; ++gx) {
            float cx = (gx + 0.5f) * CUT_CELL_SIZE - CUT_WORLD_SPAN * 0.5f;
            float dx = cx - origin.x;
            float dz = cz - origin.z;
            float d = m_sqrtf(dx * dx + dz * dz);
            if (d > radius) continue;
            if (d > 0.6f) {
                float dp = (dx * fwd.x + dz * fwd.y) / d;
                if (dp < cosHalfAngle) continue;
            }
            if (!isGrassAllowed(cx, cz)) continue;
            uint8_t& cell = world.cutGrid[gz * CUT_GRID_RES + gx];
            if (cell == 0) {
                cell = 1;
                ++outCutCells;
            }
        }
    }
    if (outCutCells > 0) ++world.cutGridVersion;
}

void populateWorld(WorldData& world) {
    memset(world.cutGrid, 0, sizeof(world.cutGrid));
    ++world.cutGridVersion;
    world.zoneCount = 0;
    world.buildingCount = 0;
    world.wellCount = 0;
    world.treeCount = 0;
    world.rockCount = 0;
    world.chestCount = 0;
    world.pickupCount = 0;
    world.animalCount = 0;
    world.npcCount = 0;
    world.waterBodyCount = 0;
    world.updraftCount = 0;
    world.dockCount = 0;
    world.seaweedCount = 0;
    world.shorePropCount = 0;
    world.realm = g_activeRealm;

    Rng rng;
    rng.seed(g_activeRealm == 1u ? 7774201u : 20261229u);

    auto addZone = [&](const char* name, const char* sub, float x, float z, float r, bool disc = false) {
        if (world.zoneCount >= MAX_DISCOVERY_ZONES) return;
        world.zones[world.zoneCount++] = {name, sub, x, z, r, disc};
    };

    auto addBld = [&](BuildingKind k, float x, float z, float yaw, float scale, uint8_t var, uint8_t smoke, float collR, float yOff = 0.0f) {
        if (world.buildingCount >= MAX_BUILDINGS) return;
        float y = terrainHeight(x, z) + yOff;
        world.buildings[world.buildingCount++] = {k, {x, y, z}, yaw, scale, var, smoke, collR + 2.0f, collR};
    };

    auto addVikingStoneCircle = [&](float cx, float cz, float radius, int count, float startAng,
                                    bool skipArch, float archX, float archZ,
                                    bool skipChest, float chestX, float chestZ) {
        for (int i = 0; i < count; ++i) {
            float ang = startAng + (static_cast<float>(i) / count) * TWO_PI + rng.range(-0.14f, 0.14f);
            float rad = radius + rng.range(-0.45f, 0.45f);
            float sx = cx + m_cosf(ang) * rad;
            float sz = cz + m_sinf(ang) * rad;
            bool hasW = false;
            waterLevelAt(sx, sz, hasW);
            if (hasW) continue;
            if (skipArch) {
                float dax = sx - archX, daz = sz - archZ;
                if (dax * dax + daz * daz < 4.2f * 4.2f) continue;
            }
            if (skipChest) {
                float dcx = sx - chestX, dcz = sz - chestZ;
                if (dcx * dcx + dcz * dcz < 2.6f * 2.6f) continue;
            }
            // Rotate inward so carved glowing crimson runes face into the sacred circle
            float yaw = m_atan2f(cx - sx, cz - sz);
            if ((i & 1) == 0) {
                addBld(BLD_VIKING_MENHIR, sx, sz, yaw, rng.range(0.90f, 1.24f), static_cast<uint8_t>(i & 1), 0, 0.85f, -0.35f);
            } else {
                addBld(BLD_RUIN_PILLAR, sx, sz, yaw, rng.range(0.92f, 1.14f), static_cast<uint8_t>(i & 1), 0, 0.85f, -0.25f);
            }
        }
    };

    auto addDockAim = [&](float shoreX, float shoreZ, float aimX, float aimZ, float waterY) {
        if (world.dockCount >= MAX_DOCKS || world.buildingCount >= MAX_BUILDINGS) return;
        float dx = aimX - shoreX;
        float dz = aimZ - shoreZ;
        float yaw = m_atan2f(-dz, dx);
        float s, c; m_sincosf(yaw, s, c);
        Vec3 wDir = {c, 0.0f, -s};
        Vec3 lat = {s, 0.0f, c};
        Vec3 pos = {shoreX, waterY + 0.08f, shoreZ};
        Vec3 rodPos = {shoreX + wDir.x * 5.8f, pos.y + 0.58f, shoreZ + wDir.z * 5.8f};
        world.docks[world.dockCount++] = {pos, yaw, rodPos, wDir};
        world.buildings[world.buildingCount++] = {BLD_FISHING_DOCK, pos, yaw, 1.0f, 0, 0, 3.2f, 0.0f};
        addBld(BLD_LANTERN_POST, shoreX - wDir.x * 1.4f + lat.x * 2.15f, shoreZ - wDir.z * 1.4f + lat.z * 2.15f, yaw, 1.05f, 0, 0, 0.35f);
    };

    auto populateSeaweeds = [&]() {
        auto tryAddWeed = [&](float wx, float wz) {
            if (world.seaweedCount >= MAX_SEAWEED) return;
            bool hasW = false;
            float wl = waterLevelAt(wx, wz, hasW);
            float bedY = terrainHeight(wx, wz);
            if (!hasW || bedY > wl - 0.45f) return;
            float maxScale = m_clampf((wl - bedY - 0.2f) * 0.65f, 0.45f, 1.35f);
            world.seaweeds[world.seaweedCount++] = {{wx, bedY - 0.06f, wz}, rng.range(0.0f, TWO_PI), rng.range(0.55f, maxScale)};
        };
        // Foreground seaweed in front of every fishing dock
        for (uint32_t d = 0; d < world.dockCount; ++d) {
            const FishingDock& dk = world.docks[d];
            Vec3 lat = {-dk.waterDir.z, 0.0f, dk.waterDir.x};
            for (int k = 0; k < 6; ++k) {
                float fwd = rng.range(6.8f, 13.5f);
                float side = rng.range(-4.5f, 4.5f);
                tryAddWeed(dk.pos.x + dk.waterDir.x * fwd + lat.x * side, dk.pos.z + dk.waterDir.z * fwd + lat.z * side);
            }
        }
        // Winding river bed
        for (int i = 0; i < 120 && world.seaweedCount < 90; ++i) {
            float z = rng.range(-235.0f, 195.0f);
            float hw = riverHalfWidth(z);
            float x = riverCenterX(z) + rng.range(-hw * 0.80f, hw * 0.80f);
            tryAddWeed(x, z);
        }
        // Marsh pond bed
        for (int i = 0; i < 80 && world.seaweedCount < 125; ++i) {
            float ang = rng.range(0.0f, TWO_PI);
            float rad = rng.range(2.5f, 18.0f);
            tryAddWeed(-132.0f + m_cosf(ang) * rad, 122.0f + m_sinf(ang) * rad);
        }
        // Waterfall lagoon bed
        for (int i = 0; i < 80 && world.seaweedCount < 156; ++i) {
            float ang = rng.range(0.0f, TWO_PI);
            float rad = rng.range(3.0f, 17.5f);
            tryAddWeed(-178.0f + m_cosf(ang) * rad, -158.0f + m_sinf(ang) * rad);
        }
    };

    auto addWell = [&](float x, float z) {
        float y = terrainHeight(x, z);
        if (world.wellCount < MAX_WELLS) world.wells[world.wellCount++] = {{x, y, z}, 1.35f};
        addBld(BLD_WELL, x, z, 0.2f, 1.0f, 0, 0, 1.25f);
    };

    auto addTree = [&](TreeKind k, float x, float z, float s) {
        if (world.treeCount >= MAX_TREES) return;
        world.trees[world.treeCount++] = {k, {x, terrainHeight(x, z) - 0.15f, z}, rng.range(0.0f, TWO_PI), s, 2, 0, 0.0f, 0.0f, 0.0f};
    };

    auto addRock = [&](float x, float z, float sx, float sy, float sz, uint8_t var, float yaw = -1.0f) {
        if (world.rockCount >= MAX_ROCKS) return;
        float rClear = m_maxf(sx, sz) + 1.4f;
        if (trailMask(x, z) > 0.04f || trailMask(x + rClear, z) > 0.04f || trailMask(x - rClear, z) > 0.04f
            || trailMask(x, z + rClear) > 0.04f || trailMask(x, z - rClear) > 0.04f) return;
        float ry = yaw < 0.0f ? rng.range(0.0f, TWO_PI) : yaw;
        float pitch = rng.range(-0.22f, 0.22f);
        float roll = rng.range(-0.22f, 0.22f);
        world.rocks[world.rockCount++] = {{x, terrainHeight(x, z) - sy * 0.26f, z}, ry, sx, sy, sz, static_cast<uint8_t>(var % 5), pitch, roll};
    };

    auto addChest = [&](float x, float z, float yaw, bool buried, LootEntry l0, LootEntry l1 = {ITEM_NONE, COL_NONE, 0}, LootEntry l2 = {ITEM_NONE, COL_NONE, 0}, float scale = 1.0f, uint8_t goldSparkle = 0) {
        if (world.chestCount >= MAX_CHESTS) return;
        Chest c{};
        c.pos = {x, terrainHeight(x, z), z};
        c.yaw = yaw;
        c.state = buried ? CHEST_BURIED : CHEST_CLOSED;
        c.digProgress = buried ? 0.0f : 1.0f;
        c.lidAngle = 0.0f;
        c.loot[0] = l0; c.lootCount = 1;
        if (l1.kind != ITEM_NONE) c.loot[c.lootCount++] = l1;
        if (l2.kind != ITEM_NONE) c.loot[c.lootCount++] = l2;
        c.shimmerPhase = static_cast<uint8_t>(rng.rangeInt(0, 255));
        c.scale = scale;
        c.goldSparkle = goldSparkle;
        world.chests[world.chestCount++] = c;
    };

    auto addPickup = [&](ToolId t, float x, float z, float yaw) {
        if (world.pickupCount >= MAX_PICKUPS) return;
        world.pickups[world.pickupCount++] = {t, {x, terrainHeight(x, z), z}, yaw, false};
    };

    auto insideSolidBld = [&](float px, float pz, float pad) -> bool {
        for (uint32_t b = 0; b < world.buildingCount; ++b) {
            const Building& bld = world.buildings[b];
            if (bld.collRadius < 0.8f || bld.kind == BLD_CAVE_TUNNEL || bld.kind == BLD_FISHING_DOCK || bld.kind == BLD_RUIN_ARCH) continue;
            float dx = px - bld.pos.x, dz = pz - bld.pos.z;
            float mr = bld.collRadius + pad;
            if (dx * dx + dz * dz < mr * mr) return true;
        }
        return false;
    };

    auto scatterShoreProps = [&]() {
        auto tryAddShore = [&](uint8_t kind, float x, float z, float scale) -> bool {
            if (world.shorePropCount >= MAX_SHORE_PROPS) return false;
            if (m_fabsf(x) > WORLD_HALF - 18.0f || m_fabsf(z) > WORLD_HALF - 18.0f) return false;
            if (trailMask(x, z) > 0.14f) return false;
            if (bridgeDeckHeightAt(world, x, z, -1e6f) > -1e8f) return false;
            if (dockDeckHeightAt(world, x, z) > -1e8f) return false;
            for (uint32_t d = 0; d < world.dockCount; ++d) {
                const FishingDock& dk = world.docks[d];
                float dx0 = x - dk.pos.x, dz0 = z - dk.pos.z;
                if (dx0 * dx0 + dz0 * dz0 < 4.5f * 4.5f) return false;
                float rx = dk.pos.x + dk.waterDir.x * 4.0f;
                float rz = dk.pos.z + dk.waterDir.z * 4.0f;
                float dx1 = x - rx, dz1 = z - rz;
                if (dx1 * dx1 + dz1 * dz1 < 4.5f * 4.5f) return false;
                float bx = dk.pos.x - dk.waterDir.x * 2.5f;
                float bz = dk.pos.z - dk.waterDir.z * 2.5f;
                float dx2 = x - bx, dz2 = z - bz;
                if (dx2 * dx2 + dz2 * dz2 < 4.5f * 4.5f) return false;
            }
            if (insideSolidBld(x, z, 1.35f)) return false;
            float y = terrainHeight(x, z);
            if (kind == 0) {
                // Keep ferns just above waterline on banks
                bool hw = false;
                float wl = waterLevelAt(x, z, hw);
                if (hw && y < wl + 0.04f) return false;
            }
            // Also keep slight margin away from bridge abutments/approaches
            for (uint32_t b = 0; b < world.buildingCount; ++b) {
                const Building& bld = world.buildings[b];
                if (bld.kind != BLD_BRIDGE_WOOD && bld.kind != BLD_BRIDGE_STONE) continue;
                float dx = x - bld.pos.x, dz = z - bld.pos.z;
                if (dx * dx + dz * dz < 8.5f * 8.5f) return false;
            }
            float yOff = (kind == 0) ? -0.05f : -0.18f * scale;
            world.shoreProps[world.shorePropCount++] = {{x, y + yOff, z}, rng.range(0.0f, TWO_PI), scale, kind};
            return true;
        };

        // 1. Riverbanks (z = -245..220) — ferns (kind=0)
        for (int i = 0; i < 420 && world.shorePropCount < 210; ++i) {
            float z = rng.range(-245.0f, 220.0f);
            float side = (i & 1) ? 1.0f : -1.0f;
            float x = riverCenterX(z) + side * (riverHalfWidth(z) + rng.range(0.8f, 5.2f));
            tryAddShore(0, x, z, rng.range(0.75f, 1.55f));
        }
        // 2. Riverbanks — smooth mossy river boulders (kind=1)
        for (int i = 0; i < 360 && world.shorePropCount < 350; ++i) {
            float z = rng.range(-245.0f, 220.0f);
            float side = (i & 1) ? -1.0f : 1.0f;
            float x = riverCenterX(z) + side * (riverHalfWidth(z) + rng.range(-1.2f, 2.8f));
            tryAddShore(1, x, z, rng.range(0.55f, 1.35f));
        }
        // 3. Marsh pond ring (-132, 122)
        for (int i = 0; i < 120 && world.shorePropCount < 420; ++i) {
            float ang = rng.range(0.0f, TWO_PI);
            bool rock = (i % 3 == 0);
            float rad = rock ? rng.range(18.5f, 24.5f) : rng.range(20.5f, 27.5f);
            tryAddShore(rock ? 1 : 0, -132.0f + m_cosf(ang) * rad, 122.0f + m_sinf(ang) * rad,
                        rock ? rng.range(0.55f, 1.30f) : rng.range(0.80f, 1.55f));
        }
        // 4. Waterfall lagoon ring (-178, -158)
        for (int i = 0; i < 140 && world.shorePropCount < 490; ++i) {
            float ang = rng.range(0.0f, TWO_PI);
            bool rock = (i % 3 == 0);
            float rad = rock ? rng.range(18.5f, 25.0f) : rng.range(21.0f, 28.5f);
            tryAddShore(rock ? 1 : 0, -178.0f + m_cosf(ang) * rad, -158.0f + m_sinf(ang) * rad,
                        rock ? rng.range(0.60f, 1.35f) : rng.range(0.80f, 1.55f));
        }
        // 5. North & South Terminal River Lakes
        for (int e = 0; e < 2; ++e) {
            float lx, lz, rx, rz, lwy;
            getRiverTerminalLake(world.realm, e, lx, lz, rx, rz, lwy);
            int targetCap = (e == 0) ? 580 : 665;
            for (int i = 0; i < 160 && world.shorePropCount < static_cast<uint32_t>(targetCap); ++i) {
                float ang = rng.range(0.0f, TWO_PI);
                bool rock = (i % 3 == 0);
                float wob = 1.0f + 0.12f * m_sinf(3.0f * ang + 0.6f) + 0.07f * m_cosf(5.0f * ang - 0.9f);
                float radScale = wob * (rock ? rng.range(0.96f, 1.15f) : rng.range(1.06f, 1.24f));
                float px = lx + m_cosf(ang) * rx * radScale;
                float pz = lz + m_sinf(ang) * rz * radScale;
                tryAddShore(rock ? 1 : 0, px, pz,
                            rock ? rng.range(0.60f, 1.45f) : rng.range(0.85f, 1.60f));
            }
        }
        // 6. Nest every cottage naturally into surrounding woodland (trees, boulders, foundation ferns)
        for (uint32_t b = 0; b < world.buildingCount; ++b) {
            const Building& bld = world.buildings[b];
            if (bld.kind != BLD_COTTAGE && bld.kind != BLD_MILL_CABIN &&
                bld.kind != BLD_TROLL_COTTAGE && bld.kind != BLD_FOREST_COTTAGE_A &&
                bld.kind != BLD_FOREST_COTTAGE_B) continue;
            float rad = m_maxf(3.4f, bld.collRadius);
            Vec3 fwd{m_sinf(bld.yaw), 0.0f, m_cosf(bld.yaw)};
            // 5..6 lush ferns tucked tightly around cottage base & corners
            int ferns = 6;
            for (int f = 0; f < ferns && world.shorePropCount < MAX_SHORE_PROPS; ++f) {
                float ang = bld.yaw + PI * 0.35f + (static_cast<float>(f) / ferns) * (TWO_PI - PI * 0.70f) + rng.range(-0.18f, 0.18f);
                float fr = rad + rng.range(0.55f, 1.85f);
                float fx = bld.pos.x + m_sinf(ang) * fr;
                float fz = bld.pos.z + m_cosf(ang) * fr;
                bool hw = false;
                waterLevelAt(fx, fz, hw);
                if (hw || trailMask(fx, fz) > 0.14f) continue;
                if (bridgeDeckHeightAt(world, fx, fz, -1e6f) > -1e8f || dockDeckHeightAt(world, fx, fz) > -1e8f) continue;
                float fy = terrainHeight(fx, fz);
                world.shoreProps[world.shorePropCount++] = {{fx, fy - 0.05f, fz}, rng.range(0.0f, TWO_PI), rng.range(0.85f, 1.45f), 0};
            }
            // 2..3 mossy boulders framing side/back garden
            for (int k = 0; k < 2; ++k) {
                float side = (k == 0) ? -1.0f : 1.0f;
                float ang = bld.yaw + side * rng.range(1.15f, 2.35f);
                float rr = rad + rng.range(2.2f, 4.4f);
                float rx = bld.pos.x + m_sinf(ang) * rr;
                float rz = bld.pos.z + m_cosf(ang) * rr;
                bool hw = false;
                waterLevelAt(rx, rz, hw);
                if (hw || trailMask(rx, rz) > 0.12f) continue;
                addRock(rx, rz, rng.range(0.75f, 1.55f), rng.range(0.55f, 1.25f), rng.range(0.75f, 1.55f), static_cast<uint8_t>(rng.rangeInt(0, 4)));
            }
            // 4..5 woodland framing trees (clear of front doorway +/-42 deg, trails, and water)
            int treeWant = 5;
            for (int t = 0; t < treeWant && world.treeCount < MAX_TREES; ++t) {
                float ang = bld.yaw + 0.85f + static_cast<float>(t) * ((TWO_PI - 1.70f) / (treeWant - 1)) + rng.range(-0.22f, 0.22f);
                Vec3 dir{m_sinf(ang), 0.0f, m_cosf(ang)};
                if (dot(dir, fwd) > 0.74f) continue; // keep front doorway clear!
                float tr = rad + rng.range(4.8f, 11.2f);
                float tx = bld.pos.x + dir.x * tr;
                float tz = bld.pos.z + dir.z * tr;
                bool hw = false;
                waterLevelAt(tx, tz, hw);
                if (hw || trailMask(tx, tz) > 0.12f || insideSolidBld(tx, tz, 2.2f)) continue;
                float rPick = rng.range(0.0f, 1.0f);
                TreeKind tk = (rPick < 0.36f) ? TREE_ANCIENT_PINE : (rPick < 0.70f ? TREE_OAK : (rPick < 0.88f ? TREE_PINE : TREE_BIRCH));
                addTree(tk, tx, tz, rng.range(0.92f, 1.65f));
            }
        }
        // 7. Framing mossy cliff boulders around waterfall spillway lip, mid-cliff ledges & plunge rim
        static const float kWfRocks[8][5] = {
            {-199.5f, -169.5f, 2.4f, 2.2f, 2.1f},
            {-188.5f, -180.5f, 2.6f, 2.4f, 2.2f},
            {-193.5f, -165.0f, 2.2f, 2.8f, 2.0f},
            {-183.5f, -175.0f, 2.5f, 3.0f, 2.2f},
            {-187.5f, -159.5f, 2.1f, 2.2f, 1.9f},
            {-176.5f, -170.5f, 2.3f, 2.1f, 2.0f},
            {-196.0f, -178.0f, 1.8f, 1.5f, 1.6f},
            {-189.0f, -171.5f, 1.5f, 1.2f, 1.4f},
        };
        for (int r = 0; r < 8; ++r) {
            addRock(kWfRocks[r][0], kWfRocks[r][1], kWfRocks[r][2], kWfRocks[r][3], kWfRocks[r][4], static_cast<uint8_t>(r % 5));
        }
    };

    auto addNpc = [&](NpcKind k, const char* name, const char* greet, float x, float z, float yaw, uint8_t var, float patrolR = 0.0f, float moveSpd = 0.0f) {
        if (world.npcCount >= MAX_NPCS) return;
        float fx = x, fz = z, fy = terrainHeight(x, z);
        if (k == NPC_GIANT) {
            auto hasPatrolRoom = [&](float cx, float cz) -> bool {
                if (!isValidYetiSpot(cx, cz)) return false;
                int ok = 0;
                for (int a = 0; a < 8; ++a) {
                    float ang = a * (TWO_PI / 8.0f);
                    if (isValidYetiSpot(cx + m_cosf(ang) * 6.0f, cz + m_sinf(ang) * 6.0f)) ++ok;
                }
                return ok >= 4;
            };
            if (!hasPatrolRoom(fx, fz)) {
                bool found = false;
                for (float r = 2.0f; r <= 90.0f && !found; r += 4.0f) {
                    for (int a = 0; a < 24; ++a) {
                        float ang = a * (TWO_PI / 24.0f);
                        float cx = x + m_cosf(ang) * r;
                        float cz = z + m_sinf(ang) * r;
                        if (hasPatrolRoom(cx, cz)) {
                            fx = cx; fz = cz; found = true; break;
                        }
                    }
                }
            }
            fy = terrainHeight(fx, fz);
        } else {
            float dY = dockDeckHeightAt(world, fx, fz);
            float bY = bridgeDeckHeightAt(world, fx, fz, -1e6f);
            float deckY = m_maxf(dY, bY);
            if (deckY > -1e8f) {
                fy = deckY;
            } else {
                bool hasW = false;
                float wl = waterLevelAt(fx, fz, hasW);
                if (hasW || (hasW && fy < wl + 0.35f) || insideSolidBld(fx, fz, 0.7f)) {
                    bool found = false;
                    for (float r = 2.0f; r <= 32.0f && !found; r += 2.0f) {
                        for (int a = 0; a < 16; ++a) {
                            float ang = a * (TWO_PI / 16.0f);
                            float cx = x + m_cosf(ang) * r;
                            float cz = z + m_sinf(ang) * r;
                            bool cw = false;
                            waterLevelAt(cx, cz, cw);
                            if (!cw && !insideSolidBld(cx, cz, 0.7f)) {
                                fx = cx; fz = cz; fy = terrainHeight(cx, cz); found = true; break;
                            }
                        }
                    }
                } else {
                    fy = terrainHeight(fx, fz);
                }
            }
        }
        Vec3 hp{fx, fy, fz};
        world.npcs[world.npcCount++] = {k, name, greet, hp, yaw, yaw, 0.0f, rng.range(0.0f, TWO_PI), var, hp, 0.0f, patrolR, rng.range(0.0f, TWO_PI), moveSpd};
    };

    auto addNpcOnDock = [&](NpcKind k, const char* name, const char* greet, uint32_t dockIdx, float lx, float lz, uint8_t var) {
        if (world.npcCount >= MAX_NPCS || dockIdx >= world.dockCount) return;
        const FishingDock& dk = world.docks[dockIdx];
        Vec3 lat = {-dk.waterDir.z, 0.0f, dk.waterDir.x};
        float wx = dk.pos.x + dk.waterDir.x * lx + lat.x * lz;
        float wz = dk.pos.z + dk.waterDir.z * lx + lat.z * lz;
        float wy = dk.pos.y + 0.52f;
        float yaw = m_atan2f(dk.waterDir.x, dk.waterDir.z);
        Vec3 hp{wx, wy, wz};
        world.npcs[world.npcCount++] = {k, name, greet, hp, yaw, yaw, 0.0f, rng.range(0.0f, TWO_PI), var, hp, 0.0f, 0.0f, 0.0f, 0.0f};
    };

    auto addAnimal = [&](AnimalKind k, float x, float z, float wanderR, uint8_t var) {
        if (world.animalCount >= MAX_ANIMALS) return;
        float y = terrainHeight(x, z);
        if (k == ANIMAL_BUTTERFLY) y += rng.range(1.2f, 3.0f);
        bool hasW = false;
        float wl = waterLevelAt(x, z, hasW);
        if (k == ANIMAL_FROG && hasW) y = m_maxf(y, wl + 0.05f);
        world.animals[world.animalCount++] = {
            k, {x, y, z}, {x, y, z}, rng.range(0.0f, TWO_PI), 0.0f, rng.range(0.0f, TWO_PI),
            rng.range(0.5f, 3.5f), rng.range(0.0f, TWO_PI), 0.0f, wanderR, var, 0, false, false, 0.0f, 0.0f, false
        };
    };

    // Strict zero-rock-on-trail check (center + 4 compass offsets)
    auto onAnyTrail = [&](float x, float z, float rClear) -> bool {
        if (trailMask(x, z) > 0.04f) return true;
        if (trailMask(x + rClear, z) > 0.04f) return true;
        if (trailMask(x - rClear, z) > 0.04f) return true;
        if (trailMask(x, z + rClear) > 0.04f) return true;
        if (trailMask(x, z - rClear) > 0.04f) return true;
        return false;
    };

    auto plantDenseGrove = [&](float cx, float cz, float innerR, float outerR, int count) {
        int placed = 0, tries = 0;
        while (placed < count && tries < count * 10 && world.treeCount < MAX_TREES) {
            ++tries;
            float ang = rng.range(0.0f, TWO_PI);
            float rad = rng.range(innerR, outerR);
            float tx = cx + m_cosf(ang) * rad;
            float tz = cz + m_sinf(ang) * rad;
            if (trailMask(tx, tz) > 0.08f) continue;
            bool hasW = false; waterLevelAt(tx, tz, hasW);
            if (hasW) continue;
            float th = terrainHeight(tx, tz);
            if (th > 46.0f || terrainNormal(tx, tz).y < 0.72f) continue;
            bool overlap = false;
            for (uint32_t t = 0; t < world.treeCount; ++t) {
                float dx = tx - world.trees[t].pos.x, dz = tz - world.trees[t].pos.z;
                if (dx * dx + dz * dz < 3.6f * 3.6f) { overlap = true; break; }
            }
            if (overlap) continue;
            float rs = rng.next01();
            TreeKind tk = (rs < 0.36f) ? TREE_PINE : (rs < 0.64f ? TREE_ANCIENT_PINE : (rs < 0.84f ? TREE_OAK : TREE_BIRCH));
            float sc = (tk == TREE_ANCIENT_PINE) ? rng.range(1.24f, 2.02f) : rng.range(0.90f, 1.82f);
            addTree(tk, tx, tz, sc);
            ++placed;
        }
        // Add lush undergrowth bushes hugging cottage flanks & rear (leaving trail approach open!)
        int bushes = 0;
        for (int bt = 0; bt < 24 && bushes < 5 && world.buildingCount < MAX_BUILDINGS; ++bt) {
            float ang = rng.range(0.0f, TWO_PI);
            float rad = rng.range(6.8f, 11.4f);
            float bx = cx + m_cosf(ang) * rad;
            float bz = cz + m_sinf(ang) * rad;
            if (trailMask(bx, bz) > 0.08f) continue;
            bool hasW = false; waterLevelAt(bx, bz, hasW);
            if (hasW) continue;
            addBld(BLD_BUSH, bx, bz, rng.range(0.0f, TWO_PI), rng.range(0.95f, 1.45f), static_cast<uint8_t>(bushes & 1), 0, 0.0f);
            ++bushes;
        }
    };

    auto inOpenField = [&](uint32_t realm, float x, float z, float pad) -> bool {
        static const float kF0[3][3] = {{56.0f, 285.0f, 40.0f}, {355.0f, 36.0f, 40.0f}, {48.0f, -290.0f, 38.0f}};
        static const float kF1[3][3] = {{-345.0f, 62.0f, 40.0f}, {-45.0f, 290.0f, 38.0f}, {-85.0f, -285.0f, 38.0f}};
        const float (*tbl)[3] = (realm == 1u) ? kF1 : kF0;
        for (int i = 0; i < 3; ++i) {
            float dx = x - tbl[i][0], dz = z - tbl[i][1];
            float r = tbl[i][2] - pad;
            if (r > 0.0f && dx * dx + dz * dz < r * r) return true;
        }
        return false;
    };

    // ==================== REALM 1: GLÖDDALEN (RED & GOLD WORLD) ====================
    if (g_activeRealm == 1u) {
        addZone("Tvillinggrottans Utgång", "Återgången till den gröna dalen",        215.0f,  -24.0f, 28.0f, true);
        addZone("Saffransslätten",         "Böljande guldgula vidder",                95.0f,  -10.0f, 34.0f);
        addZone("Röda Klyftan",            "Terrakottafärgade klippor i solglöd",    -48.0f,   28.0f, 30.0f);
        addZone("Bärnstensfloden",         "Glittrande flod genom gyllene dalar",     30.0f,   56.0f, 28.0f);
        addZone("Gyllenfallet",            "Högt vattenfall i bärnstenssken",       -178.0f, -158.0f, 34.0f);
        addZone("Höstlunden",              "Karmosinröda och gyllene kronor",        -85.0f,  -95.0f, 36.0f);
        addZone("Soltemplet",              "Uråldriga valv badade i sol",           -162.0f,   18.0f, 32.0f);
        addZone("Karmosinbyn",             "Små stugor bland röda träd",             118.0f, -128.0f, 30.0f);
        addZone("Eldstenarna",             "Urberg av glödande sandsten",            148.0f,  112.0f, 30.0f);
        addZone("Solkungens Krön",         "Högsta utsiktspunkten i Glöddalen",     -238.0f, -110.0f, 34.0f);

        world.spawnPos = {215.0f, terrainHeight(215.0f, -24.0f), -24.0f};
        world.heroTreePos = {206.0f, terrainHeight(206.0f, -14.0f), -14.0f};
        world.waterfallTop = {-192.5f, 36.0f, -172.5f};
        world.waterfallBottom = {-179.0f, 10.6f, -159.0f};
        world.minePos = {308.0f, terrainHeight(308.0f, -24.0f), -24.0f};
        world.caveEntryPos = {308.0f, terrainHeight(308.0f, -24.0f), -24.0f};
        world.volcanoPos = {312.0f, terrainHeight(312.0f, -52.0f), -52.0f};
        world.everestSummit = {308.0f, terrainHeight(308.0f, 6.0f), 6.0f};

        // Return walk-through cave tunnel rotated PI so it faces West into Glöddalen
        world.buildings[world.buildingCount++] = {BLD_CAVE_TUNNEL, {308.0f, terrainHeight(308.0f, -24.0f), -24.0f}, PI, 1.0f, 1, 0, 12.0f, 0.0f};
        addBld(BLD_LANTERN_POST, 283.5f, -28.6f, 0.0f, 1.15f, 0, 0, 0.4f);
        addBld(BLD_LANTERN_POST, 283.5f, -19.4f, 0.0f, 1.15f, 0, 0, 0.4f);

        // Framing craggy cliff boulders flanking upper spring pool & waterfall lip
        addRock(-199.5f, -166.5f, 3.6f, 2.8f, 3.2f, 0, 0.6f);
        addRock(-186.5f, -179.5f, 3.8f, 3.0f, 3.4f, 2, 1.4f);
        addRock(-203.0f, -171.0f, 2.8f, 2.2f, 2.6f, 3, 2.1f);
        addRock(-191.0f, -183.0f, 3.0f, 2.4f, 2.8f, 4, 0.9f);

        world.waterBodies[world.waterBodyCount++] = {{-132.0f, 5.25f, 122.0f}, 24.0f, 22.0f, 5.25f, 0};
        world.waterBodies[world.waterBodyCount++] = {{-178.0f, 10.6f, -158.0f}, 24.5f, 21.5f, 10.6f, 1};

        // 2 Fishing Docks in Glöddalen aimed clearly into broad open water!
        {
            float dz = 92.0f;
            float rx = riverCenterX(dz);
            float hw = riverHalfWidth(dz);
            addDockAim(rx - hw - 0.5f, dz, riverCenterX(dz + 14.0f) + 1.5f, dz + 14.0f, riverWaterHeight(dz));
            addDockAim(-158.0f, -152.0f, -178.0f, -158.0f, 10.6f);
        }
        populateSeaweeds();

        // Buildings across Glöddalen (including mossy forest troll cottages!)
        addBld(BLD_COTTAGE, 114.0f, -132.0f, -0.5f, 1.05f, 1, 1, 4.2f);
        addBld(BLD_COTTAGE, 126.0f, -124.0f,  0.8f, 0.85f, 2, 1, 3.5f);
        addWell(120.0f, -122.0f);
        addBld(BLD_LANTERN_POST, 118.0f, -126.0f, 0.0f, 1.0f, 0, 0, 0.4f);

        addBld(BLD_COTTAGE, 98.0f, -16.0f, -1.2f, 1.0f, 1, 1, 4.0f);
        addWell(91.0f, -11.0f);
        addBld(BLD_MILL_CABIN, 42.0f, 62.0f, -1.1f, 1.15f, 1, 1, 4.6f);
        addBld(BLD_TROLL_COTTAGE, -98.0f, 114.0f, -1.5f, 0.96f, 1, 1, 3.8f);
        addBld(BLD_TROLL_COTTAGE, -145.0f, -142.0f, -2.1f, 1.02f, 1, 1, 4.0f);
        addBld(BLD_TROLL_COTTAGE, -88.0f, -98.0f, 0.9f, 1.0f, 1, 1, 4.0f);

        float brZ = 56.0f;
        float brX = riverCenterX(brZ);
        float brDeckEndY = riverWaterHeight(brZ) + 1.80f;
        world.buildings[world.buildingCount++] = {BLD_BRIDGE_STONE, {brX, brDeckEndY - 0.90f * 1.35f, brZ}, -0.12f, 1.35f, 0, 0, 4.0f, 0.0f};

        addBld(BLD_STONE_ARCH, -162.0f, 18.0f, 0.4f, 1.35f, 0, 0, 2.0f, -1.0f);
        // 4 flanking Viking monoliths framing Soltemplet megalithic archway
        addBld(BLD_VIKING_MENHIR, -172.0f, 12.0f, 0.9f, 1.28f, 0, 0, 0.9f, -0.35f);
        addBld(BLD_RUIN_PILLAR,   -168.0f, 14.0f, 0.5f, 1.15f, 0, 0, 0.9f, -0.25f);
        addBld(BLD_RUIN_PILLAR,   -156.0f, 24.0f, 2.6f, 1.15f, 1, 0, 0.9f, -0.25f);
        addBld(BLD_VIKING_MENHIR, -152.0f, 27.0f, 2.2f, 1.25f, 1, 0, 0.9f, -0.35f);

        addBld(BLD_RUIN_ARCH,  -48.0f, 28.0f, 0.7f, 1.25f, 0, 0, 1.4f);
        addVikingStoneCircle(-48.0f, 28.0f, 8.6f, 6, 0.15f, true, -48.0f, 28.0f, false, 0.0f, 0.0f);

        addBld(BLD_SHRINECAIRN, 148.0f, 112.0f, 0.1f, 1.4f, 1, 0, 1.6f);
        addVikingStoneCircle(148.0f, 112.0f, 9.4f, 7, 0.4f, false, 0.0f, 0.0f, false, 0.0f, 0.0f);

        addBld(BLD_SHRINECAIRN, -238.0f, -110.0f, 0.0f, 1.5f, 1, 0, 1.8f);
        addVikingStoneCircle(-238.0f, -110.0f, 8.2f, 5, 0.2f, false, 0.0f, 0.0f, false, 0.0f, 0.0f);

        // 3 warm golden-crimson updrafts on open plains with Grand Chests
        for (int s = 0; s < 3; ++s) {
            float ux = 0.0f, uz = 0.0f;
            getUpdraftSite(1u, s, ux, uz);
            world.updrafts[world.updraftCount++] = {{ux, terrainHeight(ux, uz), uz}, 5.5f, 58.0f};
            if (s == 0) addChest(ux, uz, 0.4f, false, {ITEM_CRYSTAL, COL_RED, 4},  {ITEM_JEWELRY, COL_GOLD, 3}, {ITEM_CRYSTAL, COL_GOLD, 4}, 1.72f, 1);
            else if (s == 1) addChest(ux, uz, 1.1f, false, {ITEM_JEWELRY, COL_GOLD, 4}, {ITEM_CRYSTAL, COL_RED, 4},  {ITEM_CURIO, COL_GOLD, 2},   1.72f, 1);
            else addChest(ux, uz, -0.6f, false, {ITEM_CRYSTAL, COL_GOLD, 5}, {ITEM_CRYSTAL, COL_RED, 3},  {ITEM_JEWELRY, COL_GOLD, 3}, 1.72f, 1);
        }

        // Additional red & gold treasure chests (24 total)
        for (int i = 0; i < 21; ++i) {
            float cx = rng.range(-230.0f, 230.0f);
            float cz = rng.range(-210.0f, 190.0f);
            bool hasW = false; waterLevelAt(cx, cz, hasW);
            if (hasW) cx += 24.0f;
            ColorId c1 = (i % 3 == 0) ? COL_GOLD : (i % 3 == 1 ? COL_RED : COL_BROWN);
            addChest(cx, cz, rng.range(0, TWO_PI), (i & 1) != 0,
                {static_cast<ItemKind>((i % 3 == 0) ? ITEM_JEWELRY : ITEM_CRYSTAL), c1, static_cast<uint8_t>(2 + (i % 3))},
                {ITEM_CRYSTAL, COL_GOLD, 2});
        }

        // Bushes
        for (int i = 0; i < 58; ++i) {
            float bx = rng.range(-240.0f, 240.0f);
            float bz = rng.range(-210.0f, 190.0f);
            if (trailMask(bx, bz) > 0.35f) continue;
            bool hasW = false; waterLevelAt(bx, bz, hasW);
            if (hasW || terrainHeight(bx, bz) > 36.0f) continue;
            addBld(BLD_BUSH, bx, bz, rng.range(0.0f, TWO_PI), rng.range(0.9f, 1.7f), static_cast<uint8_t>(i % 2), 0, 0.0f, -0.12f);
        }

        auto nearUpdraftOrBridgeR1 = [&](float x, float z, float uRad, float bRad) {
            for (uint32_t u = 0; u < world.updraftCount; ++u) {
                float dx = x - world.updrafts[u].pos.x, dz = z - world.updrafts[u].pos.z;
                if (dx * dx + dz * dz < uRad * uRad) return true;
            }
            for (uint32_t d = 0; d < world.dockCount; ++d) {
                const FishingDock& dk = world.docks[d];
                float dx = x - dk.pos.x, dz = z - dk.pos.z;
                float rx = x - (dk.pos.x - dk.waterDir.x * 2.5f), rz = z - (dk.pos.z - dk.waterDir.z * 2.5f);
                if (dx * dx + dz * dz < 8.5f * 8.5f || rx * rx + rz * rz < 8.5f * 8.5f) return true;
            }
            float dxB = x - brX, dzB = z - brZ;
            if (m_fabsf(dxB) < 22.0f && m_fabsf(dzB) < bRad) return true;
            return false;
        };

        // 3 Secluded dense-forest cottages in Glöddalen (connected via branch trails!)
        addBld(BLD_FOREST_COTTAGE_B, -224.0f, -182.0f, 0.8f, 1.02f, 0, 1, 4.6f);
        addBld(BLD_LANTERN_POST,     -219.5f, -177.5f, 0.4f, 1.0f, 0, 0, 0.4f);
        addBld(BLD_FOREST_COTTAGE_A, -264.0f,  152.0f, 2.2f, 1.05f, 1, 1, 5.2f);
        addBld(BLD_LANTERN_POST,     -259.0f,  147.0f, 0.0f, 1.0f, 0, 0, 0.4f);
        addBld(BLD_FOREST_COTTAGE_B,  182.0f,  194.0f, -2.4f, 1.00f, 2, 1, 4.6f);
        addBld(BLD_LANTERN_POST,      177.5f,  189.5f, 0.0f, 1.0f, 0, 0, 0.4f);

        // Varied craggy rocks (330) — STRICTLY zero rocks on any trail or open Troll/Dino meadow!
        int rockAttempts = 0;
        while (world.rockCount < 330 && rockAttempts < 1800) {
            ++rockAttempts;
            float x = rng.range(-470.0f, 305.0f);
            float z = rng.range(-435.0f, 435.0f);
            if (m_fabsf(x - 285.0f) < 28.0f && m_fabsf(z + 24.0f) < 16.0f) continue;
            if (nearUpdraftOrBridgeR1(x, z, 14.0f, 11.0f)) continue;
            if (inOpenField(1u, x, z, 6.0f)) continue;
            bool hasW = false; waterLevelAt(x, z, hasW);
            if (hasW) continue;
            float sc = rng.range(1.1f, 4.6f);
            if (terrainHeight(x, z) > 26.0f) sc *= 1.45f;
            float rClear = m_maxf(3.2f, sc * 1.45f);
            if (onAnyTrail(x, z, rClear)) continue;
            bool nearFlat = false;
            for (int s = 0; s < kFlatSiteCountR1; ++s) {
                float dx = x - kFlatSitesR1[s].x, dz = z - kFlatSitesR1[s].z;
                if (dx * dx + dz * dz < 11.5f * 11.5f) { nearFlat = true; break; }
            }
            if (nearFlat) continue;
            addRock(x, z, sc * rng.range(0.85f, 1.4f), sc * rng.range(0.55f, 1.25f), sc * rng.range(0.8f, 1.35f), static_cast<uint8_t>(rng.rangeInt(0, 4)));
        }

        // Dense woodland groves tightly encircling each secluded cottage
        plantDenseGrove(-224.0f, -182.0f, 8.6f, 25.0f, 22);
        plantDenseGrove(-264.0f,  152.0f, 9.0f, 26.0f, 22);
        plantDenseGrove( 182.0f,  194.0f, 8.6f, 25.0f, 22);

        // Full expanded forest density (~640 trees across yellow/red/wine-red Glöddalen, keeping open Troll fields clear!)
        int attempts = 0;
        while (world.treeCount < 640 && attempts < 4600) {
            ++attempts;
            float x = rng.range(-465.0f, 295.0f);
            float z = rng.range(-430.0f, 430.0f);
            if (trailMask(x, z) > 0.16f) continue;
            if (m_fabsf(x - 295.0f) < 24.0f && m_fabsf(z + 24.0f) < 14.0f) continue;
            if (volcanoMaskAt(x, z) > 0.15f) continue;
            if (nearUpdraftOrBridgeR1(x, z, 14.0f, 11.0f)) continue;
            if (inOpenField(1u, x, z, 4.0f)) continue;
            bool hasW = false; waterLevelAt(x, z, hasW);
            if (hasW) continue;
            float h = terrainHeight(x, z);
            if (h > 44.0f || terrainNormal(x, z).y < 0.78f) continue;
            bool blocked = false;
            for (uint32_t b = 0; b < world.buildingCount; ++b) {
                if (world.buildings[b].kind == BLD_BUSH) continue;
                float dx = x - world.buildings[b].pos.x, dz = z - world.buildings[b].pos.z;
                float rr = world.buildings[b].flatRadius + 2.6f;
                if (dx * dx + dz * dz < rr * rr) { blocked = true; break; }
            }
            if (blocked) continue;
            float rSpec = rng.next01();
            TreeKind tk = TREE_OAK;
            if (rSpec < 0.36f) tk = TREE_OAK;
            else if (rSpec < 0.62f) tk = TREE_BIRCH;
            else if (rSpec < 0.84f) tk = TREE_PINE;
            else tk = TREE_ANCIENT_PINE;
            float sc = rng.range(0.58f, 2.05f);
            if (tk == TREE_ANCIENT_PINE) sc = rng.range(1.15f, 1.95f);
            addTree(tk, x, z, sc);
        }

        // Friendly NPCs, 3 Ember Giants & 2 peaceful Valheim Forest Trolls on open meadows!
        addNpc(NPC_HUMAN, "Solvi",    "Välkommen till Glöddalen! Gul, röd och vinröd så långt ögat når.", 95.0f, -12.0f, 1.4f, 1);
        addNpc(NPC_GNOME, "Gnista",   "Hej! Här hittar du röda kristaller och gyllene skatter.", 116.0f, -125.0f, -0.5f, 0);
        addNpc(NPC_HUMAN, "Klara",    "Soltemplet i väster bär urgamla hemligheter.", -158.0f, 20.0f, 0.8f, 0);
        addNpc(NPC_TROLL, "Bärnsten", "Goddag vandrare! Gyllenfallet sjunger vackert här.", -149.0f, -146.0f, -2.0f, 1);
        addNpc(NPC_GNOME, "Fackla",   "Skönt att se dig i den varma vinden!", 122.0f, -120.0f, 0.4f, 1);
        addNpc(NPC_HUMAN, "Alva",     "Grottan österut leder alltid hem till den gröna dalen.", 224.0f, -20.0f, -HALF_PI, 2);

        // 3 peaceful mountain-edge Yetis patrolling flanks/rims of Glöddalen (strictly y 28..74m)
        addNpc(NPC_GIANT, "Glödberg", "Hej lilla resenär! Känn bergsvinden från toppen.",  266.0f,   44.0f, 0.5f, 2, 12.0f, 1.45f);
        addNpc(NPC_GIANT, "Karmosin", "Välkommen upp längs den röda bergskanten!",       -380.0f, -325.0f, 1.2f, 2, 14.0f, 1.45f);
        addNpc(NPC_GIANT, "Solkämpe", "Frid vare med dig vid Glöddalens fjäll!",         -375.0f,  315.0f, 0.1f, 2, 14.0f, 1.45f);

        addNpc(NPC_VALHEIM_TROLL, "Rödskägg",  "Hallå vandrare! Dinosaurierna trivs på den vinröda slätten.", -345.0f,   62.0f, 0.4f, 3, 22.0f, 1.75f);
        addNpc(NPC_VALHEIM_TROLL, "Glimtroll", "Välkommen ut på det öppna fältet!",                            -85.0f, -285.0f, 1.1f, 1, 20.0f, 1.75f);

        // Classic wildlife across Glöddalen
        const float herdsR1[4][2] = {{115.0f, -35.0f}, {18.0f, -68.0f}, {-64.0f, 44.0f}, {-120.0f, -45.0f}};
        for (int g = 0; g < 4; ++g) {
            for (int i = 0; i < 3; ++i) {
                addAnimal(ANIMAL_HORSE, herdsR1[g][0] + rng.range(-14.0f, 14.0f), herdsR1[g][1] + rng.range(-14.0f, 14.0f), 28.0f, static_cast<uint8_t>((g * 2 + i) % 8));
            }
        }
        for (int i = 0; i < 6; ++i) addAnimal(ANIMAL_WOLF, rng.range(-220, 180), rng.range(-180, 160), 30.0f, static_cast<uint8_t>(i % 3));
        for (int i = 0; i < 4; ++i) addAnimal(ANIMAL_BEAR, rng.range(-210, 160), rng.range(-170, 140), 26.0f, static_cast<uint8_t>(i % 3));
        for (int i = 0; i < 14; ++i) {
            float z = rng.range(-150.0f, 120.0f);
            float side = (i & 1) ? 1.0f : -1.0f;
            addAnimal(ANIMAL_FROG, riverCenterX(z) + side * (riverHalfWidth(z) + rng.range(0.4f, 2.2f)), z, 7.0f, static_cast<uint8_t>(i % 3));
        }
        for (int i = 0; i < 28; ++i) {
            addAnimal(ANIMAL_BUTTERFLY, rng.range(-240.0f, 210.0f), rng.range(-180.0f, 160.0f), 14.0f, static_cast<uint8_t>(rng.rangeInt(0, 3)));
        }

        // Jurassic Park-inspired Dinosaurs EXCLUSIVELY in Glöddalen (22 total across 4 species!)
        for (int i = 0; i < 3; ++i) addAnimal(ANIMAL_DINO_TRICERATOPS,     115.0f + rng.range(-16.0f, 16.0f),  78.0f + rng.range(-16.0f, 16.0f), 28.0f, static_cast<uint8_t>(i % 3));
        for (int i = 0; i < 3; ++i) addAnimal(ANIMAL_DINO_TRICERATOPS,    -125.0f + rng.range(-16.0f, 16.0f), -45.0f + rng.range(-16.0f, 16.0f), 28.0f, static_cast<uint8_t>((i + 1) % 3));
        for (int i = 0; i < 3; ++i) addAnimal(ANIMAL_DINO_STEGOSAURUS,    -190.0f + rng.range(-16.0f, 16.0f),  88.0f + rng.range(-16.0f, 16.0f), 26.0f, static_cast<uint8_t>(i % 3));
        for (int i = 0; i < 2; ++i) addAnimal(ANIMAL_DINO_STEGOSAURUS,      45.0f + rng.range(-14.0f, 14.0f),-135.0f + rng.range(-14.0f, 14.0f), 26.0f, static_cast<uint8_t>((i + 1) % 3));
        for (int i = 0; i < 2; ++i) addAnimal(ANIMAL_DINO_BRACHIOSAURUS,  -275.0f + rng.range(-18.0f, 18.0f), -28.0f + rng.range(-18.0f, 18.0f), 32.0f, static_cast<uint8_t>(i % 2));
        for (int i = 0; i < 2; ++i) addAnimal(ANIMAL_DINO_BRACHIOSAURUS,  -135.0f + rng.range(-18.0f, 18.0f), 195.0f + rng.range(-18.0f, 18.0f), 32.0f, static_cast<uint8_t>((i + 1) % 2));
        for (int i = 0; i < 4; ++i) addAnimal(ANIMAL_DINO_PARASAUROLOPHUS,-295.0f + rng.range(-18.0f, 18.0f), 118.0f + rng.range(-18.0f, 18.0f), 30.0f, static_cast<uint8_t>(i % 3));
        for (int i = 0; i < 3; ++i) addAnimal(ANIMAL_DINO_PARASAUROLOPHUS,  62.0f + rng.range(-18.0f, 18.0f), 175.0f + rng.range(-18.0f, 18.0f), 30.0f, static_cast<uint8_t>((i + 1) % 3));
        scatterShoreProps();
        return;
    }

    // ==================== REALM 0: GRÖNA DALEN ====================
    // 16 named discoverable areas
    addZone("Solängskullen",       "En solig kulle mitt på ängen",                   0.0f,    0.0f, 22.0f, true);
    addZone("Vindbrunnens Gård",   "Stuga med stenbrunn och trädgård",             -54.0f,  -64.0f, 26.0f);
    addZone("Skogshuggarens Glänta","Vedskjul och gamla ekar",                      66.0f,  -48.0f, 26.0f);
    addZone("Eko-ruinen",          "Övervuxna stenar från forna dar",              -42.0f,   48.0f, 24.0f);
    addZone("Spegelbäcken",        "Klar bäck med träbro och grodor",               32.0f,   34.0f, 26.0f);
    addZone("Gnomernas Glänta",    "Små stugor bland blommor och fjärilar",        138.0f, -108.0f, 28.0f);
    addZone("Silverforsen",        "Brusande fors och gammal kvarnstuga",          108.0f,   72.0f, 30.0f);
    addZone("Smaragdträsket",      "Lugnt träsk fyllt av grodors sång",           -132.0f,  122.0f, 36.0f);
    addZone("Silverfallet",        "Högt vattenfall med klar lagun",              -178.0f, -158.0f, 36.0f);
    addZone("Djupskymningsgruvan", "Gruvgång i berget med kristaller",             210.0f,   12.0f, 32.0f);
    addZone("Stenvalvet",          "Storslagen stenbåge över dalen",               156.0f, -224.0f, 34.0f);
    addZone("Dimskogen",           "Djup granskog där vargar och björnar strövar",-188.0f,   22.0f, 40.0f);
    addZone("Trollbron",           "Stenbro över klyftan",                         -62.0f, -218.0f, 28.0f);
    addZone("Gyllene Toppen",      "Högsta utsiktsplatsen mot horisonten",         245.0f, -238.0f, 32.0f);
    addZone("Everesttoppen",       "Snö- och isklädd topp med hängglidare",       -310.0f,    4.0f, 24.0f);
    addZone("Tvillinggrottan",     "Hemlig passage mellan isberg och vulkan",     -298.0f,  -24.0f, 18.0f);

    // Landmarks & spawn
    world.spawnPos = {0.0f, terrainHeight(0.0f, 0.0f), 0.0f};
    world.heroTreePos = {0.4f, terrainHeight(0.4f, 2.8f) - 0.2f, 2.8f};
    world.waterfallTop = {-192.5f, 36.0f, -172.5f};
    world.waterfallBottom = {-179.0f, 10.6f, -159.0f};
    world.minePos = {216.0f, terrainHeight(216.0f, 12.0f), 12.0f};
    world.volcanoPos = {-312.0f, terrainHeight(-312.0f, -52.0f), -52.0f};
    world.everestSummit = {-308.0f, terrainHeight(-308.0f, 6.0f), 6.0f};
    world.caveEntryPos = {-308.0f, terrainHeight(-308.0f, -24.0f), -24.0f};

    // Hero starting oak tree (knight naps right underneath it!)
    world.trees[world.treeCount++] = {TREE_HERO_OAK, world.heroTreePos, 0.6f, 1.55f, 99, 0, 0.0f, 0.0f, 0.0f};

    // Framing craggy cliff boulders flanking upper spring pool & Silverfallet lip
    addRock(-199.5f, -166.5f, 3.6f, 2.8f, 3.2f, 0, 0.6f);
    addRock(-186.5f, -179.5f, 3.8f, 3.0f, 3.4f, 2, 1.4f);
    addRock(-203.0f, -171.0f, 2.8f, 2.2f, 2.6f, 3, 2.1f);
    addRock(-191.0f, -183.0f, 3.0f, 2.4f, 2.8f, 4, 0.9f);

    // Water bodies for rendering (matching deepened waterLevelAt radii)
    world.waterBodies[world.waterBodyCount++] = {{-132.0f, 5.25f, 122.0f}, 24.0f, 22.0f, 5.25f, 0};
    world.waterBodies[world.waterBodyCount++] = {{-178.0f, 10.6f, -158.0f}, 24.5f, 21.5f, 10.6f, 1};

    // 3 Fishing Docks in Gröna dalen aimed cleanly into broad open water!
    {
        float dz = 66.0f;
        float rx = riverCenterX(dz);
        float hw = riverHalfWidth(dz);
        addDockAim(rx - hw - 0.5f, dz, riverCenterX(dz + 14.0f) + 1.5f, dz + 14.0f, riverWaterHeight(dz));
        addDockAim(-111.5f, 118.0f, -132.0f, 122.0f, 5.25f);
        addDockAim(-158.0f, -152.0f, -178.0f, -158.0f, 10.6f);
    }
    populateSeaweeds();

    // Walk-through Cave Tunnel between Everesttoppen & Vulkanen!
    world.buildings[world.buildingCount++] = {BLD_CAVE_TUNNEL, world.caveEntryPos, 0.0f, 1.0f, 0, 0, 12.0f, 0.0f};
    addBld(BLD_LANTERN_POST, -283.5f, -28.6f, 0.0f, 1.15f, 0, 0, 0.4f);
    addBld(BLD_LANTERN_POST, -283.5f, -19.4f, 0.0f, 1.15f, 0, 0, 0.4f);

    // Wayfinding cairns & lanterns along Everesttoppen switchback trail + summit glacier spires framing WEST/BACK semicircle
    for (int i = 1; i < kEverestTrailCount; ++i) {
        addBld(BLD_SHRINECAIRN, kEverestTrail[i].x + (i & 1 ? 3.2f : -3.2f), kEverestTrail[i].z + 2.0f, i * 0.7f, 0.85f, 0, 0, 0.8f);
        addBld(BLD_LANTERN_POST, kEverestTrail[i].x - (i & 1 ? 2.5f : -2.5f), kEverestTrail[i].z - 1.5f, 0.0f, 1.0f, 0, 0, 0.4f);
    }
    addBld(BLD_SHRINECAIRN, -314.5f, 6.0f, 0.3f, 1.25f, 1, 0, 1.2f);
    addBld(BLD_GLACIER_SPIRE, -318.0f,  14.0f, 0.3f, 1.38f, 0, 0, 1.6f, -0.35f);
    addBld(BLD_GLACIER_SPIRE, -319.0f,   4.0f, 1.4f, 1.45f, 1, 0, 1.6f, -0.35f);
    addBld(BLD_GLACIER_SPIRE, -317.0f,  -5.0f, 2.6f, 1.35f, 0, 0, 1.6f, -0.35f);
    addBld(BLD_GLACIER_SPIRE, -309.0f,  17.0f, 0.9f, 1.12f, 1, 0, 1.4f, -0.35f);
    addBld(BLD_GLACIER_SPIRE, -306.0f,  -5.0f,-0.8f, 1.05f, 0, 0, 1.4f, -0.35f);

    // Buildings across the valley
    addBld(BLD_COTTAGE, -57.0f, -67.0f, 0.6f, 1.05f, 0, 1, 4.2f);
    addWell(-48.5f, -60.5f);
    addBld(BLD_FENCE, -47.0f, -69.0f, 0.55f, 1.0f, 0, 0, 1.0f);
    addBld(BLD_LANTERN_POST, -50.5f, -63.0f, 0.3f, 1.0f, 0, 0, 0.4f);

    addBld(BLD_COTTAGE, 69.0f, -51.0f, -0.95f, 1.0f, 1, 1, 4.0f);
    addBld(BLD_CHOPPING_BLOCK, 61.5f, -45.5f, 0.4f, 1.0f, 0, 0, 0.7f);
    addBld(BLD_LANTERN_POST, 63.0f, -48.5f, 0.0f, 1.0f, 0, 0, 0.4f);

    // Eko-ruinen: Valheim Viking Dolmen Arch framing a 7-stone standing circle!
    addBld(BLD_RUIN_ARCH, -42.0f, 48.0f, 0.35f, 1.15f, 0, 0, 1.4f);
    addVikingStoneCircle(-43.5f, 51.5f, 8.8f, 8, -0.35f, true, -42.0f, 48.0f, true, -44.0f, 52.0f);

    float brZ = 34.0f;
    float brX = riverCenterX(brZ);
    float brDeckEndY = riverWaterHeight(brZ) + 0.85f;
    world.buildings[world.buildingCount++] = {BLD_BRIDGE_WOOD, {brX, brDeckEndY - 0.14f * 1.25f, brZ}, 0.14f, 1.25f, 0, 0, 4.0f, 0.0f};

    addBld(BLD_COTTAGE, 141.0f, -112.0f, -0.45f, 0.78f, 2, 1, 3.3f);
    addBld(BLD_COTTAGE, 132.0f, -105.0f, 0.85f, 0.72f, 2, 1, 3.0f);
    addWell(137.0f, -102.0f);
    addBld(BLD_LANTERN_POST, 136.0f, -109.0f, 0.0f, 0.85f, 0, 0, 0.4f);

    addBld(BLD_MILL_CABIN, 108.0f, 72.0f, -1.2f, 1.15f, 1, 1, 4.6f);
    addBld(BLD_LANTERN_POST, 102.0f, 71.0f, 0.0f, 1.0f, 0, 0, 0.4f);

    // Mossy deep-forest Troll cottages! (Kept cleanly clear of fishing docks & ramps)
    addBld(BLD_TROLL_COTTAGE, -98.0f, 114.0f, -1.5f, 0.95f, 0, 1, 3.8f);
    addBld(BLD_LANTERN_POST, -103.5f, 115.5f, 0.0f, 1.0f, 0, 0, 0.4f);

    addBld(BLD_TROLL_COTTAGE, -145.0f, -142.0f, -2.1f, 1.02f, 1, 1, 4.0f);
    addBld(BLD_LANTERN_POST, -150.5f, -145.0f, 0.0f, 1.0f, 0, 0, 0.4f);

    addBld(BLD_TROLL_COTTAGE, -176.0f, 16.0f, 0.8f, 1.05f, 0, 1, 4.0f);

    addBld(BLD_MINE_ENTRANCE, 214.0f, 12.0f, -HALF_PI, 1.25f, 0, 0, 2.2f);
    addBld(BLD_LANTERN_POST, 206.0f, 8.5f, 0.0f, 1.0f, 0, 0, 0.4f);
    addBld(BLD_LANTERN_POST, 206.0f, 15.5f, 0.0f, 1.0f, 0, 0, 0.4f);

    addBld(BLD_STONE_ARCH, 156.0f, -224.0f, 0.45f, 1.35f, 0, 0, 2.0f, -1.0f);
    // 4 flanking Viking approach monoliths framing Stenvalvet
    addBld(BLD_VIKING_MENHIR, 145.5f, -219.0f, 0.95f, 1.28f, 0, 0, 0.9f, -0.35f);
    addBld(BLD_RUIN_PILLAR,   150.0f, -215.5f, 0.55f, 1.15f, 0, 0, 0.9f, -0.25f);
    addBld(BLD_RUIN_PILLAR,   162.5f, -216.5f, 2.45f, 1.15f, 1, 0, 0.9f, -0.25f);
    addBld(BLD_VIKING_MENHIR, 166.5f, -221.0f, 2.15f, 1.25f, 1, 0, 0.9f, -0.35f);

    // Dimskogen: Black Forest Viking Sacrificial Altar & 7-stone circle
    addBld(BLD_SHRINECAIRN, -188.0f, 22.0f, 0.2f, 1.2f, 0, 0, 1.5f);
    addVikingStoneCircle(-188.0f, 22.0f, 9.2f, 7, 0.35f, false, 0.0f, 0.0f, true, -190.0f, 26.0f);

    // Classic Valheim Meadows buried-treasure standing stone circle around chest at (88, 8)
    addVikingStoneCircle(88.0f, 8.0f, 7.6f, 6, 0.10f, false, 0.0f, 0.0f, true, 88.0f, 8.0f);

    float tbZ = -218.0f;
    float tbX = riverCenterX(tbZ);
    float tbDeckEndY = riverWaterHeight(tbZ) + 1.85f;
    world.buildings[world.buildingCount++] = {BLD_BRIDGE_STONE, {tbX, tbDeckEndY - 0.90f * 1.40f, tbZ}, 0.14f, 1.4f, 0, 0, 4.0f, 0.0f};
    addBld(BLD_LANTERN_POST, tbX - 7.0f, -214.0f, 0.0f, 1.0f, 0, 0, 0.4f);
    addBld(BLD_TROLL_COTTAGE, tbX - 15.0f, -212.0f, -0.6f, 0.95f, 1, 1, 3.8f);

    // Gyllene Toppen: Summit Viking Altar & 5-stone standing circle
    addBld(BLD_SHRINECAIRN, 245.0f, -238.0f, 0.0f, 1.45f, 1, 0, 1.7f);
    addVikingStoneCircle(245.0f, -238.0f, 8.0f, 5, 0.55f, false, 0.0f, 0.0f, true, 245.0f, -234.0f);

    // 3 Slow Glittering Updrafts ("uppåtvindar") on open sunlit meadows with Grand Gold-Sparking Chests!
    for (int s = 0; s < 3; ++s) {
        float ux = 0.0f, uz = 0.0f;
        getUpdraftSite(0u, s, ux, uz);
        world.updrafts[world.updraftCount++] = {{ux, terrainHeight(ux, uz), uz}, 5.5f, 56.0f};
        if (s == 0) addChest(ux, uz, 1.35f, false, {ITEM_JEWELRY, COL_GOLD, 3},   {ITEM_CRYSTAL, COL_GOLD, 4},   {ITEM_CRYSTAL, COL_CYAN, 3},   1.72f, 1);
        else if (s == 1) addChest(ux, uz, 0.85f, false, {ITEM_JEWELRY, COL_SILVER, 3}, {ITEM_CRYSTAL, COL_BLUE, 4},   {ITEM_CRYSTAL, COL_PURPLE, 3}, 1.72f, 1);
        else addChest(ux, uz, -0.4f, false, {ITEM_CRYSTAL, COL_RED, 3},    {ITEM_JEWELRY, COL_GOLD, 3},   {ITEM_CRYSTAL, COL_GREEN, 3},  1.72f, 1);
    }

    addBld(BLD_ANCIENT_RELIC, -15.5f, 6.2f, 1.15f, 1.12f, 0, 0, 1.4f, -0.15f);
    addBld(BLD_BUSH, -13.2f, 7.6f, 0.2f, 1.25f, 0, 0, 0.6f, -0.1f);
    addBld(BLD_BUSH, -17.4f, 4.8f, 1.4f, 1.05f, 1, 0, 0.6f, -0.1f);
    addBld(BLD_BUSH, -19.0f, -9.8f, 2.2f, 1.30f, 0, 0, 0.7f, -0.1f);
    addBld(BLD_BUSH, -22.5f, -11.4f, 0.8f, 1.05f, 1, 0, 0.6f, -0.1f);

    for (int i = 0; i < 62; ++i) {
        float bx = rng.range(-230.0f, 210.0f);
        float bz = rng.range(-210.0f, 190.0f);
        if (m_sqrtf(bx * bx + bz * bz) < 11.0f) continue;
        if (trailMask(bx, bz) > 0.35f) continue;
        bool hasW = false; waterLevelAt(bx, bz, hasW);
        if (hasW || terrainHeight(bx, bz) > 36.0f) continue;
        addBld(BLD_BUSH, bx, bz, rng.range(0.0f, TWO_PI), rng.range(0.85f, 1.65f), static_cast<uint8_t>(i % 2), 0, 0.0f, -0.12f);
    }

    addBld(BLD_COTTAGE, -98.0f, -18.0f, 1.2f, 0.95f, 0, 1, 3.8f);
    addWell(-92.0f, -13.0f);

    // World Tool Pickups (including Hang Glider on Everesttoppen!)
    addPickup(TOOL_SWORD,  -18.0f, -22.0f, 0.6f);
    addPickup(TOOL_AXE,     61.5f, -43.5f, 0.2f);
    addPickup(TOOL_MUG,    -49.5f, -58.8f, 0.9f);
    addPickup(TOOL_GLIDER,-302.5f,   6.0f, 0.5f);

    // Friendly NPCs (10 classic + fisher Olle on river dock + 5 peaceful mountain-edge Yetis!)
    addNpc(NPC_HUMAN, "Anna",   "Hej riddare! Muggen vid brunnen går att fylla med klart vatten.", -52.0f, -61.5f, 0.9f, 0);
    addNpc(NPC_HUMAN, "Björn",  "Välkommen! Ta gärna yxan vid huggkubben om du vill hugga ner träd.", 63.0f, -47.0f, -0.7f, 1);
    addNpc(NPC_GNOME, "Pelle",  "God dag! Fjärilarna älskar våra blommor i gläntan.", 135.5f, -108.5f, -0.5f, 0);
    addNpc(NPC_GNOME, "Tilda",  "Hej! Det glimmar kristaller under stenar och kullar.", 139.0f, -103.5f, -0.2f, 1);
    addNpc(NPC_HUMAN, "Astrid", "Silverforsen sjunger vackert idag, tycker du inte?", 102.5f, 68.5f, -1.3f, 2);
    addNpcOnDock(NPC_GNOME, "Kotte", "Psst! Grodorna vid Smaragdträsket och fiskarna under bryggan trivs i solsken.", 1u, 1.4f, -0.85f, 2);
    addNpcOnDock(NPC_HUMAN, "Olle",  "Hej fiskarvän! Det simmar allt från abborre till guldgädda här under.", 0u, 1.3f, -0.85f, 2);
    addNpc(NPC_TROLL, "Mossa",  "Goddag lilla vän! Silverfallet ger frid i själen.", -149.0f, -146.0f, -2.0f, 0);
    addNpc(NPC_HUMAN, "Erik",   "Välkommen till Djupskymningsgruvan! Se upp för glittrande fynd.", 208.0f, 12.0f, -HALF_PI, 1);
    addNpc(NPC_TROLL, "Klippa", "Hej vandrare! Bron håller för både riddare och häst.", tbX - 9.0f, -216.0f, 0.8f, 1);
    addNpc(NPC_HUMAN, "Signe",  "Skönt att se en snäll riddare på kullen idag!", -94.0f, -16.0f, 1.1f, 0);

    // 5 peaceful Yetis patrolling mid-mountain flanks & rim edges around Gröna dalen (strictly y 28..74m)
    addNpc(NPC_GIANT, "Rimfrost",     "Välkommen upp mot Everesttoppen! Följ stigen så finner du glidaren.", -266.0f,   44.0f,  0.4f, 0, 12.0f, 1.45f);
    addNpc(NPC_GIANT, "Jökel",        "Vi Yetis trivs bäst här uppe längs bergskanten.",                     -258.0f, -148.0f,  1.2f, 0, 14.0f, 1.45f);
    addNpc(NPC_GIANT, "Fjällvandrare","Luften här uppe på bergsryggen är kall och klar, lilla vän.",         -165.0f, -385.0f,  0.0f, 0, 14.0f, 1.45f);
    addNpc(NPC_GIANT, "Fjällväktare", "Hej riddare! Njut av den vida utsikten över dalen.",                   248.0f, -252.0f, -1.1f, 1, 14.0f, 1.45f);
    addNpc(NPC_GIANT, "Snöskägg",     "Frid längs fjällen! Härifrån ser man hela dalen i gyllene ljus.",      370.0f,  335.0f,  2.1f, 1, 14.0f, 1.45f);

    // 3 peaceful Valheim-inspired Blue/Teal Forest Trolls patrolling wide open sunlit fields!
    addNpc(NPC_VALHEIM_TROLL, "Blåskägg",   "Hallå riddare! Skönt med öppna ängar och frisk vind.",      -32.0f,  295.0f, 0.2f, 0, 22.0f, 1.75f);
    addNpc(NPC_VALHEIM_TROLL, "Tallklubba", "Välkommen hit! Jag bara tar en lugn promenad på fältet.",   355.0f,   36.0f, 1.4f, 1, 24.0f, 1.75f);
    addNpc(NPC_VALHEIM_TROLL, "Dimtroll",   "Solen värmer skönt idag, lilla vän!",                        48.0f, -290.0f, -0.8f, 2, 20.0f, 1.75f);

    // 5 secluded woodland cottages (bild.png & bild_2.png) tucked inside dense forest groves & connected by branch trails!
    addBld(BLD_FOREST_COTTAGE_A,  -82.0f,  140.0f,  1.95f, 1.04f, 0, 1, 5.2f);
    addBld(BLD_LANTERN_POST,      -78.0f,  134.5f,  0.40f, 1.00f, 0, 0, 0.4f);
    addBld(BLD_FOREST_COTTAGE_B, -146.0f, -110.0f, -0.30f, 1.02f, 0, 1, 4.6f);
    addBld(BLD_LANTERN_POST,     -142.0f, -105.0f,  0.20f, 1.00f, 0, 0, 0.4f);
    addBld(BLD_FOREST_COTTAGE_A,  254.0f, -120.0f, -2.00f, 1.00f, 1, 1, 5.2f);
    addBld(BLD_LANTERN_POST,      249.0f, -116.0f,  0.00f, 1.00f, 0, 0, 0.4f);
    addBld(BLD_FOREST_COTTAGE_B,  244.0f,  170.0f, -2.35f, 1.04f, 1, 1, 4.6f);
    addBld(BLD_LANTERN_POST,      239.0f,  166.0f,  0.00f, 1.00f, 0, 0, 0.4f);
    addBld(BLD_FOREST_COTTAGE_B, -218.0f, -100.0f, -0.15f, 0.98f, 2, 1, 4.6f);
    addBld(BLD_LANTERN_POST,     -213.5f,  -95.5f,  0.00f, 1.00f, 0, 0, 0.4f);

    // Hidden Treasure Chests
    addChest( -10.5f, -15.5f, 0.4f, true,  {ITEM_CRYSTAL, COL_BLUE, 2},   {ITEM_PINECONE, COL_BROWN, 1});
    addChest(  22.0f, -18.0f, 1.1f, false, {ITEM_CRYSTAL, COL_GOLD, 1},   {ITEM_JEWELRY, COL_GOLD, 1});
    addChest( -62.5f, -68.5f, 0.5f, true,  {ITEM_JEWELRY, COL_SILVER, 1}, {ITEM_CRYSTAL, COL_GREEN, 2});
    addChest(  74.0f, -54.0f, -0.8f,true,  {ITEM_PINECONE, COL_BROWN, 3}, {ITEM_CRYSTAL, COL_RED, 1});
    addChest( -44.0f,  52.0f, 0.3f, false, {ITEM_CRYSTAL, COL_PURPLE, 2}, {ITEM_JEWELRY, COL_BLUE, 1});
    addChest(  39.0f,  42.0f, -0.5f,true,  {ITEM_CURIO, COL_CYAN, 1},     {ITEM_CRYSTAL, COL_CYAN, 2});
    addChest( 144.0f, -114.0f,0.7f, true,  {ITEM_JEWELRY, COL_PINK, 1},   {ITEM_CRYSTAL, COL_PINK, 2});
    addChest( 130.0f, -98.0f, 1.5f, false, {ITEM_CURIO, COL_GOLD, 1},     {ITEM_PINECONE, COL_BROWN, 2});
    addChest( 112.0f,  76.0f, -1.1f,true,  {ITEM_CRYSTAL, COL_BLUE, 3},   {ITEM_JEWELRY, COL_SILVER, 1});
    addChest(-135.0f, 108.0f, 0.1f, true,  {ITEM_CRYSTAL, COL_GREEN, 3},  {ITEM_CURIO, COL_GREEN, 1});
    addChest(-110.0f, 124.0f, -1.6f,false, {ITEM_JEWELRY, COL_GOLD, 1},   {ITEM_CRYSTAL, COL_CYAN, 1});
    addChest(-170.0f, -146.0f,2.2f, false, {ITEM_CRYSTAL, COL_CYAN, 3},   {ITEM_JEWELRY, COL_CYAN, 1});
    addChest(-188.0f, -162.0f,0.6f, true,  {ITEM_CURIO, COL_SILVER, 1},   {ITEM_CRYSTAL, COL_BLUE, 2});
    addChest( 218.0f,  12.0f, -1.5f,false, {ITEM_CRYSTAL, COL_PURPLE, 3}, {ITEM_CRYSTAL, COL_RED, 2}, {ITEM_JEWELRY, COL_GOLD, 1});
    addChest( 203.0f,  18.0f, 0.9f, true,  {ITEM_CRYSTAL, COL_GOLD, 2},   {ITEM_CURIO, COL_RED, 1});
    addChest( 158.0f, -226.0f,0.4f, false, {ITEM_JEWELRY, COL_GOLD, 2},   {ITEM_CRYSTAL, COL_GOLD, 2});
    addChest( 148.0f, -214.0f,1.2f, true,  {ITEM_CRYSTAL, COL_PINK, 2},   {ITEM_PINECONE, COL_BROWN, 2});
    addChest(-190.0f,  26.0f, 0.3f, false, {ITEM_CRYSTAL, COL_GREEN, 2},  {ITEM_PINECONE, COL_BROWN, 3});
    addChest(-176.0f,  35.0f, -0.4f,true,  {ITEM_JEWELRY, COL_PURPLE, 1}, {ITEM_CRYSTAL, COL_PURPLE, 2});
    addChest( -72.0f, -222.0f,0.9f, true,  {ITEM_CURIO, COL_GOLD, 1},     {ITEM_CRYSTAL, COL_RED, 2});
    addChest( 245.0f, -234.0f,0.2f, false, {ITEM_JEWELRY, COL_GOLD, 3},   {ITEM_CRYSTAL, COL_GOLD, 3}, {ITEM_CRYSTAL, COL_CYAN, 2});
    addChest(  -8.0f,  72.0f, 1.4f, true,  {ITEM_CRYSTAL, COL_RED, 2},    {ITEM_CURIO, COL_BROWN, 1});
    addChest(  88.0f,   8.0f, -0.6f,true,  {ITEM_CRYSTAL, COL_BLUE, 2},   {ITEM_PINECONE, COL_BROWN, 2});
    addChest(-102.0f, -24.0f, 1.1f, true,  {ITEM_JEWELRY, COL_PINK, 1},   {ITEM_CURIO, COL_SILVER, 1});
    addChest(  18.0f, -124.0f,0.0f, true,  {ITEM_CRYSTAL, COL_GREEN, 2},  {ITEM_CRYSTAL, COL_GREEN, 1});
    addChest(  52.0f,  112.0f,-0.9f,true,  {ITEM_CRYSTAL, COL_PURPLE, 2}, {ITEM_PINECONE, COL_BROWN, 2});

    // Foreground & hillside rocks across 5 varied craggy silhouettes
    addRock(  -8.5f,  -8.5f, 2.8f, 1.5f, 2.2f, 0, 0.55f);
    addRock(  -5.5f,  -7.2f, 1.4f, 1.0f, 1.1f, 3, 1.8f);
    addRock(  12.0f, -14.0f, 2.3f, 1.4f, 1.8f, 1, 0.2f);
    addRock( -20.5f, -21.0f, 2.1f, 1.6f, 1.8f, 4, 1.1f);
    addRock( -34.0f, -38.0f, 4.2f, 2.7f, 3.4f, 2, 0.7f);
    addRock(  42.0f, -28.0f, 3.6f, 2.1f, 2.8f, 3, 2.1f);
    addRock( -24.0f,  26.0f, 3.0f, 2.0f, 2.4f, 1, 1.4f);

    auto nearUpdraftOrBridgeR0 = [&](float x, float z, float uRad, float bRad) {
        for (uint32_t u = 0; u < world.updraftCount; ++u) {
            float dx = x - world.updrafts[u].pos.x, dz = z - world.updrafts[u].pos.z;
            if (dx * dx + dz * dz < uRad * uRad) return true;
        }
        for (uint32_t d = 0; d < world.dockCount; ++d) {
            const FishingDock& dk = world.docks[d];
            float dx = x - dk.pos.x, dz = z - dk.pos.z;
            float rx = x - (dk.pos.x - dk.waterDir.x * 2.5f), rz = z - (dk.pos.z - dk.waterDir.z * 2.5f);
            if (dx * dx + dz * dz < 8.5f * 8.5f || rx * rx + rz * rz < 8.5f * 8.5f) return true;
        }
        if (m_fabsf(x - brX) < 22.0f && m_fabsf(z - brZ) < bRad) return true;
        if (m_fabsf(x - tbX) < 24.0f && m_fabsf(z - tbZ) < bRad) return true;
        return false;
    };

    // Scatter scenic craggy boulders (350) — STRICTLY zero rocks on any trail or open Troll field!
    int rockAttempts = 0;
    while (world.rockCount < 350 && rockAttempts < 1900) {
        ++rockAttempts;
        float x = rng.range(-305.0f, 475.0f);
        float z = rng.range(-435.0f, 435.0f);
        if (m_sqrtf(x * x + z * z) < 15.0f) continue;
        if (x < -270.0f && m_fabsf(z + 24.0f) < 16.0f) continue;
        if (nearUpdraftOrBridgeR0(x, z, 14.0f, 11.0f)) continue;
        if (inOpenField(0u, x, z, 6.0f)) continue;
        float dxC = x - 88.0f, dzC = z - 8.0f;
        if (dxC * dxC + dzC * dzC < 10.5f * 10.5f) continue;
        float td = 1e9f, ty = 0.0f;
        if (everestTrailEval(x, z, td, ty) && td < 8.5f) continue;
        bool hasW = false; waterLevelAt(x, z, hasW);
        if (hasW) continue;
        bool nearFlat = false;
        for (int s = 1; s < kFlatSiteCountR0; ++s) {
            float dx = x - kFlatSitesR0[s].x, dz = z - kFlatSitesR0[s].z;
            if (dx * dx + dz * dz < 11.5f * 11.5f) { nearFlat = true; break; }
        }
        if (nearFlat) continue;
        float sc = rng.range(1.1f, 4.4f);
        if (terrainHeight(x, z) > 28.0f) sc *= 1.45f;
        float rClear = m_maxf(3.2f, sc * 1.45f);
        if (onAnyTrail(x, z, rClear)) continue;
        addRock(x, z, sc * rng.range(0.85f, 1.38f), sc * rng.range(0.55f, 1.25f), sc * rng.range(0.8f, 1.32f), static_cast<uint8_t>(rng.rangeInt(0, 4)));
    }

    // Curated dramatic silhouette pines, birch & ancient pines framing western vista
    addTree(TREE_ANCIENT_PINE, -26.0f, -18.0f, 1.55f);
    addTree(TREE_PINE, -32.0f,  15.0f, 1.35f);
    addTree(TREE_PINE, -38.0f,  19.0f, 0.92f);
    addTree(TREE_BIRCH, 28.0f, -22.0f, 1.18f);
    addTree(TREE_PINE,  33.0f, -19.0f, 0.78f);
    addTree(TREE_ANCIENT_PINE,  36.0f, -27.0f, 1.62f);
    addTree(TREE_PINE,  42.0f, -21.0f, 1.15f);
    addTree(TREE_OAK,  -31.0f, -40.0f, 1.28f);
    addTree(TREE_BIRCH,-26.0f,  16.0f, 1.12f);
    addTree(TREE_OAK,   19.0f,  18.0f, 0.88f);

    // Dense woodland groves tightly encircling all 5 secluded forest cottages & deep-forest troll cottage!
    plantDenseGrove( -82.0f,  140.0f, 8.6f, 25.0f, 24);
    plantDenseGrove(-146.0f, -110.0f, 8.6f, 25.0f, 22);
    plantDenseGrove( 254.0f, -120.0f, 9.0f, 26.0f, 22);
    plantDenseGrove( 244.0f,  170.0f, 8.6f, 25.0f, 22);
    plantDenseGrove(-218.0f, -100.0f, 8.6f, 24.0f, 20);
    plantDenseGrove(-176.0f,   16.0f, 9.5f, 24.0f, 14);

    int attempts = 0;
    while (world.treeCount < 760 && attempts < 5200) {
        ++attempts;
        float x = rng.range(-295.0f, 470.0f);
        float z = rng.range(-430.0f, 430.0f);
        float dSpawn = m_sqrtf(x * x + z * z);
        if (dSpawn < 22.0f) continue;
        if (trailMask(x, z) > 0.16f) continue;
        if (x < -270.0f && m_fabsf(z + 24.0f) < 16.0f) continue;
        if (volcanoMaskAt(x, z) > 0.15f) continue;
        if (nearUpdraftOrBridgeR0(x, z, 14.0f, 11.0f)) continue;
        if (inOpenField(0u, x, z, 4.0f)) continue;

        bool hasW = false; waterLevelAt(x, z, hasW);
        if (hasW) continue;
        float h = terrainHeight(x, z);
        if (h > 44.0f) continue;
        if (terrainNormal(x, z).y < 0.78f) continue;

        bool blocked = false;
        for (uint32_t b = 0; b < world.buildingCount; ++b) {
            if (world.buildings[b].kind == BLD_BUSH) continue;
            float dx = x - world.buildings[b].pos.x, dz = z - world.buildings[b].pos.z;
            float rr = world.buildings[b].flatRadius + 2.5f;
            if (dx * dx + dz * dz < rr * rr) { blocked = true; break; }
        }
        if (blocked) continue;

        BiomeSample bs = sampleBiome(x, z);
        float chance = 0.18f + bs.forest * 0.76f - bs.marsh * 0.12f;
        if (rng.next01() > chance) continue;

        bool overlap = false;
        for (uint32_t t = 0; t < world.treeCount; ++t) {
            float dx = x - world.trees[t].pos.x, dz = z - world.trees[t].pos.z;
            if (dx * dx + dz * dz < 4.5f * 4.5f) { overlap = true; break; }
        }
        if (overlap) continue;

        float rSpec = rng.next01();
        TreeKind kind = TREE_PINE;
        if (bs.forest > 0.48f || h > 21.0f) {
            if (rSpec < 0.50f) kind = TREE_PINE;
            else if (rSpec < 0.76f) kind = TREE_ANCIENT_PINE;
            else if (rSpec < 0.90f) kind = TREE_OAK;
            else kind = TREE_BIRCH;
        } else {
            if (rSpec < 0.32f) kind = TREE_OAK;
            else if (rSpec < 0.58f) kind = TREE_BIRCH;
            else if (rSpec < 0.84f) kind = TREE_PINE;
            else kind = TREE_ANCIENT_PINE;
        }
        float sc = rng.range(0.58f, 2.05f);
        if (kind == TREE_ANCIENT_PINE) sc = rng.range(1.18f, 1.98f);
        addTree(kind, x, z, sc);
    }

    // Wild Horses — classic Zelda: Breath of the Wild coat variety (0..7 including solid & pinto!)
    addAnimal(ANIMAL_HORSE, -18.0f, -5.0f, 18.0f, 0); // Bay Pinto near starting vista
    addAnimal(ANIMAL_HORSE,  16.0f, -26.0f, 24.0f, 4); // Golden Palomino
    addAnimal(ANIMAL_HORSE, -26.0f, -34.0f, 24.0f, 6); // Blue Roan Pinto
    const float horseHerds[4][2] = {{45.0f, -85.0f}, {-85.0f, 40.0f}, {90.0f, -18.0f}, {20.0f, 115.0f}};
    for (int g = 0; g < 4; ++g) {
        for (int i = 0; i < 3; ++i) {
            addAnimal(ANIMAL_HORSE, horseHerds[g][0] + rng.range(-14.0f, 14.0f), horseHerds[g][1] + rng.range(-14.0f, 14.0f), 28.0f, static_cast<uint8_t>((g * 2 + i) % 8));
        }
    }

    // Wild Wolves (3 fur variants) & Bears (3 fur variants)
    const float wolfSpots[10][2] = {
        {-155.0f, 15.0f}, {-175.0f, 38.0f}, {-198.0f, 12.0f}, {-142.0f, -45.0f},
        { 148.0f, -55.0f}, { 168.0f, -148.0f}, { 98.0f, -145.0f},
        { -92.0f, -148.0f}, { 182.0f, 52.0f}, { -48.0f, 118.0f}
    };
    for (int i = 0; i < 10; ++i) addAnimal(ANIMAL_WOLF, wolfSpots[i][0], wolfSpots[i][1], 32.0f, static_cast<uint8_t>(i % 3));

    const float bearSpots[6][2] = {
        {-195.0f, 48.0f}, {-215.0f, -18.0f}, { 172.0f, -88.0f},
        { -135.0f, -185.0f}, { 195.0f, -185.0f}, { 128.0f, 128.0f}
    };
    for (int i = 0; i < 6; ++i) addAnimal(ANIMAL_BEAR, bearSpots[i][0], bearSpots[i][1], 28.0f, static_cast<uint8_t>(i % 3));

    // Frogs
    for (int i = 0; i < 12; ++i) {
        float ang = rng.range(0.0f, TWO_PI);
        float rad = rng.range(10.0f, 22.0f);
        addAnimal(ANIMAL_FROG, -132.0f + m_cosf(ang) * rad, 122.0f + m_sinf(ang) * rad, 8.0f, static_cast<uint8_t>(i % 3));
    }
    for (int i = 0; i < 12; ++i) {
        float z = rng.range(-180.0f, 120.0f);
        float side = (i & 1) ? 1.0f : -1.0f;
        float x = riverCenterX(z) + side * (riverHalfWidth(z) + rng.range(0.2f, 2.5f));
        addAnimal(ANIMAL_FROG, x, z, 7.0f, static_cast<uint8_t>(i % 3));
    }

    // Butterflies
    const float bfCenters[7][2] = {
        {0.0f, -6.0f}, {-51.0f, -62.0f}, {64.0f, -46.0f},
        {136.0f, -106.0f}, {-42.0f, 48.0f}, {-165.0f, -150.0f}, {-188.0f, 22.0f}
    };
    for (int g = 0; g < 7; ++g) {
        int cnt = (g == 0 || g == 3) ? 8 : 5;
        for (int i = 0; i < cnt; ++i) {
            addAnimal(ANIMAL_BUTTERFLY,
                bfCenters[g][0] + rng.range(-12.0f, 12.0f),
                bfCenters[g][1] + rng.range(-12.0f, 12.0f),
                12.0f, static_cast<uint8_t>(rng.rangeInt(0, 3)));
        }
    }
    scatterShoreProps();
}

} // namespace ra

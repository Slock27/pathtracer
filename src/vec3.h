#pragma once
#include <cmath>
#include <cstdint>

struct Vec3 {
    double x = 0, y = 0, z = 0;
    Vec3() = default;
    Vec3(double x, double y, double z) : x(x), y(y), z(z) {}

    Vec3 operator-() const { return {-x, -y, -z}; }
    Vec3& operator+=(const Vec3& v) { x += v.x; y += v.y; z += v.z; return *this; }
    Vec3& operator*=(double t) { x *= t; y *= t; z *= t; return *this; }
    double operator[](int i) const { return i == 0 ? x : (i == 1 ? y : z); }

    double length_sq() const { return x * x + y * y + z * z; }
    double length() const { return std::sqrt(length_sq()); }
    bool near_zero() const { return std::fabs(x) < 1e-8 && std::fabs(y) < 1e-8 && std::fabs(z) < 1e-8; }
};

using Color = Vec3;
using Point3 = Vec3;

inline Vec3 operator+(const Vec3& a, const Vec3& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(const Vec3& a, const Vec3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(const Vec3& a, const Vec3& b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
inline Vec3 operator*(double t, const Vec3& v) { return {t * v.x, t * v.y, t * v.z}; }
inline Vec3 operator*(const Vec3& v, double t) { return t * v; }
inline Vec3 operator/(const Vec3& v, double t) { return (1.0 / t) * v; }
inline double dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(const Vec3& a, const Vec3& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline Vec3 unit(const Vec3& v) { return v / v.length(); }

inline Vec3 reflect(const Vec3& v, const Vec3& n) { return v - 2 * dot(v, n) * n; }

// snell's law. etai_over_etat = ratio of refractive indices
inline Vec3 refract(const Vec3& uv, const Vec3& n, double etai_over_etat) {
    double cos_theta = std::fmin(dot(-uv, n), 1.0);
    Vec3 r_perp = etai_over_etat * (uv + cos_theta * n);
    Vec3 r_par = -std::sqrt(std::fabs(1.0 - r_perp.length_sq())) * n;
    return r_perp + r_par;
}

struct Ray {
    Point3 orig;
    Vec3 dir;
    Point3 at(double t) const { return orig + t * dir; }
};

// each thread gets its own rng, a shared one would be a data race (and slow)
struct Rng {
    uint64_t s;
    // NOTE: I originally just did s = seed * constant. neighboring pixels then got shifted
    // copies of the same sequence (pixel k's 2nd number == pixel k+1's 1st number) and the
    // cornell box came out full of horizontal streaks. scrambling the seed first fixes it.
    explicit Rng(uint64_t seed) : s(scramble(scramble(seed) ^ 0xD1B54A32D192ED03ULL)) {}
    static uint64_t scramble(uint64_t z) {
        z = (z ^ (z >> 33)) * 0xFF51AFD7ED558CCDULL;
        z = (z ^ (z >> 33)) * 0xC4CEB9FE1A85EC53ULL;
        return z ^ (z >> 33);
    }
    uint64_t next() {  // splitmix64
        uint64_t z = (s += 0x9E3779B97F4A7C15ULL);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }
    double uniform() { return (next() >> 11) * (1.0 / 9007199254740992.0); }  // [0, 1)
    double uniform(double a, double b) { return a + (b - a) * uniform(); }

    Vec3 in_unit_sphere() {
        while (true) {
            Vec3 p(uniform(-1, 1), uniform(-1, 1), uniform(-1, 1));
            if (p.length_sq() < 1) return p;
        }
    }
    Vec3 unit_vector() { return unit(in_unit_sphere()); }
    Vec3 in_unit_disk() {
        while (true) {
            Vec3 p(uniform(-1, 1), uniform(-1, 1), 0);
            if (p.length_sq() < 1) return p;
        }
    }
};

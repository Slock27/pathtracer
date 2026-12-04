#pragma once
#include "geometry.h"

struct Material {
    virtual ~Material() = default;
    // returns false if the ray is absorbed. attenuation = how much of each color survives
    virtual bool scatter(const Ray&, const Hit&, Color&, Ray&, Rng&) const { return false; }
    virtual Color emitted() const { return {0, 0, 0}; }
};

// matte surface. bounce in a random direction biased towards the normal (cosine weighted)
struct Lambertian : Material {
    Color albedo;
    explicit Lambertian(Color a) : albedo(a) {}
    bool scatter(const Ray&, const Hit& h, Color& att, Ray& out, Rng& rng) const override {
        Vec3 dir = h.normal + rng.unit_vector();
        if (dir.near_zero()) dir = h.normal;
        out = {h.p, dir};
        att = albedo;
        return true;
    }
};

// fuzz = 0 is a perfect mirror, higher = brushed metal
struct Metal : Material {
    Color albedo;
    double fuzz;
    Metal(Color a, double f) : albedo(a), fuzz(f < 1 ? f : 1) {}
    bool scatter(const Ray& in, const Hit& h, Color& att, Ray& out, Rng& rng) const override {
        Vec3 dir = unit(reflect(in.dir, h.normal)) + fuzz * rng.unit_vector();
        out = {h.p, dir};
        att = albedo;
        return dot(dir, h.normal) > 0;
    }
};

// glass/water. refracts or reflects, chosen randomly using schlick's approximation
struct Dielectric : Material {
    double ior;
    explicit Dielectric(double ior) : ior(ior) {}
    bool scatter(const Ray& in, const Hit& h, Color& att, Ray& out, Rng& rng) const override {
        att = {1, 1, 1};
        double ri = h.front_face ? 1.0 / ior : ior;
        Vec3 ud = unit(in.dir);
        double cos_t = std::fmin(dot(-ud, h.normal), 1.0);
        double sin_t = std::sqrt(1 - cos_t * cos_t);
        bool total_internal = ri * sin_t > 1.0;
        double r0 = (1 - ri) / (1 + ri);
        r0 *= r0;
        double reflectance = r0 + (1 - r0) * std::pow(1 - cos_t, 5);
        Vec3 dir = (total_internal || reflectance > rng.uniform()) ? reflect(ud, h.normal)
                                                                    : refract(ud, h.normal, ri);
        out = {h.p, dir};
        return true;
    }
};

struct Light : Material {
    Color power;
    explicit Light(Color c) : power(c) {}
    Color emitted() const override { return power; }
};

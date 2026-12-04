#pragma once
#include <algorithm>
#include <limits>
#include <memory>
#include <vector>

#include "vec3.h"

struct Material;

struct Hit {
    Point3 p;
    Vec3 normal;  // always points against the incoming ray
    double t = 0;
    bool front_face = true;
    const Material* mat = nullptr;

    void set_normal(const Ray& r, const Vec3& outward) {
        front_face = dot(r.dir, outward) < 0;
        normal = front_face ? outward : -outward;
    }
};

struct Interval {
    double lo = std::numeric_limits<double>::infinity();
    double hi = -std::numeric_limits<double>::infinity();
    Interval() = default;
    Interval(double a, double b) : lo(a), hi(b) {}
    Interval(const Interval& a, const Interval& b) : lo(std::min(a.lo, b.lo)), hi(std::max(a.hi, b.hi)) {}
    bool surrounds(double x) const { return lo < x && x < hi; }
    double size() const { return hi - lo; }
    Interval pad(double d) const { return {lo - d / 2, hi + d / 2}; }
};

// axis aligned bounding box
struct AABB {
    Interval ax[3];
    AABB() = default;
    AABB(const Point3& a, const Point3& b) {
        for (int i = 0; i < 3; i++) ax[i] = Interval(std::min(a[i], b[i]), std::max(a[i], b[i]));
        // flat boxes (like a quad lying on an axis) break the slab test, give them some thickness
        for (auto& i : ax)
            if (i.size() < 1e-4) i = i.pad(1e-4);
    }
    AABB(const AABB& a, const AABB& b) {
        for (int i = 0; i < 3; i++) ax[i] = Interval(a.ax[i], b.ax[i]);
    }
    double center(int axis) const { return 0.5 * (ax[axis].lo + ax[axis].hi); }
    int longest_axis() const {
        double s[3] = {ax[0].size(), ax[1].size(), ax[2].size()};
        return s[0] > s[1] ? (s[0] > s[2] ? 0 : 2) : (s[1] > s[2] ? 1 : 2);
    }
    double surface_area() const {
        double a = ax[0].size(), b = ax[1].size(), c = ax[2].size();
        return 2 * (a * b + b * c + c * a);
    }

    // slab test. this gets called millions of times so it's kept branch-light
    bool hit(const Ray& r, Interval t) const {
        for (int i = 0; i < 3; i++) {
            double inv = 1.0 / r.dir[i];
            double t0 = (ax[i].lo - r.orig[i]) * inv;
            double t1 = (ax[i].hi - r.orig[i]) * inv;
            if (inv < 0) std::swap(t0, t1);
            t.lo = std::max(t0, t.lo);
            t.hi = std::min(t1, t.hi);
            if (t.hi <= t.lo) return false;
        }
        return true;
    }
};

struct Hittable {
    virtual ~Hittable() = default;
    virtual bool hit(const Ray& r, Interval t, Hit& rec) const = 0;
    virtual AABB bbox() const = 0;
};

using HittablePtr = std::shared_ptr<Hittable>;

struct Sphere : Hittable {
    Point3 center;
    double radius;
    const Material* mat;
    AABB box;

    Sphere(Point3 c, double r, const Material* m) : center(c), radius(r), mat(m) {
        Vec3 rv(r, r, r);
        box = AABB(c - rv, c + rv);
    }

    bool hit(const Ray& r, Interval t, Hit& rec) const override {
        Vec3 oc = center - r.orig;
        double a = r.dir.length_sq();
        double h = dot(r.dir, oc);
        double c = oc.length_sq() - radius * radius;
        double disc = h * h - a * c;
        if (disc < 0) return false;
        double sq = std::sqrt(disc);
        double root = (h - sq) / a;
        if (!t.surrounds(root)) {
            root = (h + sq) / a;
            if (!t.surrounds(root)) return false;
        }
        rec.t = root;
        rec.p = r.at(root);
        rec.set_normal(r, (rec.p - center) / radius);
        rec.mat = mat;
        return true;
    }
    AABB bbox() const override { return box; }
};

// parallelogram: corner Q plus edges u and v. used for the walls and lights of the cornell box
struct Quad : Hittable {
    Point3 Q;
    Vec3 u, v, w, normal;
    double D;
    const Material* mat;
    AABB box;

    Quad(Point3 Q, Vec3 u, Vec3 v, const Material* m) : Q(Q), u(u), v(v), mat(m) {
        Vec3 n = cross(u, v);
        normal = unit(n);
        D = dot(normal, Q);
        w = n / dot(n, n);
        box = AABB(AABB(Q, Q + u + v), AABB(Q + u, Q + v));
    }

    bool hit(const Ray& r, Interval t, Hit& rec) const override {
        double denom = dot(normal, r.dir);
        if (std::fabs(denom) < 1e-8) return false;  // parallel to the plane
        double root = (D - dot(normal, r.orig)) / denom;
        if (!t.surrounds(root)) return false;
        Point3 p = r.at(root);
        Vec3 planar = p - Q;
        double a = dot(w, cross(planar, v));
        double b = dot(w, cross(u, planar));
        if (a < 0 || a > 1 || b < 0 || b > 1) return false;
        rec.t = root;
        rec.p = p;
        rec.mat = mat;
        rec.set_normal(r, normal);
        return true;
    }
    AABB bbox() const override { return box; }
};

// plain list, checks every object. used as the "no BVH" baseline in the benchmark
struct HittableList : Hittable {
    std::vector<HittablePtr> objects;
    AABB box;

    void add(HittablePtr obj) {
        box = objects.empty() ? obj->bbox() : AABB(box, obj->bbox());
        objects.push_back(std::move(obj));
    }
    bool hit(const Ray& r, Interval t, Hit& rec) const override {
        bool any = false;
        for (const auto& o : objects)
            if (o->hit(r, t, rec)) {
                any = true;
                t.hi = rec.t;
            }
        return any;
    }
    AABB bbox() const override { return box; }
};

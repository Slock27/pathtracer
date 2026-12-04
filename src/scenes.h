#pragma once
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "camera.h"
#include "material.h"

struct Scene {
    std::vector<HittablePtr> objects;
    std::vector<std::unique_ptr<Material>> materials;  // scene owns materials, objects just point at them
    CameraSettings cam;
    bool sky = true;  // gradient sky vs black void (cornell box is lit only by its lamp)

    template <class M, class... A>
    const Material* mat(A&&... args) {
        materials.push_back(std::make_unique<M>(std::forward<A>(args)...));
        return materials.back().get();
    }
    void add(HittablePtr h) { objects.push_back(std::move(h)); }
    void box(Point3 a, Point3 b, const Material* m) {  // 6 quads
        Point3 lo(std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z));
        Point3 hi(std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z));
        Vec3 dx(hi.x - lo.x, 0, 0), dy(0, hi.y - lo.y, 0), dz(0, 0, hi.z - lo.z);
        add(std::make_shared<Quad>(Point3(lo.x, lo.y, hi.z), dx, dy, m));
        add(std::make_shared<Quad>(Point3(hi.x, lo.y, hi.z), -dz, dy, m));
        add(std::make_shared<Quad>(Point3(hi.x, lo.y, lo.z), -dx, dy, m));
        add(std::make_shared<Quad>(Point3(lo.x, lo.y, lo.z), dz, dy, m));
        add(std::make_shared<Quad>(Point3(lo.x, hi.y, hi.z), dx, -dz, m));
        add(std::make_shared<Quad>(Point3(lo.x, lo.y, lo.z), dx, dz, m));
    }
};

// lots of small random spheres + 3 big feature spheres. good stress test for the BVH
inline Scene spheres_scene(int grid = 11) {
    Scene s;
    Rng rng(42);
    s.add(std::make_shared<Sphere>(Point3(0, -1000, 0), 1000, s.mat<Lambertian>(Color(0.5, 0.5, 0.5))));
    for (int a = -grid; a < grid; a++)
        for (int b = -grid; b < grid; b++) {
            double pick = rng.uniform();
            Point3 c(a + 0.9 * rng.uniform(), 0.2, b + 0.9 * rng.uniform());
            if ((c - Point3(4, 0.2, 0)).length() < 0.9) continue;
            const Material* m;
            if (pick < 0.75) {
                Color col(rng.uniform() * rng.uniform(), rng.uniform() * rng.uniform(), rng.uniform() * rng.uniform());
                m = s.mat<Lambertian>(col);
            } else if (pick < 0.92) {
                m = s.mat<Metal>(Color(rng.uniform(0.5, 1), rng.uniform(0.5, 1), rng.uniform(0.5, 1)), rng.uniform(0, 0.4));
            } else {
                m = s.mat<Dielectric>(1.5);
            }
            s.add(std::make_shared<Sphere>(c, 0.2, m));
        }
    s.add(std::make_shared<Sphere>(Point3(0, 1, 0), 1.0, s.mat<Dielectric>(1.5)));
    s.add(std::make_shared<Sphere>(Point3(-4, 1, 0), 1.0, s.mat<Lambertian>(Color(0.4, 0.2, 0.1))));
    s.add(std::make_shared<Sphere>(Point3(4, 1, 0), 1.0, s.mat<Metal>(Color(0.7, 0.6, 0.5), 0.0)));
    s.cam = {{13, 2, 3}, {0, 0, 0}, {0, 1, 0}, 20, 0.1, 10};
    return s;
}

// classic cornell box: red/green walls, one ceiling light. everything you see is indirect light
inline Scene cornell_scene() {
    Scene s;
    s.sky = false;
    auto red = s.mat<Lambertian>(Color(.65, .05, .05));
    auto white = s.mat<Lambertian>(Color(.73, .73, .73));
    auto green = s.mat<Lambertian>(Color(.12, .45, .15));
    auto light = s.mat<Light>(Color(15, 15, 15));
    s.add(std::make_shared<Quad>(Point3(555, 0, 0), Vec3(0, 555, 0), Vec3(0, 0, 555), green));
    s.add(std::make_shared<Quad>(Point3(0, 0, 0), Vec3(0, 555, 0), Vec3(0, 0, 555), red));
    s.add(std::make_shared<Quad>(Point3(343, 554, 332), Vec3(-130, 0, 0), Vec3(0, 0, -105), light));
    s.add(std::make_shared<Quad>(Point3(0, 0, 0), Vec3(555, 0, 0), Vec3(0, 0, 555), white));
    s.add(std::make_shared<Quad>(Point3(555, 555, 555), Vec3(-555, 0, 0), Vec3(0, 0, -555), white));
    s.add(std::make_shared<Quad>(Point3(0, 0, 555), Vec3(555, 0, 0), Vec3(0, 555, 0), white));
    s.box(Point3(265, 0, 295), Point3(430, 330, 460), white);
    s.add(std::make_shared<Sphere>(Point3(190, 90, 190), 90, s.mat<Dielectric>(1.5)));
    s.cam = {{278, 278, -800}, {278, 278, 0}, {0, 1, 0}, 40, 0, 10};
    return s;
}

// glowing spheres at night. shows emissive materials + metal reflections
inline Scene neon_scene() {
    Scene s;
    s.sky = false;
    s.add(std::make_shared<Sphere>(Point3(0, -1000, 0), 1000, s.mat<Metal>(Color(0.35, 0.35, 0.4), 0.15)));
    // kept these under ~2.5, brighter than that and the soft clip turns every color white
    Color cols[] = {{2.4, 0.35, 0.5}, {0.3, 1.5, 2.4}, {2.4, 1.5, 0.25}, {0.5, 2.2, 0.6}};
    for (int i = 0; i < 4; i++)
        s.add(std::make_shared<Sphere>(Point3(-4.5 + 3 * i, 0.6, -1 + (i % 2) * 2), 0.6, s.mat<Light>(cols[i])));
    s.add(std::make_shared<Sphere>(Point3(-1.5, 1.2, 1.8), 1.2, s.mat<Dielectric>(1.5)));
    s.add(std::make_shared<Sphere>(Point3(1.8, 1.0, 2.2), 1.0, s.mat<Metal>(Color(0.9, 0.9, 0.9), 0.0)));
    s.add(std::make_shared<Quad>(Point3(-8, 6, -4), Vec3(16, 0, 0), Vec3(0, 0, 3), s.mat<Light>(Color(0.6, 0.6, 0.8))));
    s.cam = {{0, 2.5, 11}, {0, 0.8, 0}, {0, 1, 0}, 35, 0.15, 10.5};
    return s;
}

inline const std::map<std::string, std::function<Scene()>>& scene_registry() {
    static const std::map<std::string, std::function<Scene()>> reg = {
        {"spheres", [] { return spheres_scene(); }},
        {"cornell", cornell_scene},
        {"neon", neon_scene},
    };
    return reg;
}

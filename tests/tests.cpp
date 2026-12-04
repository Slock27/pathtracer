// tiny test runner, didn't want to pull in a whole framework for this
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#include "../src/bvh.h"
#include "../src/render.h"
#include "../src/scenes.h"

static int failures = 0;
#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            std::printf("    FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);  \
            failures++;                                                      \
        }                                                                    \
    } while (0)

static bool near(double a, double b, double eps = 1e-6) { return std::fabs(a - b) < eps; }

void test_sphere_hit() {
    Lambertian m(Color(1, 1, 1));
    Sphere s(Point3(0, 0, -5), 1, &m);
    Hit h;
    CHECK(s.hit(Ray{{0, 0, 0}, {0, 0, -1}}, Interval(0.001, 1e9), h));
    CHECK(near(h.t, 4.0));
    CHECK(near(h.normal.z, 1.0));  // facing back toward the camera
    CHECK(!s.hit(Ray{{0, 0, 0}, {0, 1, 0}}, Interval(0.001, 1e9), h));
}

void test_ray_inside_sphere_hits_far_side() {
    Lambertian m(Color(1, 1, 1));
    Sphere s(Point3(0, 0, 0), 2, &m);
    Hit h;
    CHECK(s.hit(Ray{{0, 0, 0}, {1, 0, 0}}, Interval(0.001, 1e9), h));
    CHECK(near(h.t, 2.0));
    CHECK(!h.front_face);
}

void test_quad_hit_and_miss() {
    Lambertian m(Color(1, 1, 1));
    Quad q(Point3(-1, -1, -3), Vec3(2, 0, 0), Vec3(0, 2, 0), &m);
    Hit h;
    CHECK(q.hit(Ray{{0, 0, 0}, {0, 0, -1}}, Interval(0.001, 1e9), h));
    CHECK(near(h.t, 3.0));
    CHECK(!q.hit(Ray{{5, 0, 0}, {0, 0, -1}}, Interval(0.001, 1e9), h));     // outside the edges
    CHECK(!q.hit(Ray{{0, 0, 0}, {1, 0, 0}}, Interval(0.001, 1e9), h));      // parallel
}

void test_aabb() {
    AABB b(Point3(-1, -1, -1), Point3(1, 1, 1));
    CHECK(b.hit(Ray{{0, 0, -5}, {0, 0, 1}}, Interval(0, 1e9)));
    CHECK(!b.hit(Ray{{3, 0, -5}, {0, 0, 1}}, Interval(0, 1e9)));
    CHECK(!b.hit(Ray{{0, 0, -5}, {0, 0, 1}}, Interval(0, 2)));  // box is past t=2
}

// the important one: BVH has to give the exact same closest hit as checking everything
void test_bvh_matches_brute_force() {
    Scene s = spheres_scene();
    HittableList list;
    for (auto& o : s.objects) list.add(o);
    BVHNode bvh(s.objects);
    Rng rng(7);
    int mismatches = 0, hits = 0;
    for (int i = 0; i < 20000; i++) {
        Ray r{Point3(rng.uniform(-12, 12), rng.uniform(0.1, 4), rng.uniform(-12, 12)), rng.unit_vector()};
        Hit a, b;
        bool ha = list.hit(r, Interval(0.001, 1e30), a);
        bool hb = bvh.hit(r, Interval(0.001, 1e30), b);
        if (ha != hb || (ha && !near(a.t, b.t, 1e-9))) mismatches++;
        hits += ha;
    }
    CHECK(mismatches == 0);
    CHECK(hits > 1000);
}

void test_refract_straight_through() {
    Vec3 out = refract(Vec3(0, 0, -1), Vec3(0, 0, 1), 1.0 / 1.5);
    CHECK(near(out.z, -1.0) && near(out.x, 0.0));
}

void test_render_is_deterministic_across_thread_counts() {
    Scene s = cornell_scene();
    BVHNode bvh(s.objects);
    RenderSettings rs;
    rs.width = 32; rs.height = 32; rs.spp = 4; rs.quiet = true;
    rs.threads = 1;
    auto a = render(bvh, s.cam, s.sky, rs);
    rs.threads = 4;
    auto b = render(bvh, s.cam, s.sky, rs);
    bool same = true;
    for (size_t i = 0; i < a.size(); i++)
        if (!near(a[i].x, b[i].x) || !near(a[i].y, b[i].y) || !near(a[i].z, b[i].z)) same = false;
    CHECK(same);
}

void test_cornell_not_black() {
    Scene s = cornell_scene();
    BVHNode bvh(s.objects);
    RenderSettings rs;
    rs.width = 24; rs.height = 24; rs.spp = 8; rs.quiet = true;
    auto img = render(bvh, s.cam, s.sky, rs);
    double total = 0;
    for (auto& c : img) total += c.x + c.y + c.z;
    CHECK(total / img.size() > 0.05);  // light actually bounces around
}

int main() {
    std::vector<std::pair<std::string, std::function<void()>>> tests = {
        {"sphere hit", test_sphere_hit},
        {"ray inside sphere", test_ray_inside_sphere_hits_far_side},
        {"quad hit/miss", test_quad_hit_and_miss},
        {"aabb slab test", test_aabb},
        {"bvh == brute force", test_bvh_matches_brute_force},
        {"refraction", test_refract_straight_through},
        {"deterministic across threads", test_render_is_deterministic_across_thread_counts},
        {"cornell box gets light", test_cornell_not_black},
    };
    for (auto& [name, fn] : tests) {
        int before = failures;
        fn();
        std::printf("%s %s\n", failures == before ? "  ok  " : "  FAIL", name.c_str());
    }
    std::printf("\n%s (%d failures)\n", failures ? "FAILED" : "all passed", failures);
    return failures ? 1 : 0;
}

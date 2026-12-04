#pragma once
#include <atomic>
#include <chrono>
#include <cstdio>
#include <thread>
#include <vector>

#include "camera.h"
#include "material.h"

struct RenderSettings {
    int width = 800, height = 450;
    int spp = 100;        // samples per pixel
    int max_depth = 50;
    int threads = 0;      // 0 = all cores
    bool quiet = false;
};

struct RenderStats {
    double seconds = 0;
    uint64_t rays = 0;
};

inline Color sky(const Ray& r) {
    double a = 0.5 * (unit(r.dir).y + 1.0);
    return (1.0 - a) * Color(1, 1, 1) + a * Color(0.5, 0.7, 1.0);
}

// iterative instead of recursive. throughput = how much light can still make it back to the camera
inline Color trace(Ray r, const Hittable& world, bool use_sky, int max_depth, Rng& rng, uint64_t& rays) {
    Color out(0, 0, 0), throughput(1, 1, 1);
    for (int depth = 0; depth < max_depth; depth++) {
        rays++;
        Hit h;
        // t starts at 0.001 not 0, otherwise a ray re-hits the surface it just left ("shadow acne")
        if (!world.hit(r, Interval(0.001, 1e30), h)) {
            if (use_sky) out += throughput * sky(r);
            break;
        }
        out += throughput * h.mat->emitted();
        Color att;
        Ray scattered;
        if (!h.mat->scatter(r, h, att, scattered, rng)) break;
        throughput = throughput * att;

        // russian roulette: after a few bounces randomly kill dim paths, and boost the survivors
        // so the average stays the same. saves a lot of time on paths that barely contribute
        if (depth > 3) {
            double p = std::fmax(throughput.x, std::fmax(throughput.y, throughput.z));
            if (rng.uniform() > p) break;
            throughput *= 1.0 / p;
        }
        r = scattered;
    }
    return out;
}

// splits the image into 16x16 tiles, threads grab the next tile from an atomic counter.
// tiles > rows because rows near the top (sky) are way cheaper than rows with glass in them
inline std::vector<Color> render(const Hittable& world, const CameraSettings& cs, bool use_sky,
                                 const RenderSettings& rs, RenderStats* stats = nullptr) {
    Camera cam(cs, double(rs.width) / rs.height);
    std::vector<Color> img(rs.width * rs.height);
    const int T = 16;
    int tx = (rs.width + T - 1) / T, ty = (rs.height + T - 1) / T, n_tiles = tx * ty;
    std::atomic<int> next{0}, done{0};
    std::atomic<uint64_t> total_rays{0};

    int n_threads = rs.threads > 0 ? rs.threads : std::max(1u, std::thread::hardware_concurrency());
    auto t0 = std::chrono::steady_clock::now();
    auto worker = [&](int tid) {
        uint64_t rays = 0;
        for (int tile; (tile = next++) < n_tiles;) {
            int x0 = (tile % tx) * T, y0 = (tile / tx) * T;
            for (int y = y0; y < std::min(y0 + T, rs.height); y++)
                for (int x = x0; x < std::min(x0 + T, rs.width); x++) {
                    // seed per pixel so the image is the same no matter how many threads
                    Rng rng(uint64_t(y) * rs.width + x + 1);
                    Color c(0, 0, 0);
                    for (int s = 0; s < rs.spp; s++) {
                        double u = (x + rng.uniform()) / (rs.width - 1);
                        double v = (rs.height - 1 - y + rng.uniform()) / (rs.height - 1);
                        c += trace(cam.get_ray(u, v, rng), world, use_sky, rs.max_depth, rng, rays);
                    }
                    img[y * rs.width + x] = c / rs.spp;
                }
            int d = ++done;
            if (!rs.quiet && tid == 0)
                std::fprintf(stderr, "\r  %3d%%", 100 * d / n_tiles);
        }
        total_rays += rays;
    };
    std::vector<std::thread> pool;
    for (int i = 0; i < n_threads; i++) pool.emplace_back(worker, i);
    for (auto& t : pool) t.join();
    if (!rs.quiet) std::fprintf(stderr, "\r  100%%\n");

    if (stats) {
        stats->seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        stats->rays = total_rays;
    }
    return img;
}

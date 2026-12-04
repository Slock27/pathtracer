// usage:
//   ./pathtracer --scene cornell --width 600 --height 600 --spp 500 --out renders/cornell.png
//   ./pathtracer --scene spheres --no-bvh      (to see how slow it is without the BVH)

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "bvh.h"
#include "render.h"
#include "scenes.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../third_party/stb_image_write.h"

static unsigned char to_byte(double c) {
    if (c != c) c = 0;           // NaN check, one bad sample shouldn't make a black pixel
    // soft clip: leave normal values alone, smoothly squash anything brighter than 0.8
    // (plain reinhard c/(1+c) made the sky scenes look grey and washed out)
    if (c > 0.8) c = 0.8 + 0.2 * (1.0 - std::exp(-(c - 0.8) / 0.2));
    c = std::sqrt(c);            // gamma 2
    return (unsigned char)(255.999 * std::clamp(c, 0.0, 0.999));
}

int main(int argc, char** argv) {
    std::string scene_name = "spheres", out = "render.png";
    RenderSettings rs;
    bool use_bvh = true;
    int grid = 11;  // only used by the spheres scene: (2*grid)^2 small spheres
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        auto next = [&]() -> const char* {
            if (i + 1 >= argc) { std::fprintf(stderr, "missing value for %s\n", a.c_str()); std::exit(1); }
            return argv[++i];
        };
        if (a == "--scene") scene_name = next();
        else if (a == "--width") rs.width = std::atoi(next());
        else if (a == "--height") rs.height = std::atoi(next());
        else if (a == "--spp") rs.spp = std::atoi(next());
        else if (a == "--depth") rs.max_depth = std::atoi(next());
        else if (a == "--threads") rs.threads = std::atoi(next());
        else if (a == "--out") out = next();
        else if (a == "--no-bvh") use_bvh = false;
        else if (a == "--grid") grid = std::atoi(next());
        else if (a == "--quiet") rs.quiet = true;
        else {
            std::fprintf(stderr, "unknown arg %s\n", a.c_str());
            return 1;
        }
    }
    auto& reg = scene_registry();
    if (!reg.count(scene_name)) {
        std::fprintf(stderr, "unknown scene '%s'. options:", scene_name.c_str());
        for (auto& [k, _] : reg) std::fprintf(stderr, " %s", k.c_str());
        std::fprintf(stderr, "\n");
        return 1;
    }

    Scene scene = scene_name == "spheres" ? spheres_scene(grid) : reg.at(scene_name)();
    HittablePtr world;
    if (use_bvh) {
        world = std::make_shared<BVHNode>(scene.objects);
    } else {
        auto list = std::make_shared<HittableList>();
        for (auto& o : scene.objects) list->add(o);
        world = list;
    }

    std::fprintf(stderr, "%s: %zu objects, %dx%d, %d spp, bvh=%s\n", scene_name.c_str(), scene.objects.size(),
                 rs.width, rs.height, rs.spp, use_bvh ? "on" : "off");
    RenderStats st;
    auto img = render(*world, scene.cam, scene.sky, rs, &st);
    std::fprintf(stderr, "done in %.2fs, %.2f M rays/s\n", st.seconds, st.rays / st.seconds / 1e6);
    // machine readable line for the benchmark script
    std::printf("%s,%zu,%d,%d,%d,%d,%.4f,%llu\n", scene_name.c_str(), scene.objects.size(), use_bvh, rs.threads,
                rs.width * rs.height, rs.spp, st.seconds, (unsigned long long)st.rays);

    std::vector<unsigned char> px(rs.width * rs.height * 3);
    for (size_t i = 0; i < img.size(); i++) {
        px[3 * i] = to_byte(img[i].x);
        px[3 * i + 1] = to_byte(img[i].y);
        px[3 * i + 2] = to_byte(img[i].z);
    }
    if (!stbi_write_png(out.c_str(), rs.width, rs.height, 3, px.data(), rs.width * 3)) {
        std::fprintf(stderr, "failed to write %s\n", out.c_str());
        return 1;
    }
    std::fprintf(stderr, "saved %s\n", out.c_str());
    return 0;
}

# pathtracer

![build](https://github.com/Slock27/pathtracer/actions/workflows/build.yml/badge.svg)

A physically based path tracer in C++17, with no graphics libraries. It renders images by simulating how light bounces around a scene.

![spheres](renders/spheres.png)

I use Unity at my research job and wanted to understand what's actually happening under the hood when a renderer makes light look real. I started from Peter Shirley's [Ray Tracing in One Weekend](https://raytracing.github.io/) series, then added the parts I was most curious about: a BVH, multithreading, quads and area lights, and a benchmark.

<p align="center">
  <img src="renders/cornell.png" width="45%">
  <img src="renders/neon.png" width="53%">
</p>

The Cornell box (left) is lit only by the ceiling light. Notice the red and green bleeding onto the white walls, and the bright spot under the glass ball where it focuses light (a caustic). None of that is programmed in; it falls out of simulating the bounces.

## What it does

- **Materials:** matte (Lambertian), metal with adjustable roughness, glass (refraction + Fresnel reflection via Schlick's approximation), and emissive lights
- **Shapes:** spheres and quads (the Cornell box is built from quads)
- **Camera:** adjustable field of view + depth of field (the blurry foreground in the spheres render)
- **BVH acceleration** using the surface area heuristic (details below)
- **Multithreaded** with tiles pulled from an atomic counter, and output is identical no matter how many threads
- **Russian roulette** path termination: after 4 bounces, dim paths get randomly killed and the survivors boosted to keep it unbiased
- PNG output through [stb_image_write](https://github.com/nothings/stb) (the only dependency, one header)

## BVH: why it matters

Without acceleration, every ray gets tested against every object, so render time grows linearly with scene size. A BVH (bounding volume hierarchy) puts objects into a tree of boxes, and a ray that misses a box skips everything inside it.

![bvh speedup](bench/bvh_speedup.png)

| objects | brute force | BVH | speedup |
|---|---|---|---|
| 20 | 0.049s | 0.049s | 1.0x |
| 197 | 0.177s | 0.080s | 2.2x |
| 485 | 0.440s | 0.091s | 4.9x |
| 1025 | 1.033s | 0.098s | **10.5x** |

(160×90, 8 samples per pixel, 1 thread.) Brute force grows linearly while the BVH barely moves. At 20 objects there's no difference, because the tree overhead cancels out the savings.

I split nodes with a bucketed **surface area heuristic**: for each node I try 11 split positions along the longest axis and pick the one that minimizes (area × object count) on both sides. That gives tighter boxes than just splitting in the middle.

**Threads:** 2 threads were 1.83x faster than 1 (0.646s → 0.353s) on my 2-core machine. Each thread grabs 16×16 tiles instead of whole rows, because some rows (sky) are much cheaper than others (glass), so tiles balance the work better.

## Bugs that taught me things

**Horizontal streaks in the Cornell box.** My random number generator was seeded per pixel with `seed * constant`. That meant pixel k's second random number was exactly pixel k+1's first one, so neighboring pixels' noise lined up into stripes. I fixed it by scrambling the seed with a hash first (see `Rng` in `vec3.h`).

**Washed out colors.** I used Reinhard tone mapping (`c / (1 + c)`) so bright lights wouldn't clip, but it also dimmed normal colors and the sky scene looked grey. I switched to a soft clip that leaves values under 0.8 alone and only compresses the highlights.

**Shadow acne.** Rays bouncing off a surface would sometimes hit the same surface again because of floating point error, which made dark speckles everywhere. Starting rays at t = 0.001 instead of 0 fixes it.

## Tests

`tests/tests.cpp` has a small test runner (I didn't want a whole framework for this):
- ray/sphere, ray/quad and ray/box intersections, including a ray starting inside a sphere
- **the BVH returns exactly the same closest hit as brute force on 20,000 random rays**
- refraction math
- the render is pixel-identical with 1 thread vs 4 threads (checks the per-pixel seeding)
- the Cornell box actually receives light

GitHub Actions builds and runs them on every push.

## Build and run

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/tests

./build/pathtracer --scene spheres --width 1200 --height 675 --spp 300 --out renders/spheres.png
./build/pathtracer --scene cornell --width 600 --height 600 --spp 1200 --out renders/cornell.png
./build/pathtracer --scene neon    --width 1200 --height 675 --spp 500 --out renders/neon.png

./build/pathtracer --scene spheres --no-bvh      # see how slow it is without the BVH
python bench/benchmark.py && python bench/plot.py
```

Render times on a 2-core machine: spheres 151s, neon 48s, Cornell box 312s (1200 samples per pixel).

## Code layout

```
src/
  vec3.h       vectors, rays, random numbers
  geometry.h   spheres, quads, bounding boxes, intersection tests
  bvh.h        the BVH + SAH splitting
  material.h   lambertian, metal, glass, light
  camera.h     camera with depth of field
  render.h     the path tracing loop, russian roulette, multithreading
  scenes.h     the 3 scenes
  main.cpp     command line + png output
tests/tests.cpp
bench/         benchmark + chart
```

About 870 lines total.

## What I'd add next

- **Light sampling (next event estimation).** The Cornell box is still a bit grainy at 1200 samples because rays only find the light by luck. Aiming some rays straight at the light would cut the noise a lot.
- Triangle meshes, so I can load a model (the Stanford bunny)
- SIMD for the box tests
- A version in Unity or a compute shader to compare speeds

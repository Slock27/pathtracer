#pragma once
// bounding volume hierarchy. instead of testing a ray against every object (O(n)),
// put objects in a tree of boxes and skip whole branches the ray misses (~O(log n)).
//
// I split using the surface area heuristic (SAH) with buckets: try a few split positions
// along the longest axis and pick the one with the lowest expected cost. it's a bit
// slower to build than splitting at the middle but noticeably faster to trace.

#include <algorithm>
#include <vector>

#include "geometry.h"

class BVHNode : public Hittable {
   public:
    BVHNode(std::vector<HittablePtr> objs) : BVHNode(objs, 0, objs.size()) {}

    BVHNode(std::vector<HittablePtr>& objs, size_t start, size_t end) {
        AABB all;
        bool first = true;
        for (size_t i = start; i < end; i++) {
            all = first ? objs[i]->bbox() : AABB(all, objs[i]->bbox());
            first = false;
        }
        box_ = all;
        size_t n = end - start;
        if (n == 1) {
            left_ = right_ = objs[start];
            return;
        }
        if (n == 2) {
            left_ = objs[start];
            right_ = objs[start + 1];
            return;
        }

        int axis = all.longest_axis();
        auto cmp = [axis](const HittablePtr& a, const HittablePtr& b) {
            return a->bbox().center(axis) < b->bbox().center(axis);
        };
        std::sort(objs.begin() + start, objs.begin() + end, cmp);

        size_t mid = start + n / 2;
        if (n > 4) mid = sah_split(objs, start, end, all);

        left_ = std::make_shared<BVHNode>(objs, start, mid);
        right_ = std::make_shared<BVHNode>(objs, mid, end);
    }

    bool hit(const Ray& r, Interval t, Hit& rec) const override {
        if (!box_.hit(r, t)) return false;
        bool hit_left = left_->hit(r, t, rec);
        // if the left side hit something, the right side only matters if it's closer
        bool hit_right = right_->hit(r, Interval(t.lo, hit_left ? rec.t : t.hi), rec);
        return hit_left || hit_right;
    }
    AABB bbox() const override { return box_; }

   private:
    HittablePtr left_, right_;
    AABB box_;

    // objects are already sorted along the axis, so evaluate cost of splitting after
    // each of ~12 evenly spaced positions. cost ~ area(left)*count(left) + area(right)*count(right)
    static size_t sah_split(std::vector<HittablePtr>& objs, size_t start, size_t end, const AABB& parent) {
        size_t n = end - start;
        const int buckets = 12;
        double best_cost = 1e30;
        size_t best = start + n / 2;
        for (int b = 1; b < buckets; b++) {
            size_t split = start + n * b / buckets;
            if (split == start || split == end) continue;
            AABB l = objs[start]->bbox(), r = objs[split]->bbox();
            for (size_t i = start + 1; i < split; i++) l = AABB(l, objs[i]->bbox());
            for (size_t i = split + 1; i < end; i++) r = AABB(r, objs[i]->bbox());
            double cost = l.surface_area() * (split - start) + r.surface_area() * (end - split);
            if (cost < best_cost) {
                best_cost = cost;
                best = split;
            }
        }
        (void)parent;
        return best;
    }
};

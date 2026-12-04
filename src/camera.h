#pragma once
#include "vec3.h"

struct CameraSettings {
    Point3 from{0, 0, 1}, at{0, 0, 0};
    Vec3 up{0, 1, 0};
    double vfov = 40;          // degrees
    double aperture = 0;       // 0 = everything in focus
    double focus_dist = 10;
};

class Camera {
   public:
    Camera(const CameraSettings& s, double aspect) {
        double h = std::tan(s.vfov * M_PI / 180 / 2);
        double vh = 2 * h * s.focus_dist, vw = aspect * vh;
        w_ = unit(s.from - s.at);
        u_ = unit(cross(s.up, w_));
        v_ = cross(w_, u_);
        origin_ = s.from;
        horiz_ = vw * u_;
        vert_ = vh * v_;
        corner_ = origin_ - horiz_ / 2 - vert_ / 2 - s.focus_dist * w_;
        lens_radius_ = s.aperture / 2;
    }

    // s, t in [0,1] across the image. depth of field = jitter the ray origin on a disk
    Ray get_ray(double s, double t, Rng& rng) const {
        Vec3 rd = lens_radius_ * rng.in_unit_disk();
        Vec3 offset = u_ * rd.x + v_ * rd.y;
        return {origin_ + offset, corner_ + s * horiz_ + t * vert_ - origin_ - offset};
    }

   private:
    Point3 origin_, corner_;
    Vec3 horiz_, vert_, u_, v_, w_;
    double lens_radius_;
};

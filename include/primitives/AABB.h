#ifndef AABB_H
#define AABB_H

#include "../math/Vec3.h"
#include "../math/Ray.h"
#include <float.h>

struct AABB {
    Vec3 bmin, bmax;

    __host__ __device__ AABB() : bmin(FLT_MAX, FLT_MAX, FLT_MAX), bmax(-FLT_MAX, -FLT_MAX, -FLT_MAX) {}
    __host__ __device__ AABB(const Vec3& min, const Vec3& max) : bmin(min), bmax(max) {}

    // Expand box to include a point
    __host__ void grow(const Vec3& p) {
        bmin.x = fminf(bmin.x, p.x); bmin.y = fminf(bmin.y, p.y); bmin.z = fminf(bmin.z, p.z);
        bmax.x = fmaxf(bmax.x, p.x); bmax.y = fmaxf(bmax.y, p.y); bmax.z = fmaxf(bmax.z, p.z);
    }

    // Expand box to include another box
    __host__ void grow(const AABB& b) {
        if (b.bmin.x != FLT_MAX) { grow(b.bmin); grow(b.bmax); }
    }

    // Fast GPU intersection (Slab Method)
    __device__ bool intersect(const Ray& ray, float& tMinOut) const {
        float tx1 = (bmin.x - ray.origin.x) / ray.direction.x;
        float tx2 = (bmax.x - ray.origin.x) / ray.direction.x;
        float tmin = fminf(tx1, tx2);
        float tmax = fmaxf(tx1, tx2);

        float ty1 = (bmin.y - ray.origin.y) / ray.direction.y;
        float ty2 = (bmax.y - ray.origin.y) / ray.direction.y;
        tmin = fmaxf(tmin, fminf(ty1, ty2));
        tmax = fminf(tmax, fmaxf(ty1, ty2));

        float tz1 = (bmin.z - ray.origin.z) / ray.direction.z;
        float tz2 = (bmax.z - ray.origin.z) / ray.direction.z;
        tmin = fmaxf(tmin, fminf(tz1, tz2));
        tmax = fminf(tmax, fmaxf(tz1, tz2));

        tMinOut = tmin;
        return tmax >= tmin && tmax > 0.0f;
    }
};

#endif

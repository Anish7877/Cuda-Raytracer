#ifndef TRIANGLE_H
#define TRIANGLE_H

#include "../math/Vec3.h"
#include "../math/Ray.h"
#include "Material.h"
#include "AABB.h"

struct Triangle {
        Vec3 v0, v1, v2;
        Material material;

        __host__ __device__ Triangle() {}
        __host__ __device__ Triangle(Vec3 v0, Vec3 v1, Vec3 v2, Material m)
                : v0(v0), v1(v1), v2(v2), material(m) {}

        __host__ AABB getBounds() const {
            AABB box;
            box.grow(v0); box.grow(v1); box.grow(v2);
            return box;
        }

        __host__ Vec3 getCentroid() const {
            return (v0 + v1 + v2) * (1.0f / 3.0f);
        }

        // Möller–Trumbore ray-triangle intersection
        __device__ bool intersect(const Ray& ray, float& t, Vec3& normal) const {
                const float EPSILON = 0.0000001f;
                Vec3 edge1 = v1 - v0;
                Vec3 edge2 = v2 - v0;
                Vec3 h = ray.direction.cross(edge2);
                float a = edge1.dot(h);

                // If a is near zero, ray is parallel to the triangle
                if (a > -EPSILON && a < EPSILON) return false;

                float f = 1.0f / a;
                Vec3 s = ray.origin - v0;
                float u = f * s.dot(h);

                if (u < 0.0f || u > 1.0f) return false;

                Vec3 q = s.cross(edge1);
                float v = f * ray.direction.dot(q);

                if (v < 0.0f || u + v > 1.0f) return false;

                // At this stage we can compute t to find out where the intersection point is on the line.
                float t_val = f * edge2.dot(q);
                if (t_val > EPSILON) {
                        t = t_val;
                        // Compute flat face normal
                        normal = edge1.cross(edge2).normalize();
                        return true;
                }
                return false;
        }
};

#endif

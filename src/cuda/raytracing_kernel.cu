#include "cuda/raytracing_kernel.h"
#include "math/Vec3.h"
#include "math/Ray.h"
#include "primitives/Sphere.h"
#include "primitives/Plane.h"
#include <cuda_runtime.h>
#include <curand_kernel.h>
#include <float.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define MAX_RAY_DEPTH 4
#define EPSILON 0.001f

__device__ Vec3 reflect(const Vec3& incident, const Vec3& normal) {
        return incident - normal * (2.0f * incident.dot(normal));
}

__device__ Vec3 rotateInverse(Vec3 v, Vec3 rad) {
        float tx, ty, tz;
        tx = v.x * cosf(-rad.z) - v.y * sinf(-rad.z);
        ty = v.x * sinf(-rad.z) + v.y * cosf(-rad.z);
        v.x = tx; v.y = ty;
        tx = v.x * cosf(-rad.y) + v.z * sinf(-rad.y);
        tz = -v.x * sinf(-rad.y) + v.z * cosf(-rad.y);
        v.x = tx; v.z = tz;
        ty = v.y * cosf(-rad.x) - v.z * sinf(-rad.x);
        tz = v.y * sinf(-rad.x) + v.z * cosf(-rad.x);
        v.y = ty; v.z = tz;
        return v;
}

__device__ Vec3 rotateForward(Vec3 v, Vec3 rad) {
        float tx, ty, tz;
        ty = v.y * cosf(rad.x) - v.z * sinf(rad.x);
        tz = v.y * sinf(rad.x) + v.z * cosf(rad.x);
        v.y = ty; v.z = tz;
        tx = v.x * cosf(rad.y) + v.z * sinf(rad.y);
        tz = -v.x * sinf(rad.y) + v.z * cosf(rad.y);
        v.x = tx; v.z = tz;
        tx = v.x * cosf(rad.z) - v.y * sinf(rad.z);
        ty = v.x * sinf(rad.z) + v.y * cosf(rad.z);
        v.x = tx; v.y = ty;
        return v;
}

__device__ bool intersectScene(const Ray& ray, const SceneData* scene, float& minT,
                Vec3& hitPoint, Vec3& normal, Material& material) {
        minT = FLT_MAX;
        bool hit = false;


        for (int i = 0; i < scene->numSpheres && i < 10; i++) {
                if (scene->spheres[i].material.type == EMISSIVE) {
                        continue;
                }
                float t;
                Vec3 n;
                if (scene->spheres[i].intersect(ray, t, n) && t < minT && t > EPSILON) {
                        minT = t;
                        normal = n;
                        material = scene->spheres[i].material;
                        hit = true;
                }
        }

        if (scene->numTriangles > 0) {

            Vec3 rad(
                scene->modelRotation.x * (M_PI / 180.0f),
                scene->modelRotation.y * (M_PI / 180.0f),
                scene->modelRotation.z * (M_PI / 180.0f)
            );


            Ray localRay = ray;
            localRay.origin = ray.origin - scene->modelPosition;


            localRay.origin = rotateInverse(localRay.origin, rad);
            localRay.direction = rotateInverse(localRay.direction, rad);

            int stack[64];
            int stackPtr = 0;
            stack[stackPtr++] = 0;

            while (stackPtr > 0) {
                int nodeIdx = stack[--stackPtr];
                const BVHNode& node = scene->bvhNodes[nodeIdx];

                float tBox;
                if (!node.aabb.intersect(localRay, tBox) || tBox > minT) {
                    continue;
                }

                if (node.triCount > 0) {
                    for (int i = 0; i < node.triCount; i++) {
                        float t;
                        Vec3 n;
                        if (scene->triangles[node.leftFirst + i].intersect(localRay, t, n) && t < minT && t > EPSILON) {
                            minT = t;

                            normal = rotateForward(n, rad).normalize();
                            material = scene->triangles[node.leftFirst + i].material;
                            hit = true;
                        }
                    }
                } else {
                    if (stackPtr >= 62) continue;
                    stack[stackPtr++] = node.leftFirst;
                    stack[stackPtr++] = node.leftFirst + 1;
                }
            }
        }
        for (int i = 0; i < scene->numPlanes && i < 10; i++) {
                float t;
                Vec3 n;
                if (scene->planes[i].intersect(ray, t, n) && t < minT && t > EPSILON) {
                        minT = t;
                        normal = n;
                        material = scene->planes[i].material;
                        hit = true;
                }
        }

        if (hit) {
                hitPoint = ray.at(minT);
        }

        return hit;
}

__device__ Vec3 calculateLighting(const Vec3& point, const Vec3& normal, const Vec3& viewDir,
                const Material& material, const SceneData* scene) {

        Vec3 color = material.color * 0.2f;


        const int NUM_SHADOW_SAMPLES = 8;
        int unblockedRays = 0;


        Vec3 offsets[8] = {
                Vec3( 1,  1,  1).normalize(), Vec3(-1,  1,  1).normalize(),
                Vec3( 1, -1,  1).normalize(), Vec3(-1, -1,  1).normalize(),
                Vec3( 1,  1, -1).normalize(), Vec3(-1,  1, -1).normalize(),
                Vec3( 1, -1, -1).normalize(), Vec3(-1, -1, -1).normalize()
        };



        for(int i = 0; i < NUM_SHADOW_SAMPLES; i++) {

                Vec3 jitteredLightPos = scene->lightPosition + (offsets[i] * scene->lightSize);

                Vec3 lightVec = jitteredLightPos - point;
                float distToLight = sqrtf(lightVec.dot(lightVec));
                Vec3 lightDir = lightVec * (1.0f / distToLight);

                Ray shadowRay(point + normal * EPSILON, lightDir);
                float shadowT;
                Vec3 shadowHit, shadowNormal;
                Material shadowMat;

                bool inShadow = intersectScene(shadowRay, scene, shadowT, shadowHit, shadowNormal, shadowMat);


                if (!inShadow || shadowT >= distToLight) {
                        unblockedRays++;
                }
        }


        float shadowFactor = (float)unblockedRays / (float)NUM_SHADOW_SAMPLES;



        if (shadowFactor <= 0.0f) {
                return color;
        }


        Vec3 centerLightVec = scene->lightPosition - point;
        float distanceSq = centerLightVec.dot(centerLightVec);
        Vec3 centerLightDir = centerLightVec.normalize();

        float diff = fmaxf(0.0f, normal.dot(centerLightDir));
        float attenuation = 1.0f / (distanceSq + 1.0f);

        Vec3 diffuse = Vec3(
            material.color.x * scene->lightColor.x,
            material.color.y * scene->lightColor.y,
            material.color.z * scene->lightColor.z
        );


        color = color + diffuse * diff * attenuation * scene->lightIntensity * shadowFactor;

        return color;
}
__device__ Vec3 traceRay(Ray ray, const SceneData* scene) {
        Vec3 finalColor(0.0f, 0.0f, 0.0f);
        Vec3 currentAttenuation(1.0f, 1.0f, 1.0f);
        Ray currentRay = ray;


        for (int depth = 0; depth < MAX_RAY_DEPTH; ++depth) {
                float t;
                Vec3 hitPoint, normal;
                Material material;


                if (!intersectScene(currentRay, scene, t, hitPoint, normal, material)) {

                        float y = fmaxf(0.0f, currentRay.direction.y);
                        Vec3 skyColor = Vec3(0.3f + 0.7f * y, 0.5f + 0.5f * y, 0.7f + 0.3f * y);

                        finalColor.x += currentAttenuation.x * skyColor.x;
                        finalColor.y += currentAttenuation.y * skyColor.y;
                        finalColor.z += currentAttenuation.z * skyColor.z;
                        break;
                }


                if (material.type == EMISSIVE) {
                        finalColor.x += currentAttenuation.x * material.color.x;
                        finalColor.y += currentAttenuation.y * material.color.y;
                        finalColor.z += currentAttenuation.z * material.color.z;
                        break;
                }


                Vec3 viewDir = (currentRay.origin - hitPoint).normalize();
                Vec3 localColor = calculateLighting(hitPoint, normal, viewDir, material, scene);


                if (material.type == REFLECTIVE && depth < MAX_RAY_DEPTH - 1) {

                        float diffFactor = 1.0f - material.reflectivity;
                        finalColor.x += currentAttenuation.x * localColor.x * diffFactor;
                        finalColor.y += currentAttenuation.y * localColor.y * diffFactor;
                        finalColor.z += currentAttenuation.z * localColor.z * diffFactor;


                        currentAttenuation.x *= material.reflectivity;
                        currentAttenuation.y *= material.reflectivity;
                        currentAttenuation.z *= material.reflectivity;


                        Vec3 reflectDir = reflect(currentRay.direction, normal);
                        currentRay = Ray(hitPoint + normal * EPSILON, reflectDir);
                } else {

                        finalColor.x += currentAttenuation.x * localColor.x;
                        finalColor.y += currentAttenuation.y * localColor.y;
                        finalColor.z += currentAttenuation.z * localColor.z;
                        break;
                }
        }

        return finalColor;
}

__global__ void rayTracingKernel(unsigned char* output, int width, int height,
                const SceneData* scene, Vec3 cameraPos,
                Vec3 cameraFront, Vec3 cameraUp, Vec3 cameraRight,
                float fov) {
        int x = blockIdx.x * blockDim.x + threadIdx.x;
        int y = blockIdx.y * blockDim.y + threadIdx.y;

        if (x >= width || y >= height) return;

        int idx = (y * width + x) * 3;

        float aspectRatio = float(width) / float(height);
        float theta = fov * M_PI / 180.0f;
        float halfHeight = tanf(theta / 2.0f);
        float halfWidth = aspectRatio * halfHeight;

        float u = (float(x) + 0.5f) / float(width);
        float v = 1.0f - (float(y) + 0.5f) / float(height);

        u = (u - 0.5f) * 2.0f * halfWidth;
        v = (v - 0.5f) * 2.0f * halfHeight;

        Vec3 rayDir = (cameraFront + cameraRight * u + cameraUp * v).normalize();
        Ray ray(cameraPos, rayDir);

        Vec3 color = traceRay(ray, scene);

        color.x = fminf(fmaxf(color.x, 0.0f), 1.0f);
        color.y = fminf(fmaxf(color.y, 0.0f), 1.0f);
        color.z = fminf(fmaxf(color.z, 0.0f), 1.0f);

        output[idx + 0] = (unsigned char)(color.x * 255.0f);
        output[idx + 1] = (unsigned char)(color.y * 255.0f);
        output[idx + 2] = (unsigned char)(color.z * 255.0f);
}

extern "C" void launchRayTracingKernel(unsigned char* output, int width, int height,
                const SceneData* scene, Vec3 cameraPos,
                Vec3 cameraFront, Vec3 cameraUp, Vec3 cameraRight,
                float fov, cudaStream_t stream) {

        cudaMemset(output, 128, width * height * 3);

        dim3 blockSize(16, 16);
        dim3 gridSize((width + blockSize.x - 1) / blockSize.x,
                        (height + blockSize.y - 1) / blockSize.y);

        rayTracingKernel<<<gridSize, blockSize, 0, stream>>>(
                        output, width, height, scene, cameraPos, cameraFront, cameraUp, cameraRight, fov
                        );

        cudaDeviceSynchronize();
}

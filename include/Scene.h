#ifndef SCENE_H
#define SCENE_H

#include "primitives/Sphere.h"
#include "primitives/Plane.h"
#include "primitives/Triangle.h" // Add this at the top
#include "primitives/AABB.h"
#include "math/Vec3.h"
#include <vector>
#include <string>

#define MAX_SPHERES 32
#define MAX_PLANES 32
#define MAX_TRIANGLES 100000
#define MAX_BVH_NODES 200000

// Define the flattened BVH Node
struct BVHNode {
    AABB aabb;
    int leftFirst; // Index of left child node, OR index of first triangle if leaf
    int triCount;  // Number of triangles (0 means this is an internal node)
};
struct SceneData {
        Sphere spheres[MAX_SPHERES];
        Plane planes[MAX_PLANES];
        Triangle triangles[MAX_TRIANGLES];
        BVHNode bvhNodes[MAX_BVH_NODES]; // <--- Add the BVH array!
        int numSpheres;
        int numPlanes;
        int numTriangles;
        int numBVHNodes;
        Vec3 lightPosition;
        Vec3 lightColor;
        float lightIntensity;
        float lightSize;
        Vec3 modelPosition;
        Vec3 modelRotation;
};

class Scene {
        public:
                Scene();
                ~Scene() = default;

                void setupRoomScene();
                const SceneData& getSceneData() const { return sceneData; }

                // New methods for dynamic light control
                void setLightPosition(const Vec3& pos);
                Vec3 getLightPosition() const { return sceneData.lightPosition; }
                void updateLight(float deltaTime, bool moveUp, bool moveDown, bool moveLeft, bool moveRight);
                // Add under your existing light methods:
                void setLightColor(const Vec3& color);
                Vec3 getLightColor() const { return sceneData.lightColor; }

                // Methods to modify existing objects
                Material getSphereMaterial(int index) const;
                void updateSphereMaterial(int index, const Material& material);
                // Light radius controls

                float getLightIntensity() const { return sceneData.lightIntensity; }
                void setLightIntensity(float intensity);
                float getLightSize() const { return sceneData.lightSize; }
                void setLightSize(float size) { sceneData.lightSize = size; }
                void buildBVH();
                Vec3 getModelPosition() const { return sceneData.modelPosition; }
                void setModelPosition(const Vec3& pos) { sceneData.modelPosition = pos; }
                Vec3 getModelRotation() const { return sceneData.modelRotation; }
                void setModelRotation(const Vec3& rot) { sceneData.modelRotation = rot; }
                void clearModel();
                bool loadOBJ(const std::string& filename, const Material& material, const Vec3& offset, float scale, const Vec3& rotation = Vec3(0.0f, 0.0f, 0.0f));
        private:
                SceneData sceneData;
                void updateNodeBounds(int nodeIdx);
                void subdivide(int nodeIdx);
                void addSphere(const Vec3& center, float radius, const Material& material);
                void addPlane(const Vec3& point, const Vec3& normal, const Material& material);
};

#endif

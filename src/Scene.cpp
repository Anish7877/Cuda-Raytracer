#define TINYOBJLOADER_IMPLEMENTATION
#include <cmath>
#include "Scene.h"
#include "../third_party/tiny_obj_loader.h"
#include <iostream>

Scene::Scene() {
        sceneData.numSpheres = 0;
        sceneData.numPlanes = 0;
        sceneData.numTriangles = 0;
        sceneData.lightPosition = Vec3(0.0f, 5.0f, 2.0f);
        sceneData.lightColor = Vec3(1.0f, 0.95f, 0.8f);
        sceneData.lightIntensity = 50.0f;
        sceneData.lightSize = 0.5f;
        sceneData.modelPosition = Vec3(0.0f, 2.0f, 0.0f);
        sceneData.modelRotation = Vec3(0.0f, 0.0f, 0.0f);
}

void Scene::clearModel() {
        sceneData.numTriangles = 0;
        sceneData.numBVHNodes = 0;
}

bool Scene::loadOBJ(const std::string& filename, const Material& material, const Vec3& offset, float scale, const Vec3& rotation) {
        tinyobj::ObjReaderConfig reader_config;
        tinyobj::ObjReader reader;

        std::cout << "Loading OBJ file: " << filename << std::endl;

        if (!reader.ParseFromFile(filename, reader_config)) {
                if (!reader.Error().empty()) {
                        std::cerr << "TinyObjReader: " << reader.Error();
                }
                return false;
        }

        auto& attrib = reader.GetAttrib();
        auto& shapes = reader.GetShapes();

        int loadedTriangles = 0;


        for (size_t s = 0; s < shapes.size(); s++) {
                size_t index_offset = 0;


                for (size_t f = 0; f < shapes[s].mesh.num_face_vertices.size(); f++) {
                        size_t fv = size_t(shapes[s].mesh.num_face_vertices[f]);


                        if (fv != 3) {
                                index_offset += fv;
                                continue;
                        }


                        Vec3 vertices[3];
                        for (size_t v = 0; v < 3; v++) {
                                tinyobj::index_t idx = shapes[s].mesh.indices[index_offset + v];


                                float vx = attrib.vertices[3 * size_t(idx.vertex_index) + 0] * scale;
                                float vy = attrib.vertices[3 * size_t(idx.vertex_index) + 1] * scale;
                                float vz = attrib.vertices[3 * size_t(idx.vertex_index) + 2] * scale;


                                float radX = rotation.x * (3.14159265f / 180.0f);
                                float radY = rotation.y * (3.14159265f / 180.0f);
                                float radZ = rotation.z * (3.14159265f / 180.0f);


                                float tempY = vy * cos(radX) - vz * sin(radX);
                                float tempZ = vy * sin(radX) + vz * cos(radX);
                                vy = tempY; vz = tempZ;


                                float tempX = vx * cos(radY) + vz * sin(radY);
                                tempZ = -vx * sin(radY) + vz * cos(radY);
                                vx = tempX; vz = tempZ;


                                tempX = vx * cos(radZ) - vy * sin(radZ);
                                tempY = vx * sin(radZ) + vy * cos(radZ);
                                vx = tempX; vy = tempY;


                                vertices[v] = Vec3(vx + offset.x, vy + offset.y, vz + offset.z);
                        }


                        if (sceneData.numTriangles < MAX_TRIANGLES) {
                                sceneData.triangles[sceneData.numTriangles] = Triangle(vertices[0], vertices[1], vertices[2], material);
                                sceneData.numTriangles++;
                                loadedTriangles++;
                        } else {
                                std::cerr << "WARNING: Max triangles (" << MAX_TRIANGLES << ") reached!" << std::endl;
                                return true;
                        }
                        index_offset += fv;
                }
        }

        std::cout << "Successfully loaded " << loadedTriangles << " triangles!" << std::endl;
        return true;
}

void Scene::setupRoomScene() {

        sceneData.numSpheres = 0;
        sceneData.numPlanes = 0;


        Material floorMaterial;
        floorMaterial.type = DIFFUSE;
        floorMaterial.color = Vec3(0.7f, 0.7f, 0.7f);
        floorMaterial.roughness = 0.8f;

        addPlane(Vec3(0, 0, 0), Vec3(0, 1, 0), floorMaterial);

        Material lightMat;
        lightMat.type = EMISSIVE;
        lightMat.color = sceneData.lightColor * 2.0f;
        addSphere(sceneData.lightPosition, 0.5f, lightMat);

        Material f22Mat;
        f22Mat.type = REFLECTIVE;
        f22Mat.color = Vec3(1.0f, 0.84f, 0.0f);
        f22Mat.reflectivity = 0.85f;
        f22Mat.roughness = 0.1f;
        loadOBJ("/home/anish/cuRay-Tracer/assets/f22.obj", f22Mat, Vec3(0.0f, 0.0f, 0.0f), 2.0f, Vec3(0.0f, 0.0f, 0.0f));

        buildBVH();




































































        std::cout << "Open scene created with " << sceneData.numSpheres << " spheres and "
                << sceneData.numPlanes << " planes" << std::endl;
}

void Scene::updateLight(float deltaTime, bool moveUp, bool moveDown, bool moveLeft, bool moveRight) {
        float lightSpeed = 5.0f;
        float movement = lightSpeed * deltaTime;

        if (moveUp) {
                sceneData.lightPosition.z -= movement;
        }
        if (moveDown) {
                sceneData.lightPosition.z += movement;
        }
        if (moveLeft) {
                sceneData.lightPosition.x -= movement;
        }
        if (moveRight) {
                sceneData.lightPosition.x += movement;
        }


        if (sceneData.lightPosition.y < 1.0f) {
                sceneData.lightPosition.y = 1.0f;
        }




        if (sceneData.numSpheres > 0) {
                sceneData.spheres[0].center = sceneData.lightPosition;
        }
}



void Scene::setLightIntensity(float intensity) {
        sceneData.lightIntensity = intensity;
}



void Scene::setLightPosition(const Vec3& pos) {
        sceneData.lightPosition = pos;
        if (sceneData.numSpheres > 0) {
                sceneData.spheres[0].center = pos;
        }
}

void Scene::setLightColor(const Vec3& color) {
        sceneData.lightColor = color;
        if (sceneData.numSpheres > 0) {

                sceneData.spheres[0].material.color = color * 2.0f;
        }
}

Material Scene::getSphereMaterial(int index) const {
        if (index >= 0 && index < sceneData.numSpheres) {
                return sceneData.spheres[index].material;
        }
        return Material();
}

void Scene::updateSphereMaterial(int index, const Material& material) {
        if (index >= 0 && index < sceneData.numSpheres) {
                sceneData.spheres[index].material = material;
        }
}

void Scene::addSphere(const Vec3& center, float radius, const Material& material) {
        if (sceneData.numSpheres < MAX_SPHERES) {
                sceneData.spheres[sceneData.numSpheres] = Sphere(center, radius, material);
                sceneData.numSpheres++;
        }
}

void Scene::addPlane(const Vec3& point, const Vec3& normal, const Material& material) {
        if (sceneData.numPlanes < MAX_PLANES) {
                sceneData.planes[sceneData.numPlanes] = Plane(point, normal, material);
                sceneData.numPlanes++;
        }
}


void Scene::buildBVH() {
        if (sceneData.numTriangles == 0) return;


        sceneData.bvhNodes[0].leftFirst = 0;
        sceneData.bvhNodes[0].triCount = sceneData.numTriangles;
        sceneData.numBVHNodes = 1;

        updateNodeBounds(0);
        subdivide(0);

        std::cout << "BVH Built with " << sceneData.numBVHNodes << " nodes." << std::endl;
}

void Scene::updateNodeBounds(int nodeIdx) {
        BVHNode& node = sceneData.bvhNodes[nodeIdx];
        node.aabb = AABB();
        for (int i = 0; i < node.triCount; i++) {
                Triangle& tri = sceneData.triangles[node.leftFirst + i];
                node.aabb.grow(tri.getBounds());
        }
}

void Scene::subdivide(int nodeIdx) {
        BVHNode& node = sceneData.bvhNodes[nodeIdx];


        if (node.triCount <= 2) return;


        Vec3 extent = node.aabb.bmax - node.aabb.bmin;
        int axis = 0;
        if (extent.y > extent.x) axis = 1;
        if (extent.z > extent.x && extent.z > extent.y) axis = 2;

        float splitPos = node.aabb.bmin.get(axis) + extent.get(axis) * 0.5f;


        int i = node.leftFirst;
        int j = i + node.triCount - 1;
        while (i <= j) {
                if (sceneData.triangles[i].getCentroid().get(axis) < splitPos) {
                        i++;
                } else {

                        Triangle temp = sceneData.triangles[i];
                        sceneData.triangles[i] = sceneData.triangles[j];
                        sceneData.triangles[j] = temp;
                        j--;
                }
        }


        int leftCount = i - node.leftFirst;
        if (leftCount == 0 || leftCount == node.triCount) return;


        if (sceneData.numBVHNodes + 2 >= MAX_BVH_NODES) {
                std::cerr << "WARNING: Max BVH nodes reached! Stopping subdivision." << std::endl;
                return;
        }



        int leftChildIdx = sceneData.numBVHNodes++;
        int rightChildIdx = sceneData.numBVHNodes++;

        sceneData.bvhNodes[leftChildIdx].leftFirst = node.leftFirst;
        sceneData.bvhNodes[leftChildIdx].triCount = leftCount;

        sceneData.bvhNodes[rightChildIdx].leftFirst = i;
        sceneData.bvhNodes[rightChildIdx].triCount = node.triCount - leftCount;

        node.leftFirst = leftChildIdx;
        node.triCount = 0;

        updateNodeBounds(leftChildIdx);
        updateNodeBounds(rightChildIdx);

        subdivide(leftChildIdx);
        subdivide(rightChildIdx);
}

#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <iostream>
#include <memory>
#include <filesystem>
#include <vector>
#include <string>

#include "Window.h"
#include "Camera.h"
#include "Scene.h"
#include "RayTracer.h"
#include "FPSCounter.h"
#include "cuda/cuda_utils.h"


#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

const int WINDOW_WIDTH = 1280;
const int WINDOW_HEIGHT = 720;
const std::string WINDOW_TITLE = "CUDA Ray Tracer - Interactive Scene";

int main() {
        if (!CudaUtils::checkCudaCapabilities()) {
                std::cerr << "CUDA requirements not met!" << std::endl;
                return -1;
        }

        CudaUtils::printDeviceInfo();

        auto window = std::make_unique<Window>(WINDOW_WIDTH, WINDOW_HEIGHT, WINDOW_TITLE);
        if (!window->initialize()) {
                std::cerr << "Failed to initialize window!" << std::endl;
                return -1;
        }


        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO(); (void)io;
        ImGui::StyleColorsDark();
        ImGui_ImplGlfw_InitForOpenGL(window->getGLFWWindow(), true);
        ImGui_ImplOpenGL3_Init("#version 330 core");

        Vec3 target(0.0f, 1.5f, 0.0f);
        Vec3 cameraPos(0.0f, 3.0f, 8.0f);
        Vec3 up(0.0f, 1.0f, 0.0f);
        float fov = 45.0f;
        float aspect = static_cast<float>(WINDOW_WIDTH) / WINDOW_HEIGHT;

        auto camera = std::make_unique<Camera>(cameraPos, target, up, fov, aspect);
        camera->setOrbitMode(true);

        auto scene = std::make_unique<Scene>();
        scene->setupRoomScene();

        auto rayTracer = std::make_unique<RayTracer>(WINDOW_WIDTH, WINDOW_HEIGHT);
        if (!rayTracer->initialize()) {
                std::cerr << "Failed to initialize ray tracer!" << std::endl;
                return -1;
        }

        auto fpsCounter = std::make_unique<FPSCounter>();

        glDisable(GL_DEPTH_TEST);
        glClearColor(0.1f, 0.1f, 0.1f, 1.0f);



        bool isCursorEnabled = false;
        bool tabKeyWasPressed = false;


        while (!window->shouldClose()) {
                window->pollEvents();
                fpsCounter->update();


                bool isTabKeyDown = glfwGetKey(window->getGLFWWindow(), GLFW_KEY_TAB) == GLFW_PRESS;
                if (isTabKeyDown && !tabKeyWasPressed) {
                        isCursorEnabled = !isCursorEnabled;

                        if (isCursorEnabled) {

                                glfwSetInputMode(window->getGLFWWindow(), GLFW_CURSOR, GLFW_CURSOR_NORMAL);
                        } else {

                                glfwSetInputMode(window->getGLFWWindow(), GLFW_CURSOR, GLFW_CURSOR_DISABLED);
                        }
                }
                tabKeyWasPressed = isTabKeyDown;



                ImGui_ImplOpenGL3_NewFrame();
                ImGui_ImplGlfw_NewFrame();
                ImGui::NewFrame();




                if (!isCursorEnabled && !io.WantCaptureMouse) {
                        camera->update(window->getGLFWWindow(), fpsCounter->getDeltaTime());

                        bool moveUp = glfwGetKey(window->getGLFWWindow(), GLFW_KEY_W) == GLFW_PRESS;
                        bool moveDown = glfwGetKey(window->getGLFWWindow(), GLFW_KEY_S) == GLFW_PRESS;
                        bool moveLeft = glfwGetKey(window->getGLFWWindow(), GLFW_KEY_A) == GLFW_PRESS;
                        bool moveRight = glfwGetKey(window->getGLFWWindow(), GLFW_KEY_D) == GLFW_PRESS;

                        scene->updateLight(fpsCounter->getDeltaTime(), moveUp, moveDown, moveLeft, moveRight);
                }



                ImGui::Begin("Ray Tracer Controls");
                ImGui::Text("Press TAB to toggle camera/UI control");
                ImGui::Separator();
                ImGui::Text("FPS: %s", fpsCounter->getFPSString().c_str());

                if (ImGui::CollapsingHeader("Camera Settings", ImGuiTreeNodeFlags_DefaultOpen)) {

                        Vec3 camPos = camera->getPosition();
                        float camPosArr[3] = { camPos.x, camPos.y, camPos.z };
                        if (ImGui::DragFloat3("Camera Position", camPosArr, 0.1f)) {
                                camera->setPosition(Vec3(camPosArr[0], camPosArr[1], camPosArr[2]));
                        }


                        float currentFov = camera->getFov();
                        if (ImGui::SliderFloat("Field of View", &currentFov, 10.0f, 120.0f)) {
                                camera->setFov(currentFov);
                        }

                        if (ImGui::Button("Reset Camera")) {
                                camera->setPosition(Vec3(0.0f, 3.0f, 8.0f));
                                camera->setFov(45.0f);
                        }
                }

                if (ImGui::CollapsingHeader("Light Settings", ImGuiTreeNodeFlags_DefaultOpen)) {

                        Vec3 lightPos = scene->getLightPosition();
                        float lightArr[3] = { lightPos.x, lightPos.y, lightPos.z };
                        if (ImGui::DragFloat3("Position", lightArr, 0.1f)) {
                                scene->setLightPosition(Vec3(lightArr[0], lightArr[1], lightArr[2]));
                        }


                        Vec3 lightColor = scene->getLightColor();
                        float colorArr[3] = { lightColor.x, lightColor.y, lightColor.z };
                        if (ImGui::ColorEdit3("Color", colorArr)) {
                                scene->setLightColor(Vec3(colorArr[0], colorArr[1], colorArr[2]));
                        }


                        float lightIntensity = scene->getLightIntensity();
                        if (ImGui::SliderFloat("Intensity", &lightIntensity, 0.0f, 200.0f)) {
                                scene->setLightIntensity(lightIntensity);
                        }


                        float lightSize = scene->getLightSize();
                        if (ImGui::SliderFloat("Light Size (Softness)", &lightSize, 0.0f, 3.0f)) {
                                scene->setLightSize(lightSize);
                        }
                }
                if (ImGui::CollapsingHeader("Model Settings", ImGuiTreeNodeFlags_DefaultOpen)) {

                        Vec3 modelPos = scene->getModelPosition();
                        float modelArr[3] = { modelPos.x, modelPos.y, modelPos.z };
                        if (ImGui::DragFloat3("Model Position", modelArr, 0.1f)) {
                                scene->setModelPosition(Vec3(modelArr[0], modelArr[1], modelArr[2]));
                        }


                        Vec3 modelRot = scene->getModelRotation();
                        float rotArr[3] = { modelRot.x, modelRot.y, modelRot.z };
                        if (ImGui::DragFloat3("Rotation", rotArr, 1.0f)) {
                                scene->setModelRotation(Vec3(rotArr[0], rotArr[1], rotArr[2]));
                        }

                        ImGui::Separator();
                        ImGui::Text("Select Model from Assets:");




                        static std::vector<std::string> objFiles;
                        static int selectedFileIdx = 0;
                        static bool folderScanned = false;


                        std::string assetPath = "/home/anish/cuRay-Tracer/assets/";


                        if (!folderScanned) {
                                objFiles.clear();
                                try {
                                        for (const auto& entry : std::filesystem::directory_iterator(assetPath)) {
                                                if (entry.path().extension() == ".obj") {
                                                        objFiles.push_back(entry.path().filename().string());
                                                }
                                        }
                                } catch (const std::exception& e) {
                                        objFiles.push_back("Error reading folder");
                                }

                                if (objFiles.empty()) {
                                        objFiles.push_back("No .obj files found");
                                }
                                folderScanned = true;
                        }


                        if (ImGui::Button("Refresh Folder")) {
                                folderScanned = false;
                        }


                        const char* previewValue = objFiles[selectedFileIdx].c_str();
                        if (ImGui::BeginCombo("##ModelSelect", previewValue)) {
                                for (int i = 0; i < objFiles.size(); i++) {
                                        const bool isSelected = (selectedFileIdx == i);
                                        if (ImGui::Selectable(objFiles[i].c_str(), isSelected)) {
                                                selectedFileIdx = i;
                                        }
                                        if (isSelected) {
                                                ImGui::SetItemDefaultFocus();
                                        }
                                }
                                ImGui::EndCombo();
                        }


                        static float loadScale = 0.1f;
                        ImGui::DragFloat("Load Scale", &loadScale, 0.01f, 0.001f, 10.0f);

                        if (ImGui::Button("Load Selected Model", ImVec2(-1, 30))) {
                                if (!objFiles.empty() && objFiles[0] != "No .obj files found" && objFiles[0] != "Error reading folder") {

                                        scene->clearModel();

                                        Material newMat;
                                        newMat.type = REFLECTIVE;
                                        newMat.color = Vec3(0.8f, 0.8f, 0.8f);
                                        newMat.reflectivity = 0.6f;
                                        newMat.roughness = 0.2f;


                                        std::string fullPath = assetPath + objFiles[selectedFileIdx];

                                        scene->loadOBJ(fullPath, newMat, Vec3(0,0,0), loadScale);
                                        scene->buildBVH();
                                }
                        }
                }
                ImGui::End();

                glClear(GL_COLOR_BUFFER_BIT);


                rayTracer->render(*camera, *scene);
                rayTracer->renderQuad();


                ImGui::Render();
                ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

                window->swapBuffers();
        }

        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();

        return 0;
}

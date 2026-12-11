#include <iostream>
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <string>
#include <fstream>
#include <sstream>
#include <memory>
#include <vector>
#include <cmath>
#include <algorithm>
#include <iomanip>
#include <sstream>
#include <filesystem>

// graphics and math stuff here:
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/glm.hpp>

// ImGui for rendering pixels on screen - F3 debug hud atm:
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

// headers and our cpp files here:
#include "shader.h"
#include "player.h"
#include "chunk.h"
#include "world.h"
#include "terrain.h"
#include "texture.h"
#include "framerate.h"
#include "debug.h"
#include "raycast.h"

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

namespace fs = std::filesystem;

Player player;
World* g_world = nullptr;

// Debug stats for nerds:
Framerate fpsCounter;
Framerate tpsCounter;
DebugStats debug;
bool f3Prev = false;
constexpr double FIXED_DT = 1.0 / 60.0; // Target 60 TPS simulation rate
// -----

void framebuffer_size_callback(GLFWwindow* window, int width, int height) {
    glViewport(0, 0, width, height);
}

void mouse_callback(GLFWwindow* window, double xpos, double ypos) {
    static bool firstMouse = true;
    static double lastX = 0.0, lastY = 0.0;

    if (firstMouse) {
        lastX = xpos;
        lastY = ypos;
        firstMouse = false;
    }
    float dx = static_cast<float>(xpos - lastX);
    float dy = static_cast<float>(lastY - ypos);
    lastX = xpos;
    lastY = ypos;

    player.look(dx, dy);
}

BlockType sampleWorldBlock(int wx, int wy, int wz) {
    if (!g_world || wy < 0 || wy >= CHUNK_Y) {
        return BlockType::Air;
    }

    int cx = static_cast<int>(std::floor(static_cast<float>(wx) / CHUNK_X));
    int cz = static_cast<int>(std::floor(static_cast<float>(wz) / CHUNK_Z));

    int lx = wx - cx * CHUNK_X;
    int lz = wz - cz * CHUNK_Z;
    if (lx < 0) lx += CHUNK_X;
    if (lz < 0) lz += CHUNK_Z;

    const Chunk* chunk = g_world->at(cx, cz);
    if (!chunk) {
        return BlockType::Air;
    }
    return chunk->get(lx, wy, lz);
}

// Check if the candidate block doesn't overlap player's bounding box - if so, don't place the block.
static bool blockOverlapsPlayer(const glm::ivec3& pos) {
    float pMinX = player.pos.x - player.radius;
    float pMaxX = player.pos.x + player.radius;
    float pMinY = player.pos.y;
    float pMaxY = player.pos.y + player.height;
    float pMinZ = player.pos.z - player.radius;
    float pMaxZ = player.pos.z + player.radius;

    return (pMinX < pos.x + 1.0f) && (pMaxX > static_cast<float>(pos.x)) &&
           (pMinY < pos.y + 1.0f) && (pMaxY > static_cast<float>(pos.y)) &&
           (pMinZ < pos.z + 1.0f) && (pMaxZ > static_cast<float>(pos.z));
}

static std::vector<int> parseSeeds(const std::string& seeds) {
    std::vector<int> result;
    std::stringstream ss(seeds);
    std::string token;

    while (std::getline(ss, token, ',')) {
        if (token.empty()) continue;

        auto dashPos = token.find('-', 1);
        if (dashPos != std::string::npos) {
            int startVal = std::stoi(token.substr(0, dashPos));
            int endVal = std::stoi(token.substr(dashPos + 1));
            int step = (startVal <= endVal) ? 1 : -1;
            for (int s = startVal; ; s += step) {
                result.push_back(s);
                if (s == endVal) break;
            }
        } else {
            result.push_back(std::stoi(token));
        }
    }
    return result;
}

static void printHelp() {
    std::cout
        << "Usage: TrakCraft [options]\n\n"
        << "Options:\n"
        << "  -h, --help          Show this help message and exit\n"
        << "  --export            Run headless .npy patch export instead of starting the game\n"
        << "  --dir <path>        Output directory for exported .npy files (default: exports)\n"
        << "  --seeds <spec>      Comma-separated seeds and/or A-B ranges (e.g. 1,4,33-97)\n"
        << "  --area <chunks>     Square patch size in chunks per side (default: 8)\n";
}

void stepPlayerFromInput(GLFWwindow* window, float dt) {
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
        glfwSetWindowShouldClose(window, true);
    }

    bool fwd   = glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS;
    bool back  = glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS;
    bool left  = glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS;
    bool right = glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS;
    bool jump  = glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS;
    bool run   = (glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS) ||
                 (glfwGetKey(window, GLFW_KEY_RIGHT_CONTROL) == GLFW_PRESS);

    player.update(dt, fwd, back, left, right, jump, run, sampleWorldBlock);
}

int main(int argc, char** argv) {
    // Experimental: Chunk export:
    bool exportMode = false;
    std::string exportDir = "exports";

    int defaultSeed = 1337; // default 1337 seed, kinda leet :)
    bool ranged = false; // Do we want to export one seed for visualization or a range of those.
    std::vector<int> seeds;

    int startCx = 0;
    int startCz = 0;
    int chunksX = 8;
    int chunksZ = 8; // Export size, how many chunks do we put for our preview map.

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            printHelp();
            return 0;
        }
        else if (arg == "--export") {
            exportMode = true; // export mode, if none run the game.
        } else if (arg == "--dir" && i + 1 < argc) {
            exportDir = argv[++i]; // export directory
        } else if (arg == "--seeds" && i + 1 < argc) {
            seeds = parseSeeds(argv[++i]);
            ranged = true;
        } else if (arg == "--area" && i + 1 < argc) {
            int areaChunks = std::stoi(argv[++i]);
            chunksX = areaChunks;
            chunksZ = areaChunks;
        }
    }
    if (exportMode) {
        if (chunksX <= 0 || chunksZ <= 0) {
            std::cerr << "Error: --area must be a positive number of chunks\n";
            return 1;
        }

        if (!ranged) {
            seeds.push_back(defaultSeed);
        }

        fs::create_directories(exportDir);

        for (int seed : seeds) {
            std::ostringstream oss;
            oss << "patch_" << std::setw(4) << std::setfill('0') << seed << ".npy";
            const fs::path outPath = fs::path(exportDir) / oss.str();

            World world(seed);
            world.exportPatchFeaturesNpy(outPath.string(), startCx, startCz, chunksX, chunksZ);
            std::cout << "Exported " << outPath.string() << " (" << chunksX << "x" << chunksZ << " chunks)\n";
        }
        return 0;
    }
    // End of our visualization, use Py script for preview in matplotlib.

    // GLFW and Init:
    if (!glfwInit()) {
        std::cerr << "Unable to initialize GLFW." << std::endl;
        return -1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(1920, 1080, "TrakCraft 0.1", NULL, NULL);
    if (!window) {
        std::cerr << "Unable to create GLFW window" << std::endl;
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window);
    // Initialize ImGUI here:
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");
    ///

    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cerr << "Failed to initialize GLAD" << std::endl;
        return -1;
    }

    {
        Shader shader("shaders/first.vert", "shaders/first.frag");

        World world(1337);
        g_world = &world;
        constexpr int RENDER_CHUNKS = 20;

        const float spawnX = 0.0f;
        const float spawnZ = 80.0f;

        world.update(glm::vec3(spawnX, 100.0f, spawnZ), RENDER_CHUNKS);

        int bx = static_cast<int>(std::floor(spawnX));
        int bz = static_cast<int>(std::floor(spawnZ));
        float spawnY = static_cast<float>(CHUNK_Y - 2);

        for (int y = CHUNK_Y - 1; y >= 1; --y) {
            if (sampleWorldBlock(bx, y, bz) != BlockType::Air) {
                spawnY = static_cast<float>(y + 1) + 0.1f;
                break;
            }
        }

        player.pos = glm::vec3(spawnX, spawnY, spawnZ);
        player.vel = glm::vec3(0.0f);
        player.syncCamera();

        glEnable(GL_DEPTH_TEST);
        glEnable(GL_CULL_FACE);
        glCullFace(GL_BACK);
        glFrontFace(GL_CCW);

        glm::mat4 projection = glm::perspective(glm::radians(60.0f), 1920.0f / 1080.0f, 0.1f, 300.0f);

        GLuint atlas = loadTexture("assets/atlas.png");
        if (atlas == 0) {
            std::cerr << "[Texture] FAILED to load assets/atlas.png\n";
        } else {
            std::cout << "[Texture] Loaded assets/atlas.png successfully (GL ID: " << atlas << ")\n";
        }

        double lastTime = glfwGetTime();
        double accumulator = 0.0;

        bool prevLeftDown = false;
        bool prevRightDown = false;

        while (!glfwWindowShouldClose(window)) {
            double now = glfwGetTime();
            double frameDt = std::min(now - lastTime, 0.05);
            lastTime = now;

            bool f3Down = glfwGetKey(window, GLFW_KEY_F3) == GLFW_PRESS;
            if (f3Down && !f3Prev) {
                debug.toggle();
            }
            f3Prev = f3Down;

            world.update(player.camera.cameraPos, RENDER_CHUNKS);
            accumulator += frameDt;
            while (accumulator >= FIXED_DT) {
                stepPlayerFromInput(window, static_cast<float>(FIXED_DT));
                tpsCounter.tick(FIXED_DT);
                accumulator -= FIXED_DT;
            }
            
            bool leftDown  = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
            bool rightDown = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS;
            if ((leftDown && !prevLeftDown) || (rightDown && !prevRightDown)){
                constexpr float reach = 6.0f;
                VoxelHit hit = raycastBlocks(
                    player.camera.cameraPos,
                    player.camera.front,
                    reach,
                    sampleWorldBlock
                );
                if (hit.hit){
                    if (leftDown && !prevLeftDown){
                        world.setBlock(hit.blockPos.x, hit.blockPos.y, hit.blockPos.z, BlockType::Air);
                    }
                    if (rightDown && !prevRightDown){
                        glm::ivec3 placePos = hit.blockPos + hit.normal;
                        if (!blockOverlapsPlayer(placePos)){
                            world.setBlock(placePos.x, placePos.y, placePos.z, BlockType::Stone); // Place stone for test atm.
                        }
                    }
                }
            }
            prevLeftDown = leftDown;
            prevRightDown = rightDown;

            glClearColor(0.53f, 0.81f, 0.92f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

            shader.use();
            shader.setInt("atlas", 0);
            shader.setMat4("view", player.camera.getViewMatrix());
            shader.setMat4("projection", projection);

            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, atlas);

            RenderMeshStats meshStats{};
            world.draw(shader, meshStats);

            fpsCounter.tick(frameDt);

            debug.fps = fpsCounter.rate;
            debug.tps = tpsCounter.rate;
            debug.pos = player.pos;
            debug.faces = meshStats.faces;
            debug.triangles = meshStats.triangles;
            debug.vertices = meshStats.vertices;

            fpsCounter.tick(frameDt);

            debug.fps = fpsCounter.rate;
            debug.tps = tpsCounter.rate;
            debug.pos = player.pos;
            
            ImGui_ImplOpenGL3_NewFrame();
            ImGui_ImplGlfw_NewFrame();
            ImGui::NewFrame();

            if (debug.enabled) {
                ImGui::SetNextWindowPos(ImVec2(12.0f, 12.0f), ImGuiCond_Always);
                ImGui::SetNextWindowBgAlpha(0.55f);

                ImGuiWindowFlags flags =
                    ImGuiWindowFlags_NoDecoration |
                    ImGuiWindowFlags_AlwaysAutoResize |
                    ImGuiWindowFlags_NoSavedSettings |
                    ImGuiWindowFlags_NoFocusOnAppearing |
                    ImGuiWindowFlags_NoNav |
                    ImGuiWindowFlags_NoMouseInputs;

                ImGui::Begin("##F3DebugHUD", nullptr, flags);
                ImGui::TextUnformatted(debug.formatOverlay().c_str());
                ImGui::End();
            }

            ImGui::Render();
            ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

            glfwSwapBuffers(window);
            glfwPollEvents();
        }

        g_world = nullptr;
        glDeleteTextures(1, &atlas);
    }
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
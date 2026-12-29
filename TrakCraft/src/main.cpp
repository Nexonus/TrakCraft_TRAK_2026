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
#include <filesystem>
#include <optional>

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
#include "chat.h"
#include "hotbar.h"

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

namespace fs = std::filesystem;

Player player;
World* g_world = nullptr;
ChatConsole g_chat;
bool g_resetMouseNextFrame = false;
bool tPrev = false;
bool escPrev = false;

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

    if (g_chat.open) {
        return;
    }

    if (firstMouse || g_resetMouseNextFrame) {
        lastX = xpos;
        lastY = ypos;
        firstMouse = false;
        g_resetMouseNextFrame = false;
        return;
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
    return g_world->getBlock(wx, wy, wz);
}

static BlockType sampleWorldCollision(int wx, int wy, int wz) {
    if (!g_world || wy < 0 || wy >= CHUNK_Y) {
        return BlockType::Air;
    }
    return g_world->getBlock(wx, wy, wz, BlockType::Stone);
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
        << "  --area <chunks>     Square patch size in chunks per side (default: 8)\n"
        << "  --preset <name>     (mountains, plains, lakes, seaside, badlands, or default)\n"
        << "  --vertex-pulling    Render chunk faces from packed records in the vertex shader\n";
}

void stepPlayerFromInput(GLFWwindow* window, float dt) {
    bool escDown = glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS;
    if (!g_chat.open && escDown && !escPrev) {
        glfwSetWindowShouldClose(window, true);
    }
    escPrev = escDown;

    if (g_chat.open) {
        return;
    }

    bool fwd     = glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS;
    bool back    = glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS;
    bool left    = glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS;
    bool right   = glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS;
    bool jump    = glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS;
    bool descend = glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS;
    bool run     = (glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS) ||
                   (glfwGetKey(window, GLFW_KEY_RIGHT_CONTROL) == GLFW_PRESS);

    player.update(dt, fwd, back, left, right, jump, descend, run, sampleWorldCollision);
}

int main(int argc, char** argv) {
    // Experimental: Chunk export:
    bool exportMode = false;
    bool useVertexPulling = false;
    std::string exportDir = "exports";

    int defaultSeed = 1337;
    bool ranged = false;
    std::vector<int> seeds;
    std::string preset = "default";

    int startCx = 0;
    int startCz = 0;
    int chunksX = 8;
    int chunksZ = 8;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            printHelp();
            return 0;
        } else if (arg == "--export") {
            exportMode = true;
        } else if (arg == "--vertex-pulling") {
            useVertexPulling = true;
        } else if (arg == "--dir" && i + 1 < argc) {
            exportDir = argv[++i];
        } else if (arg == "--seeds" && i + 1 < argc) {
            seeds = parseSeeds(argv[++i]);
            ranged = true;
        } else if (arg == "--area" && i + 1 < argc) {
            int areaChunks = std::stoi(argv[++i]);
            chunksX = areaChunks;
            chunksZ = areaChunks;
        } else if (arg == "--preset" && i + 1 < argc) {
            preset = argv[++i];
        }
    }

    TerrainConfig cfg = makeTerrainConfig(preset);
    int gameSeed = ranged && !seeds.empty() ? seeds.front() : defaultSeed;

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

            TerrainGenerator terrain(seed, cfg);
            terrain.exportPatchFeaturesNpy(outPath.string(), startCx, startCz, chunksX, chunksZ);
            std::cout << "Exported " << outPath.string() << " (" << chunksX << "x" << chunksZ << " chunks)\n";
        }
        return 0;
    }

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

    // Initialize ImGui:
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cerr << "Failed to initialize GLAD" << std::endl;
        return -1;
    }

    {
        Shader shader(useVertexPulling ? "shaders/vertex_pulling.vert" : "shaders/first.vert",
                      "shaders/first.frag");
        std::optional<VertexPulling> vertexPulling;
        if (useVertexPulling) {
            vertexPulling.emplace(shader);
        }

        World world(gameSeed, cfg, vertexPulling ? &*vertexPulling : nullptr);
        g_world = &world;
        constexpr int RENDER_CHUNKS = 20;

        const float spawnX = 0.0f;
        const float spawnZ = 80.0f;
        int bx = static_cast<int>(std::floor(spawnX));
        int bz = static_cast<int>(std::floor(spawnZ));
        float spawnY = static_cast<float>(CHUNK_Y - 2);

        world.prepareSpawnArea(glm::vec3(spawnX, spawnY, spawnZ));
        for (int y = CHUNK_Y - 1; y >= 1; --y) {
            if (sampleWorldBlock(bx, y, bz) != BlockType::Air) {
                spawnY = static_cast<float>(y + 1) + 0.1f;
                break;
            }
        }

        player.pos = glm::vec3(spawnX, spawnY, spawnZ);
        player.vel = glm::vec3(0.0f);
        player.syncCamera();
        world.update(player.camera.cameraPos, RENDER_CHUNKS);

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
        Hotbar hotbar;

        // Frustum culling: chunks outside the camera's view are not drawn.
        // /frustum toggles it (to compare), /freeze stops updating the frustum so you can
        // fly away and see from outside which chunks are being drawn.
        Frustum frustum;
        bool frustumCullingEnabled = true;
        bool frustumFrozen = false;

        auto closeChatAndRelock = [&]() {
            g_chat.closeChat(window);
            g_resetMouseNextFrame = true;
        };

        g_chat.onSubmit = [&](const std::string& raw, ChatConsole& c) {
            if (raw.empty()) return;

            if (raw[0] == '/') {
                std::istringstream iss(raw.substr(1));
                std::string cmd;
                iss >> cmd;

                    if (cmd == "fly") {
                        player.flyMode = !player.flyMode;
                        if (player.flyMode) {
                            player.vel.y = 0.0f;
                            player.onGround = false;
                        }
                        c.log(std::string("Fly mode: ") + (player.flyMode ? "ON" : "OFF"));
                    } else if (cmd == "noclip") {
                        player.noclip = !player.noclip;
                        if (player.noclip) {
                            player.flyMode = true;
                            player.vel.y = 0.0f;
                            player.onGround = false;
                        }
                        c.log(std::string("Noclip: ") + (player.noclip ? "ON" : "OFF"));
                    } else if (cmd == "frustum") {
                        frustumCullingEnabled = !frustumCullingEnabled;
                        c.log(std::string("Frustum culling: ") + (frustumCullingEnabled ? "ON" : "OFF"));
                    } else if (cmd == "freeze") {
                        frustumFrozen = !frustumFrozen;
                        c.log(std::string("Frustum frozen: ") + (frustumFrozen ? "ON" : "OFF"));
                    } else if (cmd == "help") {
                        c.log("Commands: /fly, /noclip, /frustum, /freeze, /help");
                    } else {
                        c.log("Unknown command: /" + cmd);
                }
            } else {
                c.log(raw);
            }
        };

        while (!glfwWindowShouldClose(window)) {
            double now = glfwGetTime();
            double frameDt = std::min(now - lastTime, 0.05);
            lastTime = now;

            ImGui_ImplOpenGL3_NewFrame();
            ImGui_ImplGlfw_NewFrame();
            ImGui::NewFrame();

            bool tDown = glfwGetKey(window, GLFW_KEY_T) == GLFW_PRESS;
            if (tDown && !tPrev && !g_chat.open && !io.WantTextInput) {
                g_chat.openChat(window);
            }
            tPrev = tDown;
            hotbar.updateSelection(g_chat.open);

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
            if (!g_chat.open && !io.WantCaptureMouse && ((leftDown && !prevLeftDown) || (rightDown && !prevRightDown))) {
                constexpr float reach = 6.0f;
                VoxelHit hit = raycastBlocks(
                    player.camera.cameraPos,
                    player.camera.front,
                    reach,
                    sampleWorldBlock
                );
                if (hit.hit) {
                    if (leftDown && !prevLeftDown) {
                        world.setBlock(hit.blockPos.x, hit.blockPos.y, hit.blockPos.z, BlockType::Air);
                    }
                    const BlockType placement = hotbar.selectedBlock();
                    if (rightDown && !prevRightDown && placement != BlockType::Air) {
                        glm::ivec3 placePos = hit.blockPos + hit.normal;
                        if (!blockOverlapsPlayer(placePos)) {
                            world.setBlock(placePos.x, placePos.y, placePos.z, placement);
                        }
                    }
                }
            }
            prevLeftDown = leftDown;
            prevRightDown = rightDown;

            glClearColor(0.53f, 0.81f, 0.92f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

            const glm::mat4 view = player.camera.getViewMatrix();
            // Rebuild the frustum planes from this frame's camera (unless /freeze is on).
            if (!frustumFrozen) {
                frustum.update(projection * view);
            }

            shader.use();
            shader.setInt("atlas", 0);
            shader.setMat4("view", view);
            shader.setMat4("projection", projection);

            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, atlas);

            RenderMeshStats meshStats{};
            world.draw(shader, meshStats, frustumCullingEnabled ? &frustum : nullptr);

            fpsCounter.tick(frameDt);

            debug.fps = fpsCounter.rate;
            debug.tps = tpsCounter.rate;
            debug.pos = player.pos;
            debug.faces = meshStats.faces;
            debug.triangles = meshStats.triangles;
            debug.vertices = meshStats.vertices;
            debug.drawnChunks = meshStats.drawnChunks;
            debug.meshedChunks = meshStats.meshedChunks;
            debug.frustumCulling = frustumCullingEnabled;
            debug.frustumFrozen = frustumFrozen;

            const float hotbarHeight = hotbar.draw(atlas);

            float chatAlpha = 1.0f;
            if (g_chat.open) {
                g_chat.idleTimer = 0.0f;
                chatAlpha = 1.0f;
            } else if (!g_chat.history.empty()) {
                g_chat.idleTimer += static_cast<float>(frameDt);
                if (g_chat.idleTimer <= g_chat.stayVisibleSeconds) {
                    chatAlpha = 1.0f;
                } else {
                    float fadeProgress = (g_chat.idleTimer - g_chat.stayVisibleSeconds) / g_chat.fadeDurationSeconds;
                    chatAlpha = std::clamp(1.0f - fadeProgress, 0.0f, 1.0f);
                }
            } else {
                chatAlpha = 0.0f;
            }

            if (g_chat.open || (!g_chat.history.empty() && chatAlpha > 0.0f)) {
                ImGui::SetNextWindowPos(ImVec2(12.0f, std::max(12.0f, io.DisplaySize.y - 240.0f - hotbarHeight)),
                                        ImGuiCond_Always);
                ImGui::SetNextWindowSize(ImVec2(520.0f, 220.0f), ImGuiCond_Always);
                ImGui::SetNextWindowBgAlpha(0.55f * chatAlpha);

                ImGuiWindowFlags chatFlags =
                    ImGuiWindowFlags_NoDecoration |
                    ImGuiWindowFlags_AlwaysAutoResize |
                    ImGuiWindowFlags_NoSavedSettings;
                if (!g_chat.open) {
                    chatFlags |= ImGuiWindowFlags_NoInputs;
                }

                ImGui::PushStyleVar(ImGuiStyleVar_Alpha, chatAlpha);
                ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
                ImGui::Begin("##ChatWindow", nullptr, chatFlags);
                ImGui::PopStyleVar(2);

                ImGui::BeginChild("##ChatLog", ImVec2(0.0f, g_chat.open ? -32.0f : 0.0f), false);
                for (const auto& msg : g_chat.history) {
                    ImGui::TextWrapped("%s", msg.c_str());
                }
                ImGui::SetScrollHereY(1.0f);
                ImGui::EndChild();

                if (g_chat.open) {
                    if (g_chat.focusInputNextFrame) {
                        ImGui::SetKeyboardFocusHere();
                        g_chat.focusInputNextFrame = false;
                    }

                    ImGui::SetNextItemWidth(-1.0f);
                    bool submitted = ImGui::InputText(
                        "##ChatInput",
                        g_chat.inputBuf,
                        sizeof(g_chat.inputBuf),
                        ImGuiInputTextFlags_EnterReturnsTrue
                    );

                    if (!ImGui::IsItemActive() && ImGui::IsWindowHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                        ImGui::SetKeyboardFocusHere(-1);
                    }

                    if (submitted) {
                        g_chat.onSubmit(std::string(g_chat.inputBuf), g_chat);
                        closeChatAndRelock();
                    }

                    if (ImGui::IsKeyPressed(ImGuiKey_Escape)) {
                        escPrev = true;
                        closeChatAndRelock();
                    }
                }
                ImGui::End();
            }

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

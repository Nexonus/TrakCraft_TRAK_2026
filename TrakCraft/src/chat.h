#pragma once
#include <string>
#include <vector>
#include <functional>
#include <sstream>

struct ChatConsole {
    bool open = false;
    bool focusInputNextFrame = false;
    char inputBuf[256] = {0};
    std::vector<std::string> history;

    using CommandHandler = std::function<void(const std::string& rawLine, ChatConsole& console)>;
    CommandHandler onSubmit;

    void log(const std::string& msg) {
        history.push_back(msg);
        if (history.size() > 100) {
            history.erase(history.begin());
        }
    }

    void openChat(GLFWwindow* window) {
        if (open) return;
        open = true;
        focusInputNextFrame = true;
        inputBuf[0] = '\0';
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
    }

    void closeChat(GLFWwindow* window) {
        if (!open) return;
        open = false;
        focusInputNextFrame = false;
        inputBuf[0] = '\0';
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    }
};
#include <GLFW/glfw3.h>

#include <cstdio>

#include "lobby.hpp"
#include "platform_args.hpp"
#include "source.hpp"

namespace {

bool key_reaches_player(GLFWwindow* window) {
    input::ActionMap map;
    input::ActionLayout layout;
    layout.bind(3, {input::SourceKind::Key, GLFW_KEY_J, 1});
    framework::input::Lobby lobby(map, 1);
    if (!map.set_layout(0, layout) || !lobby.assign(0, {.use_kbd_mouse = true})) return false;

    input::InputEngine engine(map);
    input::install_glfw_input(window, engine);
    const GLFWkeyfun on_key = glfwSetKeyCallback(window, nullptr);
    if (on_key == nullptr || engine.begin_tick(0).action_pressed(3)) return false;
    on_key(window, GLFW_KEY_J, 0, GLFW_PRESS, 0);
    return engine.begin_tick(1).action_pressed(3);
}

} // namespace

int main(int argc, char** argv) {
    platform::Args args(argc, argv);
    glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
    if (!glfwInit()) {
        std::fprintf(stderr, "probe-window: FAIL: glfwInit\n");
        return 1;
    }
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    GLFWwindow* window = glfwCreateWindow(320, 180, "probe", nullptr, nullptr);
    const bool ok = window != nullptr && input::make_gamepad_source() != nullptr && key_reaches_player(window);
    glfwTerminate();
    std::printf("probe-window: %s\n", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}

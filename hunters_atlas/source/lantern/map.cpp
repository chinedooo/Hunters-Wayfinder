// SPDX-License-Identifier: GPL-2.0-or-later
// Hunter's Atlas for Lantern Engine: runs MikeTat1988's map (../compact, ../atlas2, ../native) with Dear ImGui on a picture of its own.
#include "map.h"
#include "../atlas2/texture_budget.h"
#include "../native/gpu/shim/bbport_atlas_menu.h"
#include "../native/gpu/shim/bbport_map.h"
#include "../native/gpu/shim/bbport_map_art.h"
#include "../native/gpu/shim/bbport_map_static.h"
#include "../native/src/runtime_map.h"
#include "imgui.h"
#include "backends/imgui_impl_vulkan.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>

namespace {
std::atomic<bool> shown, open, mouse;
bool settings;                       // the map's own settings window (F1)
std::chrono::steady_clock::time_point last_picture;
float ui_scale = 1;

void Publish() {
    const bool map = BbMap::IsOpen() || settings;
    mouse = map; open = map || BbMap::CapturesInput(); shown = map || BbAtlasMenu::Visible();
}
void Toggle() {
    BbMapLocation here{};
    if (BbMap::IsOpen()) BbMap::Close();
    else if (BbMap::Enabled() && !Map::GameBusy() && runtime_map_location(&here)) BbMap::OpenFromMenu();
}
void ToImGui(const SDL_Event &e) {
    ImGuiIO &io = ImGui::GetIO();
    if (e.type == SDL_EVENT_MOUSE_MOTION) {
        SDL_Window *w = SDL_GetWindowFromID(e.motion.windowID); const float d = w ? SDL_GetWindowPixelDensity(w) : 1;
        io.AddMousePosEvent(e.motion.x * d, e.motion.y * d);
    } else if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_UP) {
        const int b = e.button.button == SDL_BUTTON_LEFT ? 0 : e.button.button == SDL_BUTTON_RIGHT ? 1 : e.button.button == SDL_BUTTON_MIDDLE ? 2 : -1;
        if (b >= 0) io.AddMouseButtonEvent(b, e.button.down);
    } else if (e.type == SDL_EVENT_MOUSE_WHEEL) io.AddMouseWheelEvent(e.wheel.x, e.wheel.y);
    else if (e.type == SDL_EVENT_WINDOW_FOCUS_GAINED || e.type == SDL_EVENT_WINDOW_FOCUS_LOST) io.AddFocusEvent(e.type == SDL_EVENT_WINDOW_FOCUS_GAINED);
}
} // namespace

namespace Map {
bool Start(const Card &c, const std::vector<unsigned char> &font, const char *plain) {
    IMGUI_CHECKVERSION(); ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO(); io.IniFilename = nullptr;
    static std::vector<unsigned char> letters; letters = font; ImFont *f = nullptr;      // ImGui goes on reading from it
    if (!letters.empty()) { ImFontConfig own; own.FontDataOwnedByAtlas = false; f = io.Fonts->AddFontFromMemoryTTF(letters.data(), int(letters.size()), 24, &own); }
    if (!f && std::filesystem::exists(plain)) f = io.Fonts->AddFontFromFileTTF(plain, 24);
    if (f) BbMap::SetTitleFont(f);
    const auto find = [](const char *name, void *instance) { return vkGetInstanceProcAddr(static_cast<VkInstance>(instance), name); };
    const VkFormat format = static_cast<VkFormat>(c.format);
    ImGui_ImplVulkan_InitInfo i{};
    i.ApiVersion = c.api; i.Instance = static_cast<VkInstance>(c.instance); i.PhysicalDevice = static_cast<VkPhysicalDevice>(c.card);
    i.Device = static_cast<VkDevice>(c.device); i.Queue = static_cast<VkQueue>(c.queue); i.QueueFamily = c.family;
    i.DescriptorPoolSize = Atlas2::RendererImageDescriptors; i.MinImageCount = i.ImageCount = c.pictures; i.UseDynamicRendering = true;
    VkPipelineRenderingCreateInfoKHR &r = i.PipelineInfoMain.PipelineRenderingCreateInfo;
    r.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO_KHR; r.colorAttachmentCount = 1; r.pColorAttachmentFormats = &format;
    if (!ImGui_ImplVulkan_LoadFunctions(c.api, find, c.instance) || !ImGui_ImplVulkan_Init(&i)) { ImGui::DestroyContext(); return false; }
    BbMapArt::Init(); BbMap::Init(); BbAtlasMenu::Reset(); last_picture = std::chrono::steady_clock::now(); Publish();
    return true;
}
void Frame(bool covered) {
    BbAtlasMenu::Suppress(covered);
    static bool before; const bool busy = GameBusy(), begins = busy && !before; before = busy;          // a menu or cutscene that starts now closes the map; from the pause menu's Map tile it stays
    if (covered || begins) { settings = false; if (BbMap::IsOpen()) BbMap::Close(); }
    else { BbMap::Tick(); BbAtlasMenu::Tick(); }
    Publish();
}
void Draw(void *commands, uint32_t width, uint32_t height) {
    const auto now = std::chrono::steady_clock::now(); const float passed = std::chrono::duration<float>(now - last_picture).count(); last_picture = now;
    ImGuiIO &io = ImGui::GetIO(); io.DisplaySize = ImVec2(float(width), float(height)); io.DeltaTime = passed > 0 && passed < 1 ? passed : 1.f / 60;
    if (const float s = std::max(height / 1080.f, .75f); s != ui_scale) { ImGui::GetStyle().ScaleAllSizes(s / ui_scale); ImGui::GetStyle().FontScaleMain = ui_scale = s; }
    ImGui_ImplVulkan_NewFrame(); ImGui::NewFrame();
    if (BbMap::IsOpen()) BbMap::Draw();
    if (!BbMap::IsOpen()) BbAtlasMenu::Draw();          // Draw may just have closed it
    if (settings) { if (ImGui::Begin("Hunter's Atlas", &settings, ImGuiWindowFlags_AlwaysAutoResize)) BbMap::Settings(); ImGui::End(); }
    ImGui::Render(); ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), static_cast<VkCommandBuffer>(commands));
    Publish();
}
bool Event(const void *sdl_event) {
    const SDL_Event &e = *static_cast<const SDL_Event *>(sdl_event); bool used = false;
    if (e.type == SDL_EVENT_WINDOW_FOCUS_LOST) settings = false;
    const SDL_Keycode key = e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat && BbMap::IsOpen() ? e.key.key : 0;
    if (key == SDLK_F1) { settings = !settings; used = true; }
    else {
        const bool was = BbMap::IsOpen(); ToImGui(e); used = BbAtlasMenu::HandleMouse(e) || BbMap::HandleEvent(e);
        if (e.type == SDL_EVENT_KEY_DOWN && !was && BbMap::IsOpen() && GameBusy()) { BbMap::Close(); used = false; }          // from a menu only its Map tile opens the map
    }
    Publish();
    return used;
}
uint32_t Pad(uint32_t buttons, const uint8_t axis[6], bool toggle) {
    if (settings) return 0;
    if (toggle) Toggle();
    BbMap::Triggers(axis[4], axis[5]);
    const uint32_t left = BbAtlasMenu::RoutePad(buttons, axis[0], axis[1], axis[2], axis[3]);
    Publish();
    return left;
}
bool Shown() { return shown; }
bool Open() { return open; }
bool WantsMouse() { return mouse; }
} // namespace Map

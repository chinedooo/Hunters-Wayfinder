// SPDX-License-Identifier: GPL-2.0-or-later
// Hunter's Atlas for Lantern Engine: runs MikeTat1988's map (../compact, ../atlas2, ../native) with Dear ImGui on a picture of its own.
#include "map.h"
#include "../compact/map_finds.h"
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
#include <cmath>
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
char hud_prompt[96], hud_title[96], hud_name[96]; float hud_told;
bool Hud(bool prompt, const char *found, float since) {      // what the next Draw shows over the running game
    snprintf(hud_prompt, sizeof hud_prompt, "%s", prompt ? "Take the map" : ""); snprintf(hud_title, sizeof hud_title, "%s", found ? "Map found" : ""); snprintf(hud_name, sizeof hud_name, "%s", found ? found : ""); hud_told = since; return prompt || found; }
const Find *Finds(int *n) {
    static Find list[32]; static int count = -1;
    if (count < 0) { count = 0; for (const auto &i : BbFinds::items) { Find &f = list[count++]; f = {i.flag, i.block, i.x, i.y, i.z, i.name.c_str(), i.place.c_str(), {}, int(i.bosses.size())}; for (size_t k = 0; k < i.bosses.size(); ++k) f.bosses[k] = i.bosses[k]; } }
    *n = count; return list; }
void Draw(void *commands, uint32_t width, uint32_t height) {
    const auto now = std::chrono::steady_clock::now(); const float passed = std::chrono::duration<float>(now - last_picture).count(); last_picture = now;
    ImGuiIO &io = ImGui::GetIO(); io.DisplaySize = ImVec2(float(width), float(height)); io.DeltaTime = passed > 0 && passed < 1 ? passed : 1.f / 60;
    if (const float s = std::max(height / 1080.f, .75f); s != ui_scale) { ImGui::GetStyle().ScaleAllSizes(s / ui_scale); ImGui::GetStyle().FontScaleMain = ui_scale = s; }
    ImGui_ImplVulkan_NewFrame(); ImGui::NewFrame();
    if (BbMap::IsOpen()) BbMap::Draw();
    if (!BbMap::IsOpen()) BbAtlasMenu::Draw();          // Draw may just have closed it
    if (settings) { if (ImGui::Begin("Hunter's Atlas", &settings, ImGuiWindowFlags_AlwaysAutoResize)) BbMap::Settings(); ImGui::End(); }
    if (!BbMap::IsOpen() && !BbAtlasMenu::Visible()) {                       // over the running game: the prompt and the message of a found map
        ImDrawList *d = ImGui::GetForegroundDrawList(); ImFont *f = ImGui::GetFont(); const float s = height / 1080.f, mid = width * .5f;
        const auto line = [&](const char *t, float size, float y, ImU32 c, float dx = 0) { const float w = f->CalcTextSizeA(size, FLT_MAX, 0, t).x; const ImVec2 at(mid - w * .5f + dx, y);
            for (int i = 0; i < 8; ++i) d->AddText(f, size, ImVec2(at.x + 1.6f * s * std::cos(.785f * i), at.y + 1.6f * s * std::sin(.785f * i)), IM_COL32(0, 0, 0, int(((c >> 24) & 255) * .35f)), t); d->AddText(f, size, at, c, t); return w; };
        if (hud_prompt[0]) { const float w = f->CalcTextSizeA(30 * s, FLT_MAX, 0, hud_prompt).x, y = height * .80f, bx = mid - w * .5f - 26 * s;
            d->AddRectFilledMultiColor(ImVec2(mid - w - 90 * s, y - 10 * s), ImVec2(mid, y + 44 * s), 0, IM_COL32(0, 0, 0, 150), IM_COL32(0, 0, 0, 150), 0); d->AddRectFilledMultiColor(ImVec2(mid, y - 10 * s), ImVec2(mid + w + 90 * s, y + 44 * s), IM_COL32(0, 0, 0, 150), 0, 0, IM_COL32(0, 0, 0, 150));
            d->AddCircleFilled(ImVec2(bx, y + 17 * s), 16 * s, IM_COL32(34, 36, 34, 255)); d->AddCircle(ImVec2(bx, y + 17 * s), 16 * s, IM_COL32(150, 190, 120, 255), 0, 1.6f * s); const float aw = f->CalcTextSizeA(24 * s, FLT_MAX, 0, "A").x; d->AddText(f, 24 * s, ImVec2(bx - aw * .5f, y + 4 * s), IM_COL32(170, 215, 135, 255), "A");
            line(hud_prompt, 30 * s, y, IM_COL32(226, 222, 210, 255), 12 * s); }
        if (hud_title[0]) { const float a = std::clamp(std::min(hud_told / .5f, (5 - hud_told) / 1.f), 0.f, 1.f); const auto fade = [&](int r, int g, int b, float o) { return IM_COL32(r, g, b, int(255 * a * o)); };
            const float y = height * .36f, half = 420 * s; const ImU32 dark = fade(0, 0, 0, .62f); d->AddRectFilledMultiColor(ImVec2(mid - half * 1.7f, y - 26 * s), ImVec2(mid, y + 128 * s), 0, dark, dark, 0); d->AddRectFilledMultiColor(ImVec2(mid, y - 26 * s), ImVec2(mid + half * 1.7f, y + 128 * s), dark, 0, 0, dark);
            line(hud_title, 30 * s, y, fade(176, 168, 148, 1)); line(hud_name, 54 * s, y + 38 * s, fade(232, 226, 210, 1)); }
    }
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

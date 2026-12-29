// The few Vulkan declarations the add-on and its test need (values from the public Vulkan specification).
#pragma once
#include <stdint.h>
typedef void *VkH;                  // dispatchable handles
typedef uint64_t VkN;               // non-dispatchable handles
#define VKF __stdcall
struct VkAppInfo { int32_t sType; const void *pNext; const char *app; uint32_t appV; const char *eng; uint32_t engV, api; };
struct VkInstCI { int32_t sType; const void *pNext; uint32_t flags; const VkAppInfo *app; uint32_t nl; const char *const *l; uint32_t ne; const char *const *e; };
struct VkPoolCI { int32_t sType; const void *pNext; uint32_t flags, family; };
struct VkCbAI { int32_t sType; const void *pNext; VkN pool; uint32_t level, count; };
struct VkCbBI { int32_t sType; const void *pNext; uint32_t flags; const void *inh; };
struct VkFenceCI { int32_t sType; const void *pNext; uint32_t flags; };
struct VkSubmit { int32_t sType; const void *pNext; uint32_t nw; const VkN *w; const uint32_t *ws; uint32_t nc; const VkH *c; uint32_t ns; const VkN *s; };
struct VkRange { uint32_t aspect, mip, mips, layer, layers; };
struct VkImgBar { int32_t sType; const void *pNext; uint32_t sa, da; int32_t ol, nl; uint32_t sq, dq; VkN image; VkRange r; };
struct VkRAtt { int32_t sType; const void *pNext; VkN view; int32_t layout, resolveMode; VkN rview; int32_t rlayout, load, store; float clear[4]; };
struct VkRInfo { int32_t sType; const void *pNext; uint32_t flags; int32_t x, y; uint32_t w, h, layers, viewMask, nc; const VkRAtt *c, *d, *s; };
struct VkQFam { uint32_t flags, count, ts, g[3]; };
#define VK_FUNCS(X) \
 X(int32_t, vkCreateInstance, (const VkInstCI*, const void*, VkH*)) \
 X(void, vkDestroyInstance, (VkH, const void*)) \
 X(int32_t, vkEnumeratePhysicalDevices, (VkH, uint32_t*, VkH*)) \
 X(void, vkGetPhysicalDeviceProperties, (VkH, void*)) \
 X(void, vkGetPhysicalDeviceQueueFamilyProperties, (VkH, uint32_t*, VkQFam*)) \
 X(void, vkGetDeviceQueue, (VkH, uint32_t, uint32_t, VkH*)) \
 X(int32_t, vkCreateCommandPool, (VkH, const VkPoolCI*, const void*, VkN*)) \
 X(void, vkDestroyCommandPool, (VkH, VkN, const void*)) \
 X(int32_t, vkAllocateCommandBuffers, (VkH, const VkCbAI*, VkH*)) \
 X(int32_t, vkBeginCommandBuffer, (VkH, const VkCbBI*)) \
 X(int32_t, vkEndCommandBuffer, (VkH)) \
 X(int32_t, vkQueueSubmit, (VkH, uint32_t, const VkSubmit*, VkN)) \
 X(int32_t, vkCreateFence, (VkH, const VkFenceCI*, const void*, VkN*)) \
 X(void, vkDestroyFence, (VkH, VkN, const void*)) \
 X(int32_t, vkWaitForFences, (VkH, uint32_t, const VkN*, uint32_t, uint64_t)) \
 X(int32_t, vkResetFences, (VkH, uint32_t, const VkN*)) \
 X(int32_t, vkDeviceWaitIdle, (VkH)) \
 X(void, vkCmdPipelineBarrier, (VkH, uint32_t, uint32_t, uint32_t, uint32_t, const void*, uint32_t, const void*, uint32_t, const VkImgBar*)) \
 X(void, vkCmdBeginRendering, (VkH, const VkRInfo*)) \
 X(void, vkCmdEndRendering, (VkH))
#define X(r, n, a) typedef r (VKF *PFN_##n) a;
VK_FUNCS(X)
#undef X

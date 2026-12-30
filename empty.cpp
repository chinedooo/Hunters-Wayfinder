// An add-on that does nothing: it only shows whether virus scanners object to the compiler and its libraries.
#include <windows.h>
#include <filesystem>
#include <future>
#include <string>
extern "C" __declspec(dllexport) const char *NAME = "Empty test add-on";
extern "C" __declspec(dllexport) const char *DESCRIPTION = "Does nothing.";
// Never called; it is here so the same parts of the C++ library are linked in as in the map.
extern "C" __declspec(dllexport) int Unused(const wchar_t *p) { return std::async(std::launch::async, [p] { std::error_code e; return int(std::filesystem::exists(p, e)); }).get(); }
BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, void *) { if (reason == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(h); return TRUE; }

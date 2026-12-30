// The few SDL3 declarations the map uses, laid out as in SDL 3.2 (the game loads the real SDL3.dll).
#pragma once
#include <stdint.h>
typedef uint8_t Uint8; typedef int16_t Sint16; typedef uint16_t Uint16; typedef uint32_t Uint32; typedef int32_t Sint32; typedef uint64_t Uint64;
typedef Uint32 SDL_JoystickID, SDL_WindowID, SDL_KeyboardID, SDL_MouseID, SDL_Keycode, SDL_MouseButtonFlags; typedef Uint16 SDL_Keymod;
typedef struct SDL_Window SDL_Window;
enum { SDL_EVENT_WINDOW_FOCUS_GAINED = 0x20E, SDL_EVENT_WINDOW_FOCUS_LOST, SDL_EVENT_KEY_DOWN = 0x300, SDL_EVENT_KEY_UP, SDL_EVENT_TEXT_INPUT = 0x303,
       SDL_EVENT_MOUSE_MOTION = 0x400, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_EVENT_MOUSE_BUTTON_UP, SDL_EVENT_MOUSE_WHEEL,
       SDL_EVENT_GAMEPAD_AXIS_MOTION = 0x650, SDL_EVENT_GAMEPAD_BUTTON_DOWN, SDL_EVENT_GAMEPAD_BUTTON_UP, SDL_EVENT_GAMEPAD_ADDED, SDL_EVENT_GAMEPAD_REMOVED };
typedef enum { SDL_SCANCODE_UNKNOWN = 0, SDL_SCANCODE_INSERT = 73 } SDL_Scancode;
typedef enum { SDL_GAMEPAD_BUTTON_INVALID = -1, SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_NORTH, SDL_GAMEPAD_BUTTON_BACK,
       SDL_GAMEPAD_BUTTON_GUIDE, SDL_GAMEPAD_BUTTON_START, SDL_GAMEPAD_BUTTON_LEFT_STICK, SDL_GAMEPAD_BUTTON_RIGHT_STICK, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER } SDL_GamepadButton;
typedef enum { SDL_GAMEPAD_TYPE_UNKNOWN, SDL_GAMEPAD_TYPE_STANDARD, SDL_GAMEPAD_TYPE_XBOX360, SDL_GAMEPAD_TYPE_XBOXONE, SDL_GAMEPAD_TYPE_PS3, SDL_GAMEPAD_TYPE_PS4, SDL_GAMEPAD_TYPE_PS5 } SDL_GamepadType;
#define SDL_KMOD_SHIFT 0x0003u
#define SDL_KMOD_CTRL 0x00C0u
#define SDL_KMOD_ALT 0x0300u
#define SDL_BUTTON_LEFT 1
#define SDL_BUTTON_MIDDLE 2
#define SDL_BUTTON_RIGHT 3
#define SDL_BUTTON_LMASK 1u
#define SDLK_RETURN 0x0du
#define SDLK_ESCAPE 0x1bu
#define SDLK_MINUS 0x2du
#define SDLK_EQUALS 0x3du
#define SDLK_E 0x65u
#define SDLK_H 0x68u
#define SDLK_M 0x6du
#define SDLK_Q 0x71u
#define SDLK_R 0x72u
#define SDLK_V 0x76u
#define SDLK_F1 0x4000003au
#define SDLK_F9 0x40000042u
#define SDLK_F10 0x40000043u
#define SDLK_INSERT 0x40000049u
#define SDLK_HOME 0x4000004au
#define SDLK_RIGHT 0x4000004fu
#define SDLK_LEFT 0x40000050u
#define SDLK_DOWN 0x40000051u
#define SDLK_UP 0x40000052u
#define SDLK_SPACE 0x20u
#define SDLK_KP_MINUS 0x40000056u
#define SDLK_KP_PLUS 0x40000057u
#define SDLK_KP_ENTER 0x40000058u
#define SDL_HEAD Uint32 type; Uint32 reserved; Uint64 timestamp;
typedef struct { SDL_HEAD } SDL_CommonEvent;
typedef struct { SDL_HEAD SDL_WindowID windowID; SDL_KeyboardID which; SDL_Scancode scancode; SDL_Keycode key; SDL_Keymod mod; Uint16 raw; bool down; bool repeat; } SDL_KeyboardEvent;
typedef struct { SDL_HEAD SDL_WindowID windowID; const char* text; } SDL_TextInputEvent;
typedef struct { SDL_HEAD SDL_WindowID windowID; SDL_MouseID which; SDL_MouseButtonFlags state; float x, y, xrel, yrel; } SDL_MouseMotionEvent;
typedef struct { SDL_HEAD SDL_WindowID windowID; SDL_MouseID which; Uint8 button; bool down; Uint8 clicks; Uint8 padding; float x, y; } SDL_MouseButtonEvent;
typedef struct { SDL_HEAD SDL_WindowID windowID; SDL_MouseID which; float x, y; int direction; float mouse_x, mouse_y; Sint32 integer_x, integer_y; } SDL_MouseWheelEvent;
typedef struct { SDL_HEAD SDL_JoystickID which; Uint8 axis, padding1, padding2, padding3; Sint16 value; Uint16 padding4; } SDL_GamepadAxisEvent;
typedef struct { SDL_HEAD SDL_JoystickID which; Uint8 button; bool down; Uint8 padding1, padding2; } SDL_GamepadButtonEvent;
typedef struct { SDL_HEAD SDL_JoystickID which; } SDL_GamepadDeviceEvent;
union SDL_Event { Uint32 type; SDL_CommonEvent common; SDL_KeyboardEvent key; SDL_TextInputEvent text; SDL_MouseMotionEvent motion; SDL_MouseButtonEvent button; SDL_MouseWheelEvent wheel;
       SDL_GamepadAxisEvent gaxis; SDL_GamepadButtonEvent gbutton; SDL_GamepadDeviceEvent gdevice; Uint8 padding[128]; };
static_assert(sizeof(SDL_Event) == 128);
extern "C" {
Uint64 SDL_GetTicks(void); SDL_Window* SDL_GetWindowFromID(SDL_WindowID); float SDL_GetWindowPixelDensity(SDL_Window*); SDL_Window** SDL_GetWindows(int*);
bool SDL_SetWindowSize(SDL_Window*, int, int); void SDL_free(void*); bool SDL_GetWindowSizeInPixels(SDL_Window*, int*, int*); SDL_WindowID SDL_GetWindowID(SDL_Window*);
bool SDL_PushEvent(SDL_Event*); bool SDL_RunOnMainThread(void (*)(void*), void*, bool); SDL_GamepadType SDL_GetGamepadTypeForID(SDL_JoystickID);
}

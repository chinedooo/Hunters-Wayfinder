// SPDX-License-Identifier: GPL-2.0-or-later
// Calls into the game. The game's own functions take their arguments the way a PlayStation 4 does (System V), not the way Windows does.
// GCC knows both; for Microsoft's compiler sysv.asm moves the arguments over. Whole numbers and pointers only, at most six.
#pragma once
#include <cstdint>
#include <type_traits>
#ifdef _MSC_VER
extern "C" uint64_t SysvCall(uint64_t f, uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t g);
template <typename T> uint64_t SysvArg(T v) {
    static_assert(sizeof(T) <= 8 && (std::is_integral_v<T> || std::is_pointer_v<T>));
    if constexpr (std::is_pointer_v<T>) return reinterpret_cast<uint64_t>(v); else return static_cast<uint64_t>(v);
}
template <typename R, typename... A> R Game(uint64_t f, A... a) {
    static_assert(sizeof...(A) <= 6);
    const uint64_t v[6] = {SysvArg(a)...}, r = SysvCall(f, v[0], v[1], v[2], v[3], v[4], v[5]);
    if constexpr (std::is_same_v<R, bool>) return (r & 0xff) != 0;
    else if constexpr (std::is_pointer_v<R>) return reinterpret_cast<R>(r);
    else if constexpr (!std::is_void_v<R>) return static_cast<R>(r);
}
#else
template <typename R, typename... A> R Game(uint64_t f, A... a) { return reinterpret_cast<__attribute__((sysv_abi)) R (*)(A...)>(f)(a...); }
#endif

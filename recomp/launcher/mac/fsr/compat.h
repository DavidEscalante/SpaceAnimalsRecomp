// Noms de la bibliothèque C de Windows employés par le SDK d'AMD, pour clang sous macOS.
#pragma once
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <string>
#include <locale>
#ifdef __cplusplus
#include <new>
#include <utility>
template <class T, size_t N> constexpr size_t ffx_countof(T (&)[N]) { return N; }
#define _countof(a) ffx_countof(a)
inline int wcscpy_s(wchar_t* d, size_t n, const wchar_t* s) { if (!n) return 1; size_t i = 0; for (; i + 1 < n && s[i]; i++) d[i] = s[i]; d[i] = 0; return 0; }
template <size_t N> inline int wcscpy_s(wchar_t (&d)[N], const wchar_t* s) { return wcscpy_s(d, N, s); }
inline int strcpy_s(char* d, size_t n, const char* s) { if (!n) return 1; snprintf(d, n, "%s", s); return 0; }
template <size_t N> inline int strcpy_s(char (&d)[N], const char* s) { return strcpy_s(d, N, s); }
inline int wcstombs_s(size_t* out, char* d, size_t n, const wchar_t* s, size_t count) {
    size_t i = 0;
    for (; i + 1 < n && i < count && s[i]; i++) d[i] = s[i] < 128 ? (char)s[i] : '?';
    if (n) d[i] = 0;
    if (out) *out = i + 1;
    return 0;
}
#endif
#ifndef FFX_UNUSED
#define FFX_UNUSED(x) ((void)(x))
#endif
#define sprintf_s(buf, n, ...) snprintf(buf, n, __VA_ARGS__)
#ifndef _countof
#define _countof(a) (sizeof(a) / sizeof((a)[0]))
#endif

//
//  ZEPTO-8 — Fantasy console emulator
//
//  Copyright © 2016—2020 Sam Hocevar <sam@hocevar.net>
//
//  This program is free software. It comes without any warranty, to
//  the extent permitted by applicable law. You can redistribute it
//  and/or modify it under the terms of the Do What the Fuck You Want
//  to Public License, Version 2, as published by the WTFPL Task Force.
//  See http://www.wtfpl.net/ for more details.
//


#include <cmath>
#include <cctype>
#include <cstring>
#include <algorithm>

#define lpico8lib_c
#define LUA_LIB

#include "lua.h"

#include "lauxlib.h"
#include "lctype.h"
#include "llimits.h"
#include "lobject.h"
#include "pico_profile.h"

#define TAU 6.2831853071795864769252867665590057683936

#ifdef PICO_FAST_TRIG
#include "pico8_trig_table.h"

static inline z8::fix32 pico8_sin_fixed(z8::fix32 x) {
    const uint32_t phase = (uint32_t)x.bits() & 0xffffu;
    const uint32_t scaled = phase * (uint32_t)PICO8_TRIG_TABLE_SIZE;
    const uint32_t index = scaled >> 16;
    const uint32_t fraction = scaled & 0xffffu;
    const int32_t a = pico8_sin_table[index];
    const int32_t b = pico8_sin_table[index + 1];
    return z8::fix32::frombits(a + (int32_t)(((int64_t)(b - a) * fraction) >> 16));
}
#endif

static int pico8_max(lua_State *l) {
    PICO_PROFILE_SCOPE(PICO_PROFILE_MAX);
    lua_pushnumber(l, lua_Number::max(lua_tonumber(l, 1), lua_tonumber(l, 2)));
    return 1;
}

static int pico8_min(lua_State *l) {
    PICO_PROFILE_SCOPE(PICO_PROFILE_MIN);
    lua_pushnumber(l, lua_Number::min(lua_tonumber(l, 1), lua_tonumber(l, 2)));
    return 1;
}

static int pico8_mid(lua_State *l) {
    lua_Number x = lua_tonumber(l, 1);
    lua_Number y = lua_tonumber(l, 2);
    lua_Number z = lua_tonumber(l, 3);
    lua_pushnumber(l, x > y ? y > z ? y : lua_Number::min(x, z)
                            : x > z ? x : lua_Number::min(y, z));
    return 1;
}

static int pico8_ceil(lua_State *l) {
    lua_pushnumber(l, lua_Number::ceil(lua_tonumber(l, 1)));
    return 1;
}

static int pico8_flr(lua_State *l) {
    PICO_PROFILE_SCOPE(PICO_PROFILE_FLR);
    lua_pushnumber(l, lua_Number::floor(lua_tonumber(l, 1)));
    return 1;
}

static int pico8_cos(lua_State *l) {
    PICO_PROFILE_SCOPE(PICO_PROFILE_COS);
#ifdef PICO_FAST_TRIG
    const z8::fix32 x = lua_tonumber(l, 1);
    lua_pushnumber(l, pico8_sin_fixed(
        z8::fix32::frombits(x.bits() - 0x4000)));
#else
    lua_pushnumber(l, cast_num(std::cos(-TAU * (double)lua_tonumber(l, 1))));
#endif
    return 1;
}

static int pico8_sin(lua_State *l) {
    PICO_PROFILE_SCOPE(PICO_PROFILE_SIN);
#ifdef PICO_FAST_TRIG
    lua_pushnumber(l, pico8_sin_fixed(lua_tonumber(l, 1)));
#else
    lua_pushnumber(l, cast_num(std::sin(-TAU * (double)lua_tonumber(l, 1))));
#endif
    return 1;
}

static int pico8_atan2(lua_State *l) {
    PICO_PROFILE_SCOPE(PICO_PROFILE_ATAN2);
    lua_Number x = lua_tonumber(l, 1);
    lua_Number y = lua_tonumber(l, 2);
    // This could simply be atan2(-y,x) but since PICO-8 decided that
    // atan2(0,0) = 0.75 we need to do the same in our version.
#ifdef PICO_FAST_TRIG
    const float xf = (float)x.bits() * (1.0f / 65536.0f);
    const float yf = (float)y.bits() * (1.0f / 65536.0f);
    float a = 0.75f + std::atan2f(xf, yf) * (1.0f / (float)TAU);
    if (a >= 1.0f) a -= 1.0f;
    lua_pushnumber(l, z8::fix32::frombits((int32_t)(a * 65536.0f)));
#else
    double a = 0.75 + std::atan2((double)x, (double)y) / TAU;
    lua_pushnumber(l, cast_num(a >= 1 ? a - 1 : a));
#endif
    return 1;
}

static int pico8_sqrt(lua_State *l) {
    PICO_PROFILE_SCOPE(PICO_PROFILE_SQRT);
    lua_Number x = lua_tonumber(l, 1);
#ifdef PICO_FAST_TRIG
    if (x.bits() < 0) {
        lua_pushnumber(l, z8::fix32::frombits(0));
    } else {
        const float value = (float)x.bits() * (1.0f / 65536.0f);
        lua_pushnumber(l, z8::fix32::frombits(
            (int32_t)(std::sqrtf(value) * 65536.0f)));
    }
#else
    lua_pushnumber(l, cast_num(x.bits() >= 0 ? std::sqrt((double)x) : 0));
#endif
    return 1;
}

static int pico8_abs(lua_State *l) {
    lua_pushnumber(l, lua_Number::abs(lua_tonumber(l, 1)));
    return 1;
}

static int pico8_sgn(lua_State *l) {
    lua_pushnumber(l, cast_num(lua_tonumber(l, 1).bits() >= 0 ? 1.0 : -1.0));
    return 1;
}

static int pico8_band(lua_State *l) {
    PICO_PROFILE_SCOPE(PICO_PROFILE_BAND);
    lua_pushnumber(l, lua_tonumber(l, 1) & lua_tonumber(l, 2));
    return 1;
}

static int pico8_bor(lua_State *l) {
    lua_pushnumber(l, lua_tonumber(l, 1) | lua_tonumber(l, 2));
    return 1;
}

static int pico8_bxor(lua_State *l) {
    lua_pushnumber(l, lua_tonumber(l, 1) ^ lua_tonumber(l, 2));
    return 1;
}

static int pico8_bnot(lua_State *l) {
    lua_pushnumber(l, ~lua_tonumber(l, 1));
    return 1;
}

static int pico8_shl(lua_State *l) {
    lua_pushnumber(l, lua_tonumber(l, 1) << int(lua_tonumber(l, 2)));
    return 1;
}

static int pico8_lshr(lua_State *l) {
    PICO_PROFILE_SCOPE(PICO_PROFILE_LSHR);
    lua_pushnumber(l, lua_Number::lshr(lua_tonumber(l, 1), int(lua_tonumber(l, 2))));
    return 1;
}

static int pico8_shr(lua_State *l) {
    lua_pushnumber(l, lua_tonumber(l, 1) >> int(lua_tonumber(l, 2)));
    return 1;
}

static int pico8_rotl(lua_State *l) {
    lua_pushnumber(l, lua_Number::rotl(lua_tonumber(l, 1), int(lua_tonumber(l, 2))));
    return 1;
}

static int pico8_rotr(lua_State *l) {
    lua_pushnumber(l, lua_Number::rotr(lua_tonumber(l, 1), int(lua_tonumber(l, 2))));
    return 1;
}

static int pico8_tostr(lua_State *l) {
    char buffer[20];
    char const *s = buffer;
    auto hex = lua_toboolean(l, 2);
    switch (lua_type(l, 1))
    {
        case LUA_TNONE:
            // PICO-8 0.2.2 changelog: tostr() returns "" instead of nil
            buffer[0] = '\0';
            break;
        case LUA_TNUMBER: {
            lua_Number x = lua_tonumber(l, 1);
            if (hex) {
                uint32_t b = (uint32_t)x.bits();
                sprintf(buffer, "0x%04x.%04x", (unsigned int)((b >> 16) & 0xffff),
                        (unsigned int)(b & 0xffff));
            } else {
                lua_number2str(buffer, x);
            }
            break;
        }
        case LUA_TSTRING:
            lua_pushvalue(l, 1);
            return 1;
        case LUA_TBOOLEAN: s = lua_toboolean(l, 1) ? "true" : "false"; break;
        case LUA_TTABLE:
            // PICO-8 0.1.12d changelog: “__tostring metatable method
            // observed by tostr() / print() / printh()”
            if (luaL_callmeta(l, 1, "__tostring")) {
                luaL_tolstring(l, 1, NULL);
                return 1;
            }
            [[fallthrough]];
        case LUA_TFUNCTION:
            // PICO-8 0.1.12d changelog: “tostr(x,true) can also be used to view
            // the hex value of functions and tables (uses Lua's tostring)”
            if (hex) {
                luaL_tolstring(l, 1, NULL);
                return 1;
            }
            [[fallthrough]];
        default: sprintf(buffer, "[%s]", luaL_typename(l, 1)); break;
    }
    lua_pushstring(l, s);
    return 1;
}

static bool pico8_parse_int32(char const *s, size_t len, int32_t *result) {
    size_t i = 0;
    while (i < len && lisspace((unsigned char)s[i])) ++i;
    size_t end = len;
    while (end > i && lisspace((unsigned char)s[end - 1])) --end;
    bool negative = false;
    if (i < end && (s[i] == '+' || s[i] == '-')) {
        negative = s[i] == '-';
        ++i;
    }
    int base = 10;
    if (i + 1 < end && s[i] == '0') {
        if (s[i + 1] == 'x' || s[i + 1] == 'X') { base = 16; i += 2; }
        else if (s[i + 1] == 'b' || s[i + 1] == 'B') { base = 2; i += 2; }
    }
    if (i >= end) return false;
    uint32_t value = 0;
    for (; i < end; ++i) {
        const int c = (unsigned char)s[i];
        int digit;
        if (c >= '0' && c <= '9') digit = c - '0';
        else if (c >= 'a' && c <= 'f') digit = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') digit = c - 'A' + 10;
        else return false;
        if (digit >= base) return false;
        value = value * (uint32_t)base + (uint32_t)digit;
    }
    if (negative) value = 0u - value;
    *result = (int32_t)value;
    return true;
}

static int pico8_tonum(lua_State *l) {
    const int flags = lua_isnoneornil(l, 2) ? 0 : int(lua_tonumber(l, 2));
    const int type = lua_type(l, 1);

    if (type == LUA_TBOOLEAN) {
        lua_pushnumber(l, lua_Number::frombits(
            lua_toboolean(l, 1) ? 0x10000 : 0));
        return 1;
    }
    if (type == LUA_TNUMBER) {
        lua_pushvalue(l, 1);
        return 1;
    }

    size_t len = 0;
    char const *s = lua_tolstring(l, 1, &len);
    if (s == NULL) {
        if (flags & 0x4) lua_pushnumber(l, lua_Number::frombits(0));
        return (flags & 0x4) ? 1 : 0;
    }

    if (flags & 0x1) {
        uint32_t value = 0;
        for (size_t i = 0; i < len; ++i) {
            const int c = (unsigned char)s[i];
            int digit = 0;
            if (c >= '0' && c <= '9') digit = c - '0';
            else if (c >= 'a' && c <= 'f') digit = c - 'a' + 10;
            else if (c >= 'A' && c <= 'F') digit = c - 'A' + 10;
            value = (value << 4) | (uint32_t)digit;
        }
        if (flags & 0x2)
            lua_pushnumber(l, lua_Number::frombits((int32_t)value));
        else
            lua_pushnumber(l, lua_Number((double)value));
        return 1;
    }

    if (flags & 0x2) {
        int32_t value;
        if (!pico8_parse_int32(s, len, &value)) {
            if (flags & 0x4) lua_pushnumber(l, lua_Number::frombits(0));
            return (flags & 0x4) ? 1 : 0;
        }
        lua_pushnumber(l, lua_Number::frombits(value));
        return 1;
    }

    lua_Number ret;
    if (!luaO_str2d(s, len, &ret)) {
        if (flags & 0x4) lua_pushnumber(l, lua_Number::frombits(0));
        return (flags & 0x4) ? 1 : 0;
    }
    lua_pushnumber(l, ret);
    return 1;
}

static int pico8_chr(lua_State *l) {
    const int count = lua_gettop(l);
    luaL_Buffer buffer;
    char *output = luaL_buffinitsize(l, &buffer, (size_t)count);
    for (int index = 0; index < count; ++index)
        output[index] = (char)(uint8_t)luaL_checknumber(l, index + 1);
    luaL_pushresultsize(&buffer, (size_t)count);
    return 1;
}

static int pico8_ord(lua_State *l) {
    if (lua_type(l, 1) != LUA_TSTRING) {
        lua_pushnil(l);
        return 1;
    }
    size_t len;
    int n = 0;
    char const *s = lua_tolstring(l, 1, &len);
    if (!lua_isnoneornil(l, 2)) {
        if (!lua_isnumber(l, 2)) {
            lua_pushnil(l);
            return 1;
        }
        n = int(lua_tonumber(l, 2)) - 1;
    }
    if (n < 0 || size_t(n) >= len) {
        lua_pushnil(l);
        return 1;
    }
    lua_pushnumber(l, uint8_t(s[n]));
    return 1;
}

static int pico8_split(lua_State *l) {
    size_t count = 0, hlen;
    char const *haystack = luaL_checklstring(l, 1, &hlen);
    if (!haystack)
        return 0;
    lua_newtable(l);
    // Split either by chunk size or by needle position
    int size = 0;
    char needle = ',';
    if (lua_isnumber(l, 2)) {
        size = int(lua_tonumber(l, 2));
        if (size <= 0)
            size = 1;
    } else if (lua_isstring(l, 2)) {
        needle = *lua_tostring(l, 2);
    }
    auto convert = lua_isnone(l, 3) || lua_toboolean(l, 3);
    char const *end = haystack + hlen + (!size && needle);
    for (char const *parser = haystack; parser < end; ) {
        lua_Number num;
        char const *next = size ? parser + size
                         : needle ? strchr(parser, needle) : parser + 1;
        if (!next || next > end)
            next = haystack + hlen;
        char saved = *next; // temporarily put a null terminator here
        *(char *)next = '\0';
        if (convert && luaO_str2d(parser, next - parser, &num))
            lua_pushnumber(l, num);
        else
            lua_pushstring(l, parser);
        *(char *)next = saved;
        lua_rawseti(l, -2, int(++count));
        parser = next + (!size && needle);
    }
    return 1;
}

static const luaL_Reg pico8lib[] = {
  {"max",   pico8_max},
  {"min",   pico8_min},
  {"mid",   pico8_mid},
  {"ceil",  pico8_ceil},
  {"flr",   pico8_flr},
  {"cos",   pico8_cos},
  {"sin",   pico8_sin},
  {"atan2", pico8_atan2},
  {"sqrt",  pico8_sqrt},
  {"abs",   pico8_abs},
  {"sgn",   pico8_sgn},
  {"band",  pico8_band},
  {"bor",   pico8_bor},
  {"bxor",  pico8_bxor},
  {"bnot",  pico8_bnot},
  {"shl",   pico8_shl},
  {"shr",   pico8_shr},
  {"lshr",  pico8_lshr},
  {"rotl",  pico8_rotl},
  {"rotr",  pico8_rotr},
  {"tostr", pico8_tostr},
  {"tonum", pico8_tonum},
  {"chr",   pico8_chr},
  {"ord",   pico8_ord},
  {"split", pico8_split},
  {NULL, NULL}
};


/*
** Register PICO-8 functions in global table
*/
LUAMOD_API int luaopen_pico8 (lua_State *L) {
  lua_pushglobaltable(L);
  luaL_setfuncs(L, pico8lib, 0);
  return 1;
}

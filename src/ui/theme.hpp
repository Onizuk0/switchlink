#pragma once
#include <SDL2/SDL_pixels.h>

namespace switchlink::theme {
inline constexpr SDL_Color kBgColor       = {10, 16, 28, 255};
inline constexpr SDL_Color kPanelColor    = {20, 30, 48, 220};
inline constexpr SDL_Color kCardColor     = {26, 38, 62, 230};
inline constexpr SDL_Color kCardFocus     = {38, 64, 108, 245};
inline constexpr SDL_Color kHintBgColor   = {14, 22, 36, 235};
inline constexpr SDL_Color kAccentColor   = {46, 124, 246, 255};
inline constexpr SDL_Color kAccentHover   = {76, 155, 255, 255};
inline constexpr SDL_Color kBorderNormal  = {62, 84, 122, 200};
inline constexpr SDL_Color kBorderFocus   = {120, 198, 255, 255};
inline constexpr SDL_Color kTextPrimary   = {242, 246, 255, 255};
inline constexpr SDL_Color kTextMuted     = {156, 174, 202, 255};
inline constexpr SDL_Color kGoodGreen     = {86, 228, 138, 255};
inline constexpr SDL_Color kWarnYellow    = {252, 202, 82, 255};
} // namespace switchlink::theme

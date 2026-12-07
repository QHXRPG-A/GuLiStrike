#pragma once
#include "GuLiNetCapability.h"

namespace GuLiNet::RuntimeEffectRecipe
{
inline constexpr const char* Name="runtime_effect_recipe";
inline constexpr std::uint32_t Version=1;
struct Recipe {ObjectKey Effect,Source;Id Admission;Bytes State;};
// Borrows the immutable checkpoint only for the duration of validation or encoding.
struct RecipeView {ObjectKey Effect,Source;Id Admission;std::span<const std::uint8_t> State;};
GULINETCORE_API Bytes Encode(const Recipe& Value);
GULINETCORE_API Bytes EncodeView(const RecipeView& Value);
GULINETCORE_API bool Decode(std::span<const std::uint8_t> Bytes,Recipe& Out);
GULINETCORE_API bool DecodeView(std::span<const std::uint8_t> Bytes,RecipeView& Out);
}

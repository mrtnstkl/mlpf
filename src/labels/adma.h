#pragma once

#include <array>
#include <cstddef>

struct adma_function
{
	float begin = 0, range = 20, scale = 2.5, shift = 0;
	enum normalized_function
	{
		constant,
		linear,
		sqrt,
		log10,
		sin,
		saddle,
		smooth_saddle,
		pow2,
	} preset;

	static constexpr const char* const preset_names[] =
	{
		"constant",
		"linear",
		"sqrt",
		"log10",
		"sin",
		"cubic",
		"smooth",
		"quadratic",
	};

	adma_function(normalized_function preset = smooth_saddle);

	[[nodiscard]] float operator()(float delta) const;

	template <size_t N>
	void apply(std::array<float, N>& map) const
	{
		for (size_t i = 0; i < N; ++i)
			map[i] = operator()(static_cast<float>(i));
	}

	template <size_t N>
	std::array<float, N> get_map() const
	{
		std::array<float, N> map;
		apply(map);
		return map;
	}
};

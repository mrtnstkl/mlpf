#include "adma.h"

#include <cmath>
#include <numbers>

adma_function::adma_function(normalized_function function)
	: preset(function)
{
}

float adma_function::operator()(float diff) const
{
	const float d = std::max(0.f, (diff - begin) / range);
	switch (preset)
	{
	case constant:
		return scale + shift;
	case linear:
		return d * scale + shift;
	case sqrt:
		return std::sqrt(d) * scale + shift;
	case log10:
		return std::log10(d * 10.f + 1.f) * scale + shift;
	case sin:
		return (-std::cos(std::numbers::pi * std::min(1.f, d)) + 1.f) * (scale / 2.f) + shift;
	case saddle:
		return (1.f + std::pow(d - 1.f, 3.f)) * scale + shift;
	case smooth_saddle:
		return (std::log10(d * 10.f + 1.f) * scale) + (std::pow(d, 2.f) * scale) / 10.f + shift;
	case pow2:
		return std::pow(d, 2.f) * scale + shift;
	}
	return 0.f;
}

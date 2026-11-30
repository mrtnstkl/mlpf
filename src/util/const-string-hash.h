#pragma once

#include <algorithm>
#include <string>


template <size_t N>
struct string_literal_wrapper
{
	const size_t n = N;
	char str[N];
	constexpr string_literal_wrapper(const char(&str)[N]);
};

using const_str_hash_t = std::size_t;

constexpr const_str_hash_t constexpr_hash(const std::string_view str) noexcept;

template <string_literal_wrapper Str>
consteval const_str_hash_t constexpr_hash() noexcept;

template <size_t N>
constexpr string_literal_wrapper<N>::string_literal_wrapper(const char(&str)[N])
{
	std::copy_n(str, N, this->str);
}

constexpr const_str_hash_t constexpr_hash(const std::string_view str) noexcept
{
	size_t result = 0;
	for (const char c : str)
	{
		result = (result * 31) ^ c;
	}
	return result;
}

template <string_literal_wrapper Str>
consteval const_str_hash_t constexpr_hash() noexcept
{
	size_t result = 0;
	for (size_t i = 0; i < Str.n - 1; ++i)
	{
		result = (result * 31) ^ Str.str[i];
	}
	return result;
}

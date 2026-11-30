#pragma once

#include <array>
#include <vector>

#include "imgui.h"

template <typename T, size_t N>
class scrolling_buffer
{
	std::array<T, N> data_;
	size_t head_index_ = N - 1;
	size_t count_ = 0;

public:
	scrolling_buffer() = default;
	scrolling_buffer(const T& default_value)
	{
		data_.fill(default_value);
	}

	void insert(const T& value)
	{
		++count_;
		data_[head_index_] = value;
		head_index_ = (head_index_ + 1) % N;
	}

	void clear()
	{
		data_.fill(T{});
		head_index_ = N - 1;
		count_ = 0;
	}

	size_t fill_count()
	{
		return std::min(count_ + 1, N);
	}


	T& operator[](size_t i)
	{
		i = N - i % N;
		return data_[(head_index_ + i) % N];
	}

	T* data()
	{
		return data_.data();
	}

	constexpr size_t size()
	{
		return N;
	}

	size_t head_index()
	{
		return head_index_;
	}
};

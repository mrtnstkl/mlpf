#pragma once

#include <type_traits>
#include <utility>
#include <variant>

template <typename Map1Type, typename Map2Type>
class dual_map_iterator
{
	static_assert(std::is_same<typename Map1Type::key_type, typename Map2Type::key_type>::value, "dual_map_iterator: Map key types must be the same");
public:
	using key_type = const typename Map1Type::key_type*;
	using value_pointer1 = typename Map1Type::value_type::second_type*;
	using value_pointer2 = typename Map2Type::value_type::second_type*;
	using variant = std::variant<value_pointer1, value_pointer2>;
	using value_type = std::pair<key_type, typename std::conditional<std::is_same_v<value_pointer1, value_pointer2>, value_pointer1, variant>::type>;
	using iterator_category = std::forward_iterator_tag;
	using difference_type = std::ptrdiff_t;
	using pointer = value_type*;
	using reference = value_type&;

private:
	Map1Type::const_iterator it1_, end1_;
	Map2Type::const_iterator it2_, end2_;
	value_type current_value_;
	bool at_end = false;

public:
	dual_map_iterator(Map1Type::const_iterator it1, Map1Type::const_iterator end1,
					Map2Type::const_iterator it2, Map2Type::const_iterator end2)
		: it1_(it1), end1_(end1), it2_(it2), end2_(end2)
	{
		operator++();
	}
	value_type operator*() const
	{
		return current_value_;
	}
	dual_map_iterator& operator++()
	{
		if (it1_ == end1_)
		{
			// 1 is at end
			if (it2_ == end2_)
				// both are at end -> do nothing
				at_end = true;
			else
			{
				// only 1 is at end -> advance 2
				current_value_.first = &it2_->first;
				current_value_.second = (value_pointer2)&it2_->second;
				++it2_;
			}
		}
		else
		{
			// 1 is not at end
			if (it2_ == end2_)
			{
				// only 2 is at end -> advance 1
				current_value_.first = &it1_->first;
				current_value_.second = (value_pointer1)&it1_->second;
				++it1_;
			}
			else
			{
				// neither are at end -> check which to advance
				if (it1_->first <= it2_->first)
				{
					// next1 is lower than next2 -> advance 1
					current_value_.first = &it1_->first;
					current_value_.second = (value_pointer1)&it1_->second;
					++it1_;
				}
				else
				{
					// next2 is lower than next1 -> advance 2
					current_value_.first = &it2_->first;
					current_value_.second = (value_pointer2)&it2_->second;
					++it2_;

				}
			}
		}
		return *this;
	}
	bool operator==(const dual_map_iterator& other) const
	{
		return it1_ == other.it1_ && it2_ == other.it2_ && at_end == other.at_end;
	}
	bool operator!=(const dual_map_iterator& other) const
	{
		return !(*this == other);
	}
};

// Helper function to create a begin iterator
template <typename Map1Type, typename Map2Type>
dual_map_iterator<Map1Type, Map2Type> make_dual_map_begin(const Map1Type& map1, const Map2Type& map2)
{
	return dual_map_iterator<Map1Type, Map2Type>(map1.begin(), map1.end(), map2.begin(), map2.end());
}

// Helper function to create an end iterator
template <typename Map1Type, typename Map2Type>
dual_map_iterator<Map1Type, Map2Type> make_dual_map_end(const Map1Type& map1, const Map2Type& map2)
{
	return dual_map_iterator<Map1Type, Map2Type>(map1.end(), map1.end(), map2.end(), map2.end());
}

template <typename Map1Type, typename Map2Type>
class dual_map_range
{
	Map1Type& map1_;
	Map2Type& map2_;
public:
	dual_map_range(Map1Type& map1, Map2Type& map2)
		: map1_(map1), map2_(map2)
	{
	}
	auto begin()
	{
		return make_dual_map_begin(map1_, map2_);
	}
	auto end()
	{
		return make_dual_map_end(map1_, map2_);
	}
};

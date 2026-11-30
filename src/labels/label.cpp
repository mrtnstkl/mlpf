#include "label.h"

#include <algorithm>


label_buffer::label_buffer(const label_buffer &other)
{
	all = other.all;
	partition = std::span(all.begin(), other.partition.size());
}

label_buffer &label_buffer::operator=(const label_buffer &other)
{
	all = other.all;
	partition = std::span(all.begin(), other.partition.size());
	return *this;
}

void label_buffer::reset_partition()
{
	partition = all;
}

void label_buffer::shrink_partition()
{
	auto part_end = std::partition(partition.begin(), partition.end(), [](const label &l) { return l.has_label; });
	partition = std::span(partition.begin(), part_end);
}

void label_buffer::reshrink_partition()
{
	reset_partition();
	shrink_partition();
}

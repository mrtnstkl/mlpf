#include "processors.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

#include "conflict-graph.h"
#include "geo.h"
#include "peak.h"
#include "label.h"


static bool check_overlap(const label& l1, const label& l2)
{
	return !(l1.ss_x + l1.w < l2.ss_x || l2.ss_x + l2.w < l1.ss_x || l1.ss_y + l1.h < l2.ss_y || l2.ss_y + l2.h < l1.ss_y);
}

static bool check_overlap_centered(const label& l1, const label& l2)
{
	const auto l1_x = l1.ss_x - l1.w / 2.f;
	const auto l1_y = l1.ss_y - l1.h / 2.f;
	const auto l2_x = l2.ss_x - l2.w / 2.f;
	const auto l2_y = l2.ss_y - l2.h / 2.f;
	return !(l1_x + l1.w < l2_x || l2_x + l2.w < l1_x || l1_y + l1.h < l2_y || l2_y + l2.h < l1_y);
}

static bool check_overlap_centered_scaled(const label& l1, const label& l2, float s1, float s2)
{
	const auto l1_w = l1.w + s1;
	const auto l1_h = l1.h + s1;
	const auto l1_x = l1.ss_x - l1_w / 2.f;
	const auto l1_y = l1.ss_y - l1_h / 2.f;
	const auto l2_w = l2.w + s2;
	const auto l2_h = l2.h + s2;
	const auto l2_x = l2.ss_x - l2_w / 2.f;
	const auto l2_y = l2.ss_y - l2_h / 2.f;
	return !(l1_x + l1_w < l2_x || l2_x + l2_w < l1_x || l1_y + l1_h < l2_y || l2_y + l2_h < l1_y);
}

static bool check_overlap_centered_shifted(const label& l1, const label& l2)
{
	const auto l1_x = l1.ss_x - l1.w / 2.f;
	const auto l1_y = l1.ss_y - l1.h / 2.f;
	const auto l2_x = l2.ss_x - l2.w / 2.f;
	const auto l2_y = l2.ss_y - l2.h / 2.f;
	return !(l1_x + l1.w < l2_x || l2_x + l2.w < l1_x || (l1_y + l1.h + l1.shift) < (l2_y + l2.shift) || (l2_y + l2.h + l2.shift) < (l1_y + l1.shift));
}


processors::processor_function processors::random_hider(const unsigned chance)
{
	return [=](std::span<label> peaks)
	{
		for (auto &p : peaks)
		{
			p.has_label = rand() % chance == 0;
		}
	};
}

processors::processor_function processors::label_setter(const bool visible)
{
	return [=](std::span<label> peaks)
	{
		#pragma omp parallel for schedule(static)
		for (auto &p : peaks)
		{
			p.had_label = p.has_label;
			p.has_label = visible;
		}
	};
}

processors::processor_function processors::distance_sorter(bool descending)
{
	return [=](std::span<label> peaks)
	{
		std::sort(peaks.begin(), peaks.end(),
			descending
			? [](const label &a, const label &b) -> bool
			{ return a.distance > b.distance; }
			: [](const label &a, const label &b) -> bool
			{ return a.distance < b.distance; }
		);
	};
}

processors::processor_function processors::importance_sorter(bool descending)
{
	return [=](std::span<label> peaks)
	{
		std::sort(peaks.begin(), peaks.end(),
			descending
			? [](const label &a, const label &b) -> bool
			{ return a.importance > b.importance; }
			: [](const label &a, const label &b) -> bool
			{ return a.importance < b.importance; }
		);
	};
}

processors::processor_function processors::distance_importance_sorter()
{
	return [](std::span<label> peaks)
	{
		std::sort(peaks.begin(), peaks.end(),
			[](const label &a, const label &b) -> bool
			{ return (1.f / a.distance) * a.importance > (1.f / b.distance) * b.importance; }
		);
	};
}

processors::processor_function processors::weight_sorter()
{
	return [](std::span<label> peaks)
	{
		std::sort(peaks.begin(), peaks.end(),
			[](const label &a, const label &b) -> bool
			{ return a.weight > b.weight; }
		);
	};
}

processors::processor_function processors::distance_calculator(float lat, float lon, float height)
{
	return [=](std::span<label> peaks)
	{
		const auto ref_point = glm::vec3{lon, height / (geo::degree_distance * 1000.f), lat};
		#pragma omp parallel for schedule(static)
		for (auto &v : peaks)
		{
			v.distance = glm::length(ref_point - glm::vec3{v.x, v.y, v.z});
		}
	};
}

processors::processor_function processors::importance_setter(peak_points& poi_collection)
{
	return [&](std::span<label> peaks)
	{
		if (peaks.empty())
			return;
		#pragma omp parallel for schedule(static)
		for (auto &v : peaks)
		{
			v.importance = std::max(poi_collection.get(v.id).prominence, 1.f);
		}
		importance_sorter(false)(peaks);
		float last_importance = peaks.front().importance;
		for (auto &v : peaks)
		{
			if (v.importance <= last_importance)
				v.importance = std::nextafter(last_importance, std::numeric_limits<float>::max());
			last_importance = v.importance;
		}
	};
}

processors::processor_function processors::distance_culler(std::array<float, 13> cutoff_distances)
{
	return [=](std::span<label> peaks)
	{
		#pragma omp parallel for schedule(static)
		for (auto &v : peaks)
		{
			const auto lower_clamped = std::max<float>(1.f, v.importance);
			const auto index = std::min<size_t>(std::log2(lower_clamped), cutoff_distances.size() - 1);
			v.has_label &= v.distance < cutoff_distances[index];
		}
	};
}

processors::processor_function processors::count_until_label_area_sum(const float limit, size_t* out_count)
{
	return [=](std::span<label> peaks)
	{
		float sum = 0;
		size_t count = 0;
		for (auto& v : peaks)
		{
			sum += v.h * v.w;
			if (sum > limit)
				break;
			++count;
		}
		*out_count = count;
	};
}

processors::screenspace::processor_function processors::screenspace::frustum_culler(const float screen_w, const float screen_h, const float tolerance)
{
	if (tolerance == 0.f)
	{
		return [=](std::span<label> labels)
		{
			for (auto &l : labels)
				l.has_label = !(l.ss_x < 0 || l.ss_x > screen_w || l.ss_y < 0 || l.ss_y > screen_h);
		};
	}
	return [=](std::span<label> labels)
	{
		const float x_min = -tolerance;
		const float x_max = screen_w + tolerance;
		const float y_min = -tolerance;
		const float y_max = screen_h + tolerance;
		for (auto &l : labels)
			l.has_label = !(l.ss_x < x_min || l.ss_x > x_max || l.ss_y < y_min || l.ss_y > y_max);
	};
}

processors::screenspace::processor_function processors::screenspace::primitive_label_alg(bool reverse)
{
	return !reverse
	? [](std::span<label> labels)
	{
		for (size_t i = 0; i < labels.size(); ++i)
		{
			const auto &a = labels[i];
			if (!a.has_label)
			{
				continue;
			}
			for (size_t j = i + 1; j < labels.size(); ++j)
			{
				auto &b = labels[j];

				if (check_overlap_centered(a, b))
				{
					// labels a and b overlap
					b.has_label = false;
				}
			}
		}
	}
	: [](std::span<label> labels)
	{
		for (auto a = labels.rbegin(); a != labels.rend(); ++a)
		{
			if (a->has_label)
			{
				continue;
			}
			for (auto b = a + 1; b != labels.rend(); ++b)
			{
				if (check_overlap_centered(*a, *b))
				{
					// labels a and b overlap
					b->has_label = false;
				}
			}
		}
	};
}

processors::screenspace::processor_function processors::screenspace::scaled_label_alg(const float scale, size_t* comparison_counter)
{
	static size_t counter_sink;
	if (!comparison_counter)
		comparison_counter = &counter_sink;
	return [=](std::span<label> labels)
	{
		*comparison_counter = 0;
		for (size_t i = 0; i < labels.size(); ++i)
		{
			const auto &a = labels[i];
			if (!a.has_label)
			{
				continue;
			}
			for (size_t j = i + 1; j < labels.size(); ++j)
			{
				auto &b = labels[j];

				if (check_overlap_centered_scaled(a, b, scale, scale))
				{
					// labels a and b overlap
					b.has_label = false;
				}
				++*comparison_counter;
			}
		}
	};
}

processors::screenspace::processor_function processors::screenspace::scaled_label_alg_graph_builder(const float scale, conflict_graph& out_graph)
{
	return [scale, graph = &out_graph](std::span<label> labels)
	{
		for (auto& v : labels)
			graph->add_node(v.id, v.weight);

		for (size_t i = 0; i < labels.size(); ++i)
		{
			const auto &a = labels[i];
			for (size_t j = i + 1; j < labels.size(); ++j)
			{
				const auto &b = labels[j];
				if (check_overlap_centered_scaled(a, b, scale, scale))
				{
					// labels a and b overlap
					graph->add_conflict(a.id, b.id);
				}
			}
		}
	};
}

processors::screenspace::processor_function processors::screenspace::adaptive_margin_label_alg(std::span<const float> scale_map, size_t* comparison_counter)
{
	static size_t counter_sink;
	if (!comparison_counter)
		comparison_counter = &counter_sink;
	return [=](std::span<label> labels)
	{
		*comparison_counter = 0;
		for (size_t i = 0; i < labels.size(); ++i)
		{
			const auto &a = labels[i];
			if (!a.has_label)
				continue;
			for (size_t j = i + 1; j < labels.size(); ++j)
			{
				auto &b = labels[j];
				if (!b.has_label)
					continue;
				const float scale = scale_map[std::min(j - i, scale_map.size() - 1)];

				const auto a_half_scaled_w = a.w * scale / 2.f;
				const auto a_half_scaled_h = a.h * scale / 2.f;

				const auto a_left = a.ss_x - a_half_scaled_w;
				const auto a_right = a.ss_x + a_half_scaled_w;
				const auto a_top = a.ss_y - a_half_scaled_h;
				const auto a_bottom = a.ss_y + a_half_scaled_h;

				if (!(a_left > b.ss_x || a_right < b.ss_x || a_top > b.ss_y || a_bottom < b.ss_y))
				{
					// labels a and b overlap
					b.has_label = false;
				}
				++*comparison_counter;
			}
		}
	};
}

processors::screenspace::processor_function processors::screenspace::adaptive_margin_label_alg_graph_builder(std::span<const float> scale_map, conflict_graph& out_graph)
{
	return [scale_map, graph = &out_graph](std::span<label> labels)
	{
		for (auto& v : labels)
			graph->add_node(v.id, v.weight);

		for (size_t i = 0; i < labels.size(); ++i)
		{
			const auto &a = labels[i];
			for (size_t j = i + 1; j < labels.size(); ++j)
			{
				const auto &b = labels[j];
				const float scale = scale_map[std::min(j - i, scale_map.size() - 1)];

				const auto a_half_scaled_w = a.w * scale / 2.f;
				const auto a_half_scaled_h = a.h * scale / 2.f;

				const auto a_left = a.ss_x - a_half_scaled_w;
				const auto a_right = a.ss_x + a_half_scaled_w;
				const auto a_top = a.ss_y - a_half_scaled_h;
				const auto a_bottom = a.ss_y + a_half_scaled_h;

				if (!(a_left > b.ss_x || a_right < b.ss_x || a_top > b.ss_y || a_bottom < b.ss_y))
				{
					// labels a and b overlap
					graph->add_conflict(a.id, b.id);
				}
			}
		}
	};
}

processors::screenspace::processor_function processors::screenspace::primitive_shifting_label_alg()
{
#define _ALP_BOTTOM(l) l.ss_y + l.h * .5f
#define _ALP_TOP(l) l.ss_y - l.h * .5f
	return [](std::span<label> labels)
	{
		static std::array<std::pair<float, float>, 256> column;
		for (int i = 0; i < labels.size(); ++i)
		{
			auto &a = labels[i];
			if (!a.has_label)
				continue;
			const float column_l = a.ss_x - a.w / 2.f;
			const float column_r = a.ss_x + a.w / 2.f;
			int column_fill = 0;
			for (int j = i - 1; j >= 0 && column_fill < column.size(); --j)
			{
				auto &b = labels[j];
				if (!b.has_label)
					continue;
				if (b.ss_x + b.w / 2.f > column_l && b.ss_x - b.w / 2.f < column_r && _ALP_BOTTOM(a) > _ALP_TOP(b) + b.shift)
				{
					column[column_fill].first = _ALP_BOTTOM(b) + b.shift;
					column[column_fill].second = _ALP_TOP(b) + b.shift;
					++column_fill;
				}
			}
			std::sort(column.begin(), column.begin() + column_fill,
				[](std::pair<float, float> a, std::pair<float, float> b) { return a.first > b.first; });
			float max_y = _ALP_BOTTOM(a);
			for (int k = 0; k < column_fill; ++k)
			{
				const float a_top = _ALP_TOP(a) + a.shift;
				const float k_bottom = column[k].first;
				if (a_top >= k_bottom)
					break;
				max_y = std::min(max_y, column[k].second);
				a.shift = max_y - (a.ss_y + a.h * .5f);
			}
		}
	};
#undef _ALP_BOTTOM
#undef _ALP_TOP
}

processors::screenspace::processor_function processors::screenspace::distance_sorter(bool descending)
{
	return descending
	? [](std::span<label> labels)
	{
			std::sort(labels.begin(), labels.end(),
			[](const label &a, const label &b) -> bool
			{ return a.distance > b.distance; }
		);
	}
	: [](std::span<label> labels)
	{
			std::sort(labels.begin(), labels.end(),
			[](const label &a, const label &b) -> bool
			{ return a.distance < b.distance; }
		);
	};
}

processors::screenspace::processor_function processors::screenspace::count_until_label_area_sum(float limit, size_t* out_count)
{
	return [=](std::span<label> labels)
	{
		float sum = 0;
		size_t count = 0;
		for (auto& l : labels)
		{
			sum += l.h * l.w;
			if (sum > limit)
				break;
			++count;
		}
		*out_count = count;
	};
}

processors::screenspace::processor_function processors::screenspace::sync_label_status()
{
	return {};
}

processors::screenspace::processor_function processors::screenspace::sync_label_shift()
{
	return {};
}

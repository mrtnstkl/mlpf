#pragma once

#include <cstddef>
#include <span>

#include "conflict-graph.h"
#include "peak.h"
#include "label.h"


namespace processors
{
	using processor_function = label_buffer::processor_function;

	[[nodiscard]] processor_function random_hider(unsigned chance = 2);
	[[nodiscard]] processor_function label_setter(bool visible);

	[[nodiscard]] processor_function distance_sorter(bool descending);
	[[nodiscard]] processor_function importance_sorter(bool descending);
	[[nodiscard]] processor_function distance_importance_sorter();
	[[nodiscard]] processor_function weight_sorter();

	[[nodiscard]] processor_function distance_calculator(float lat, float lon, float height);

	[[nodiscard]] processor_function importance_setter(peak_points& poi_collection);
	[[nodiscard]] processor_function distance_culler(std::array<float, 13> cutoff_distances);

	[[nodiscard]] processor_function count_until_label_area_sum(float limit, size_t* out_count);
}

namespace processors::screenspace
{
	using processor_function = label_buffer::ss_processor_function;

	[[nodiscard]] processor_function frustum_culler(float screen_w, float screen_h, float tolerance = 0);

	[[nodiscard]] processor_function primitive_label_alg(bool reverse = false);
	[[nodiscard]] processor_function scaled_label_alg(float scale, size_t* comparison_counter = nullptr);
	[[nodiscard]] processor_function scaled_label_alg_graph_builder(float scale, conflict_graph& out_graph);
	[[nodiscard]] processor_function adaptive_margin_label_alg(std::span<const float> scale_map, size_t* comparison_counter = nullptr);
	[[nodiscard]] processor_function adaptive_margin_label_alg_graph_builder(std::span<const float> scale_map, conflict_graph& out_graph);
	[[nodiscard]] processor_function primitive_shifting_label_alg();

	[[nodiscard]] processor_function distance_sorter(bool descending);

	[[nodiscard]] processor_function count_until_label_area_sum(float limit, size_t* out_count);

	[[deprecated]] [[nodiscard]] processor_function sync_label_status();
	[[deprecated]] [[nodiscard]] processor_function sync_label_shift();
}

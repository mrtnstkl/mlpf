#include "pipeline-steps.h"
#include <fstream>

#include "adma.h"
#include "gui.h"
#include "imgui.h"
#include "implot.h"
#include "processors.h"
#include "geo.h"


pipeline_step::pipeline_step(const char *name)
	: name_(name)
{
}
bool pipeline_step::is_configurable() const
{
	return is_configurable_;
}
void pipeline_step::set_data(std::shared_ptr<pipeline_data> data)
{
	data_ = data;
}
const char *pipeline_step::name() const
{
	return name_;
}
const char* pipeline_step::desc() const
{
	return desc_;
}
const char *pipeline_step::log() const
{
	return log_;
}
void pipeline_step::draw()
{
	is_configurable_ = false;
}

world_pipeline_step::world_pipeline_step(const char *name)
	: pipeline_step(name)
{
}

screenspace_pipeline_step::screenspace_pipeline_step(const char *name)
	: pipeline_step(name)
{
}

buffer_processor_pipeline_step::buffer_processor_pipeline_step(const char *name)
	: pipeline_step(name)
{
}

pipeline::world_space_mapper::world_space_mapper()
	: world_pipeline_step("Explicit Worldspace Mapping")
{
	is_configurable_ = false;
}
void pipeline::world_space_mapper::process(std::span<label>)
{
}

pipeline::screenspace_mapper::screenspace_mapper()
	: screenspace_pipeline_step("Explicit Screenspace Mapping")
{
	is_configurable_ = false;
}
void pipeline::screenspace_mapper::process(std::span<label>)
{
}

pipeline::label_setter::label_setter(bool visibility)
	: world_pipeline_step("Label Resetter"), visibility(visibility ? 1 : 0)
{
	desc_ = "Sets all labels to either visible or hidden.";
}
void pipeline::label_setter::process(std::span<label> labels)
{
	for (auto &label : labels)
			label.shift = 0;
	processors::label_setter(visibility != 0)(labels);
}
void pipeline::label_setter::draw()
{
	ImGui::Combo("Visibility", &visibility, "Hide\0Show\0\0");
}

pipeline::distance_calculator::distance_calculator()
	: world_pipeline_step("Distance Calculator")
{
	is_configurable_ = false;
	desc_ = "Calculates the distance of each label from the camera position.";
}
void pipeline::distance_calculator::process(std::span<label> labels)
{
	const auto camera_pos = data_->camera_position.value();
	processors::distance_calculator(
		camera_pos.z / -geo::degree_distance,
		camera_pos.x / geo::degree_distance,
		camera_pos.y * 1000.f
	)(labels);
}

pipeline::weight_calculator::weight_calculator()
	: world_pipeline_step("Weight Calculator")
{
	is_configurable_ = true;
	desc_ = "Calculates the weight of each label based on its importance and the stored distance.";
}
void pipeline::weight_calculator::process(std::span<label> labels)
{
	for (auto &label : labels)
		label.weight = (std::pow(label.importance, importance_weight) / label.distance) * (label.had_label ? persistence : 1.f);
}

void pipeline::weight_calculator::draw()
{
	ImGui::SliderFloat("bias", &importance_weight, 0.1f, 5.f);
	MLPF_TOOLTIP("how much the importance of a label affects its weight");
	ImGui::SliderFloat("persistence", &persistence, 1.f, 5.f);
	MLPF_TOOLTIP("by how much the weight of previously active labels is scaled");
}

pipeline::distance_culler::distance_culler(std::array<float, 13> cutoff_distances)
	: world_pipeline_step("Distance Culler"), cutoff_distances(cutoff_distances)
{
	desc_ = "Hides labels that are beyond a certain distance from the camera.";
	for (auto &v : distance_culler::cutoff_distances)
		v /= geo::degree_distance;
}
void pipeline::distance_culler::process(std::span<label> labels)
{
	processors::distance_culler(cutoff_distances)(labels);
}
void pipeline::distance_culler::draw()
{
	if (ImGui::Button("reset to default"))
	{
		cutoff_distances = default_cutoff_distances;
		for (int i = 0; i < cutoff_distances.size(); ++i)
			cutoff_distances[i] /= geo::degree_distance;
	}
	float min = 0.f;
	for (int i = 0; i < cutoff_distances.size() - 1; ++i)
	{
		ImGui::PushID(i);
		float km = std::max(cutoff_distances[i] * geo::degree_distance, min);
		const bool changed = ImGui::SliderFloat("", &km, 0.f, 500.f, "%.1fkm");
		cutoff_distances[i] = km / geo::degree_distance;
		min = km;
		if (changed)
		{
			// todo temporal_.bypass = true;
			for (int j = i; j >= 0; --j)
				cutoff_distances[j] = std::min(cutoff_distances[j], cutoff_distances[i]);
		}
		ImGui::SameLine();
		ImGui::Text("%.0f - %.0f", std::pow(2, i), std::pow(2, i + 1));
		ImGui::PopID();
	}
}

pipeline::frustum_culler::frustum_culler()
	: screenspace_pipeline_step("Frustum Culler")
{
	desc_ = "Hides labels that are outside the screen bounds.";
}
void pipeline::frustum_culler::process(std::span<label> labels)
{
	const auto [fb_width, fb_height] = data_->screen_dimensions.value();
	processors::screenspace::frustum_culler(fb_width, fb_height, tolerance)(labels);
}
void pipeline::frustum_culler::draw()
{
	ImGui::SliderFloat("tolerance", &tolerance, 0.f, 200.f);
	MLPF_TOOLTIP("by how many pixels the screen bounds are extended outward for culling");
}

pipeline::sorter::sorter(sort_method sort_method)
	: world_pipeline_step("Sorter"), method(sort_method)
{
	desc_ = "Sorts labels based on a selected metric: weight(default), distance, or importance.";
}
void pipeline::sorter::process(std::span<label> labels)
{
	switch (method)
	{
	case sort_method::distance:
		processors::distance_sorter(false)(labels);
		break;
	case sort_method::importance:
		processors::importance_sorter(true)(labels);
		break;
	case sort_method::weight:
		processors::weight_sorter()(labels);
		break;
	}
}
void pipeline::sorter::draw()
{
	static const char *sort_types[] = {"Distance", "Importance", "Weight"};
	ImGui::Combo("Sort type", reinterpret_cast<int *>(&method), sort_types, IM_ARRAYSIZE(sort_types));
}

pipeline::simple_label_alg::simple_label_alg(float scale)
	: screenspace_pipeline_step("Simple Label Alg"), scale(scale)
{
	desc_ = "A simple static margin label placement algorithm that hides overlapping labels.";
}
void pipeline::simple_label_alg::process(std::span<label> labels)
{
	processors::screenspace::scaled_label_alg(scale, &comparison_metrics_)(labels);
	std::snprintf(log_, sizeof(log_), "comparisons: %zu", comparison_metrics_);
}
void pipeline::simple_label_alg::draw()
{
	ImGui::SliderFloat("scale", &scale, 0.1f, 10.f);
}
size_t pipeline::simple_label_alg::comparison_count() const
{
	return comparison_metrics_;
}

pipeline::adaptive_margin_label_alg::adaptive_margin_label_alg(adma_function scale_func)
	: screenspace_pipeline_step("Adaptive Margins"), scale_func(scale_func)
{
	desc_ = "The adaptive margin algorithm that adjusts label collider size based on weight rank difference.";
	generate_scale_map();
}
void pipeline::adaptive_margin_label_alg::generate_scale_map()
{
	scale_func.apply(scale_func_precomp_);
}
void pipeline::adaptive_margin_label_alg::process(std::span<label> labels)
{
	processors::screenspace::adaptive_margin_label_alg(scale_func_precomp_, &comparison_metrics_)(labels);
	std::snprintf(log_, sizeof(log_), "comparisons: %zu", comparison_metrics_);
}
void pipeline::adaptive_margin_label_alg::draw()
{
	bool func_change = false;
	func_change |= ImGui::SliderFloat("begin", &scale_func.begin, 0, 25, "%.0f");
	func_change |= ImGui::SliderFloat("range", &scale_func.range, 1.f, 100.f);
	func_change |= ImGui::SliderFloat("scale", &scale_func.scale, 0.f, 10.f);
	func_change |= ImGui::SliderFloat("shift", &scale_func.shift, 0.f, 5.f);
	func_change |= ImGui::Combo("function", reinterpret_cast<int *>(&scale_func.preset), adma_function::preset_names, IM_ARRAYSIZE(adma_function::preset_names));
	if (func_change)
	{
		generate_scale_map();
	}
	draw_plot();
}
void pipeline::adaptive_margin_label_alg::draw_plot()
{
	static const auto xs = []()
	{
		decltype(scale_func_precomp_) xs;
		for (size_t i = 0; i < xs.size(); ++i)
			xs[i] = i;
		return xs;
	}();
	if (ImPlot::BeginPlot("Bounding Box Scale Plot"))
	{
		ImPlot::SetupAxisLimits(ImAxis_X1, 0, 160);
		ImPlot::SetupAxisLimits(ImAxis_Y1, 0, 12);
		ImPlot::SetupAxes("rank difference", "collider scale", ImPlotAxisFlags_LockMin, ImPlotAxisFlags_LockMin);
		ImPlot::PlotLine("s", xs.data(), scale_func_precomp_.data(), scale_func_precomp_.size());
		ImPlot::EndPlot();
	}
}
size_t pipeline::adaptive_margin_label_alg::comparison_count() const
{
	return comparison_metrics_;
}

pipeline::lerp_adaptive_margin_label_alg::lerp_adaptive_margin_label_alg(adma_function scale_func, adma_function scale_func_moving)
	: adaptive_margin_label_alg(scale_func), scale_func_moving(scale_func_moving)
{
	desc_ = "The adaptive margin algorithm that adjusts label collider size based on weight rank difference. Supports interpolation between two scale functions.";
	generate_scale_map();
}
void pipeline::lerp_adaptive_margin_label_alg::generate_scale_map()
{
	adaptive_margin_label_alg::generate_scale_map();
	scale_func_moving.apply(scale_func_precomp_moving_);
}
void pipeline::lerp_adaptive_margin_label_alg::process(std::span<label> labels)
{
	const float lerp_factor = data_->lerp_factor.value_or(0.f);
	for (size_t i = 0; i < scale_func_precomp_lerped_.size(); ++i)
		scale_func_precomp_lerped_[i] = scale_func_precomp_[i] * (1 - lerp_factor)
			+ scale_func_precomp_moving_[i] * lerp_factor;
	processors::screenspace::adaptive_margin_label_alg(scale_func_precomp_lerped_, &comparison_metrics_)(labels);
	std::snprintf(log_, sizeof(log_), "comparisons: %zu", comparison_metrics_);
}
void pipeline::lerp_adaptive_margin_label_alg::draw()
{
	if (ImGui::BeginTabBar("margin-functions"))
	{
		bool func_change = false;
		if (ImGui::BeginTabItem("Still"))
		{
			func_change |= ImGui::SliderFloat("begin", &scale_func.begin, 0, 25, "%.0f");
			func_change |= ImGui::SliderFloat("range", &scale_func.range, 1.f, 100.f);
			func_change |= ImGui::SliderFloat("scale", &scale_func.scale, 0.f, 10.f);
			func_change |= ImGui::SliderFloat("shift", &scale_func.shift, 0.f, 5.f);
			func_change |= ImGui::Combo("preset", reinterpret_cast<int *>(&scale_func.preset), adma_function::preset_names, IM_ARRAYSIZE(adma_function::preset_names));
			if (ImGui::SmallButton("still -> moving"))
			{
				scale_func_moving = scale_func;
				func_change = true;
			}
			ImGui::EndTabItem();
		}
		if (ImGui::BeginTabItem("Moving"))
		{
			func_change |= ImGui::SliderFloat("begin", &scale_func_moving.begin, 0, 25, "%.0f");
			func_change |= ImGui::SliderFloat("range", &scale_func_moving.range, 1.f, 100.f);
			func_change |= ImGui::SliderFloat("scale", &scale_func_moving.scale, 0.f, 10.f);
			func_change |= ImGui::SliderFloat("shift", &scale_func_moving.shift, 0.f, 5.f);
			func_change |= ImGui::Combo("preset", reinterpret_cast<int *>(&scale_func_moving.preset), adma_function::preset_names, IM_ARRAYSIZE(adma_function::preset_names));
			if (ImGui::SmallButton("still <- moving"))
			{
				scale_func = scale_func_moving;
				func_change = true;
			}
			ImGui::EndTabItem();
		}
		ImGui::EndTabBar();
		if (func_change)
			generate_scale_map();
	}
	static const auto xs = []()
	{
		decltype(scale_func_precomp_moving_) xs;
		for (size_t i = 0; i < xs.size(); ++i)
			xs[i] = i;
		return xs;
	}();
	if (ImPlot::BeginPlot("Bounding Box Scale Plot"))
	{
		ImPlot::SetupAxisLimits(ImAxis_X1, 0, 100);
		ImPlot::SetupAxisLimits(ImAxis_Y1, 0, 10);
		ImPlot::SetupAxes("rank difference", "collider scale", ImPlotAxisFlags_LockMin, ImPlotAxisFlags_LockMin);
		ImPlot::PlotLine("still", xs.data(), scale_func_precomp_.data(), scale_func_precomp_.size());
		ImPlot::PlotLine("lerped", xs.data(), scale_func_precomp_lerped_.data(), scale_func_precomp_lerped_.size());
		ImPlot::PlotLine("moving", xs.data(), scale_func_precomp_moving_.data(), scale_func_precomp_moving_.size());
		ImPlot::EndPlot();
	}
}

pipeline::grace_preprocessor::grace_preprocessor()
	: buffer_processor_pipeline_step("Grace Preprocessor")
{
	desc_ = "Resets the grace period of already culled labels.";
	is_configurable_ = false;
}
void pipeline::grace_preprocessor::process(label_buffer &labels)
{
	for (auto &v : std::span(labels.all.begin() + labels.partition.size(), labels.all.end()))
		v.grace_period = 0;
}

pipeline::grace::grace(int decrement, int grace_period, int grace_feather)
	: buffer_processor_pipeline_step("Grace Period"), decrement(decrement), grace_period(grace_period), grace_feather(grace_feather)
{
	desc_ = "Keeps labels active for a certain number of frames after newly appearing.";
	is_configurable_ = true;
}
void pipeline::grace::process(label_buffer &labels)
{
	grace_feather = std::max(1, grace_feather);
	for (auto& v : labels.partition)
	{
		if (v.grace_period > 0)
		{
			// the grace period is running
			// => decrement it and keep the label active
			v.grace_period = std::max(0, v.grace_period - decrement);
			v.has_label = true;
		}
		else if (v.has_label)
		{
			if (v.grace_period < 0)
				// the grace period is in a pending state
				// the label is active
				// => start the grace period
				v.grace_period = grace_period + std::rand() % grace_feather;
			else
				// the label is active
				// the grace period has expired (it is 0)
				// => do nothing (grace period stays expired)
				;
		}
		else
		{
			// 1. the label is not active
			// 2. the grace period has expired
			// => set the grace period to pending, such that it can activate once the label becomes active again
			v.grace_period = -1;
		}
	}
}
void pipeline::grace::draw()
{
	ImGui::SliderInt("decrement", &decrement, 1, 50);
	MLPF_TOOLTIP("by how much the grace value is reduced each frame");
	ImGui::DragInt("grace period", &grace_period, 1, 0, 2000);
	MLPF_TOOLTIP("the initial grace value that a label receives after appearing")
	ImGui::DragInt("grace feather", &grace_feather, 1, 0, 1000);
	MLPF_TOOLTIP("the range of randomization for the initial grace value");
}

pipeline::label_shifter::label_shifter()
	: screenspace_pipeline_step("Label Shifter")
{
	desc_ = "Shifts labels upward to resolve any visual overlap. Supports lerp.";
	is_configurable_ = false;
}
void pipeline::label_shifter::process(std::span<label> labels)
{
	processors::distance_sorter(false)(labels);
	processors::screenspace::primitive_shifting_label_alg()(labels);
	if (data_->lerp_factor.has_value())
	{
		const float shift_factor = 1.f - data_->lerp_factor.value();
		for (auto &label : labels)
			label.shift *= shift_factor;
	}
}

pipeline::utils::simple_label_alg_graph_builder::simple_label_alg_graph_builder(float scale)
	: screenspace_pipeline_step("Simple Label Alg Graph Builder"), scale(scale)
{
	is_configurable_ = false;
}

void pipeline::utils::simple_label_alg_graph_builder::process(std::span<label> labels)
{
	graph_.clear();
	graph_.add_camera(camera);
	processors::screenspace::scaled_label_alg_graph_builder(scale, graph_)(labels);
	try
	{
		std::ofstream of(output_path, std::ios::binary);
		graph_.write_weighted_cnf(of);
	}
	catch (const std::exception &e)
	{
		std::cerr << "[simple_label_alg_graph_builder] failed to write cnf: " << e.what() << std::endl;
	}
}

pipeline::utils::adaptive_margin_label_alg_graph_builder::adaptive_margin_label_alg_graph_builder(adma_function scale_func)
	: screenspace_pipeline_step("Adaptive Margin Graph Builder"), scale_func(scale_func)
{
	is_configurable_ = false;
	generate_scale_map();
}

void pipeline::utils::adaptive_margin_label_alg_graph_builder::generate_scale_map()
{
	scale_func.apply(adaptive_margin_scale_map_);
}

void pipeline::utils::adaptive_margin_label_alg_graph_builder::process(std::span<label> labels)
{
	graph_.clear();
	graph_.add_camera(camera);
	processors::screenspace::adaptive_margin_label_alg_graph_builder(adaptive_margin_scale_map_, graph_)(labels);
	try
	{
		std::ofstream of(output_path, std::ios::binary);
		graph_.write_weighted_cnf(of);
	}
	catch (const std::exception &e)
	{
		std::cerr << "[adaptive_margin_label_alg_graph_builder] failed to write cnf: " << e.what() << std::endl;
	}
}

std::unique_ptr<pipeline_step> pipeline::world_space_mapper::clone() const
{
	return std::make_unique<world_space_mapper>(*this);
}

std::unique_ptr<pipeline_step> pipeline::screenspace_mapper::clone() const
{
	return std::make_unique<screenspace_mapper>(*this);
}

std::unique_ptr<pipeline_step> pipeline::label_setter::clone() const
{
	return std::make_unique<label_setter>(*this);
}

std::unique_ptr<pipeline_step> pipeline::distance_calculator::clone() const
{
	return std::make_unique<distance_calculator>(*this);
}

std::unique_ptr<pipeline_step> pipeline::weight_calculator::clone() const
{
	return std::make_unique<weight_calculator>(*this);
}

std::unique_ptr<pipeline_step> pipeline::distance_culler::clone() const
{
	return std::make_unique<distance_culler>(*this);
}

std::unique_ptr<pipeline_step> pipeline::frustum_culler::clone() const
{
	return std::make_unique<frustum_culler>(*this);
}

std::unique_ptr<pipeline_step> pipeline::sorter::clone() const
{
	return std::make_unique<sorter>(*this);
}

std::unique_ptr<pipeline_step> pipeline::simple_label_alg::clone() const
{
	return std::make_unique<simple_label_alg>(*this);
}

std::unique_ptr<pipeline_step> pipeline::adaptive_margin_label_alg::clone() const
{
	return std::make_unique<adaptive_margin_label_alg>(*this);
}

std::unique_ptr<pipeline_step> pipeline::lerp_adaptive_margin_label_alg::clone() const
{
	return std::make_unique<lerp_adaptive_margin_label_alg>(*this);
}

std::unique_ptr<pipeline_step> pipeline::grace_preprocessor::clone() const
{
	return std::make_unique<grace_preprocessor>(*this);
}

std::unique_ptr<pipeline_step> pipeline::grace::clone() const
{
	return std::make_unique<grace>(*this);
}

std::unique_ptr<pipeline_step> pipeline::label_shifter::clone() const
{
	return std::make_unique<label_shifter>(*this);
}

std::unique_ptr<pipeline_step> pipeline::utils::simple_label_alg_graph_builder::clone() const
{
	return std::make_unique<simple_label_alg_graph_builder>(*this);
}

std::unique_ptr<pipeline_step> pipeline::utils::adaptive_margin_label_alg_graph_builder::clone() const
{
	return std::make_unique<adaptive_margin_label_alg_graph_builder>(*this);
}

#pragma once

#include <optional>
#include <span>
#include <array>
#include <memory>

#include "Camera.h"
#include "conflict-graph.h"
#include "glm/ext/matrix_float4x4.hpp"
#include "glm/ext/vector_float3.hpp"

#include "gui.h"
#include "label.h"
#include "adma.h"

struct pipeline_data
{
	std::optional<glm::vec3> camera_position;
	std::optional<glm::mat4> camera_matrix;
	std::optional<std::pair<int,int>> screen_dimensions;
	std::optional<float> lerp_factor;
};

class pipeline_step : public gui::gui_content
{
protected:
	const char* name_;
	const char* desc_ = nullptr;
	bool is_configurable_ = true;
	char log_[64] = {0};

	std::shared_ptr<pipeline_data> data_;
	pipeline_step(const char* name);

public:
	virtual ~pipeline_step() = default;
	void set_data(std::shared_ptr<pipeline_data> data);
	const char* name() const;
	const char* desc() const;
	const char* log() const;
	bool is_configurable() const;
	void draw() override;
	virtual std::unique_ptr<pipeline_step> clone() const = 0;
};

class world_pipeline_step : public pipeline_step
{
public:
	world_pipeline_step(const char* name);
	virtual ~world_pipeline_step() = default;
	virtual void process(std::span<label> labels) = 0;
};

class screenspace_pipeline_step : public pipeline_step
{
public:
	screenspace_pipeline_step(const char* name);
	virtual ~screenspace_pipeline_step() = default;
	virtual void process(std::span<label> labels) = 0;
};

class buffer_processor_pipeline_step : public pipeline_step
{
public:
	buffer_processor_pipeline_step(const char* name);
	virtual ~buffer_processor_pipeline_step() = default;
	virtual void process(label_buffer& buffer) = 0;
};

namespace pipeline
{
	class world_space_mapper : public world_pipeline_step
	{
	public:
		world_space_mapper();
		void process(std::span<label>) override;
		std::unique_ptr<pipeline_step> clone() const override;
	};

	class screenspace_mapper : public screenspace_pipeline_step
	{
	public:
		screenspace_mapper();
		void process(std::span<label>) override;
		std::unique_ptr<pipeline_step> clone() const override;
	};

	class label_setter : public world_pipeline_step
	{
	public:
		int visibility;
		label_setter(bool visibility);
		void process(std::span<label> labels) override;
		void draw() override;
		std::unique_ptr<pipeline_step> clone() const override;
	};

	class distance_calculator : public world_pipeline_step
	{
	public:
		distance_calculator();
		void process(std::span<label> labels) override;
		std::unique_ptr<pipeline_step> clone() const override;
	};

	class weight_calculator : public world_pipeline_step
	{
	public:
		float importance_weight = 1.0f;
		float persistence = 1.0f;
		weight_calculator();
		void process(std::span<label> labels) override;
		void draw() override;
		std::unique_ptr<pipeline_step> clone() const override;
	};

	class distance_culler : public world_pipeline_step
	{
		inline static std::array<float, 13> default_cutoff_distances = {10, 10, 20, 20, 30, 40, 60, 160, 300, 500, 5000, 5000, 1000000};
	public:
		std::array<float, 13> cutoff_distances;
		distance_culler(std::array<float, 13> cutoff_distances = default_cutoff_distances);
		void process(std::span<label> labels) override;
		void draw() override;
		std::unique_ptr<pipeline_step> clone() const override;
	};

	class frustum_culler : public screenspace_pipeline_step
	{
	public:
		float tolerance = 0.f;
		frustum_culler();
		void process(std::span<label> labels) override;
		void draw() override;
		std::unique_ptr<pipeline_step> clone() const override;
	};

	class sorter : public world_pipeline_step
	{
	public:
		enum class sort_method
		{
			distance,
			importance,
			weight
		} method;
		sorter(sort_method sort_method = sort_method::weight);
		void process(std::span<label> labels) override;
		void draw() override;
		std::unique_ptr<pipeline_step> clone() const override;
	};

	class simple_label_alg : public screenspace_pipeline_step
	{
		size_t comparison_metrics_;
	public:
		float scale = 1.0f;
		simple_label_alg(float scale = 1.0f);
		void process(std::span<label> labels) override;
		void draw() override;
		size_t comparison_count() const;
		std::unique_ptr<pipeline_step> clone() const override;
	};

	class adaptive_margin_label_alg : public screenspace_pipeline_step
	{
	protected:
		std::array<float, 1024> scale_func_precomp_;
		size_t comparison_metrics_;

	public:
		adma_function scale_func;
		adaptive_margin_label_alg(adma_function scale_func = adma_function::log10);
		virtual void generate_scale_map();
		void process(std::span<label> labels) override;
		void draw() override;
		void draw_plot();
		size_t comparison_count() const;
		std::unique_ptr<pipeline_step> clone() const override;
	};

	class lerp_adaptive_margin_label_alg : public adaptive_margin_label_alg
	{
		decltype(scale_func_precomp_) scale_func_precomp_moving_, scale_func_precomp_lerped_;

	public:
		adma_function scale_func_moving;
		lerp_adaptive_margin_label_alg(adma_function scale_func = adma_function::smooth_saddle, adma_function scale_func_moving = adma_function::smooth_saddle);
		void generate_scale_map() override;
		void process(std::span<label> labels) override;
		void draw() override;
		std::unique_ptr<pipeline_step> clone() const override;
	};

	class grace_preprocessor : public buffer_processor_pipeline_step
	{
	public:
		grace_preprocessor();
		void process(label_buffer& labels) override;
		std::unique_ptr<pipeline_step> clone() const override;
	};

	class grace : public buffer_processor_pipeline_step
	{
	public:
		int decrement = 1;
		int grace_period = 30;
		int grace_feather = 1;
		grace(int decrement = 1, int grace_period = 30, int grace_feather = 1);
		void process(label_buffer& labels) override;
		void draw() override;
		std::unique_ptr<pipeline_step> clone() const override;
	};

	class label_shifter : public screenspace_pipeline_step
	{
	public:
		label_shifter();
		void process(std::span<label> labels) override;
		std::unique_ptr<pipeline_step> clone() const override;
	};
}

namespace pipeline::utils
{
	class simple_label_alg_graph_builder : public screenspace_pipeline_step
	{
		conflict_graph graph_;
	public:
		float scale = 1.0f;
		dodo::perspective_camera camera;
		std::filesystem::path output_path;
		simple_label_alg_graph_builder(float scale = 1.0f);
		void process(std::span<label> labels) override;
		std::unique_ptr<pipeline_step> clone() const override;
	};

	class adaptive_margin_label_alg_graph_builder : public screenspace_pipeline_step
	{
		std::array<float, 1024> adaptive_margin_scale_map_;
		conflict_graph graph_;
	public:
		adma_function scale_func;
		dodo::perspective_camera camera;
		std::filesystem::path output_path;
		adaptive_margin_label_alg_graph_builder(adma_function scale_func = adma_function::log10);
		void generate_scale_map();
		void process(std::span<label> labels) override;
		std::unique_ptr<pipeline_step> clone() const override;
	};
}

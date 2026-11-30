#pragma once

#include <chrono>
#include <unordered_map>
#include <vector>
#include "Camera.h"
#include "GLFW/glfw3.h"
#include "glm/fwd.hpp"
#include "gui.h"
#include "map.h"
#include "message-bus.h"
#include "peak.h"
#include "pipeline.h"
#include "plot-buffer.h"


class label_placer : public gui::gui_window
{
	peak_points& pois_;
	map& map_;
	dodo::perspective_camera& camera_;
	GLFWwindow* window_;

	label_pipeline& pipeline_;
	std::vector<temporal_config> temporal_presets_;
	std::vector<scalefunc_config> scalefunc_presets_;

	mailbox mailbox_ { "labels" };

	struct
	{
		// general
		bool master_toggle = true;
		bool only_on_move = false;
		int rate_limit = 0;
		bool use_label_cap = false;
		int label_cap = 300;
		bool use_coverage_target = false; // experimental
		float coverage_target = .1; // experimental
		bool use_lerp = false;
		float lerp_time = 0.1f;
		float lerp_grow = 1;
		float lerp_decay = 1;
		bool freeze_pipeline = false; // experimental, deprecated
		bool export_conflict_graph = false;
		std::string sat_feedback;

		// debug
		int debug_table_height = 8;
		bool debug_table_only_active = true;
		bool debug_overlay = false;
	} gui_;

	std::vector<std::pair<const char*, uint64_t>> metrics_; // deprecated
	uint64_t metrics_total_ = 0;

	struct
	{
		glm::mat4 last_camera_matrix;
		std::chrono::steady_clock::time_point last_update;
		scrolling_buffer<float, 180> label_diff_buffer_x, label_diff_buffer_y, label_diff_buffer_timestamps;
		std::unordered_multimap<uint32_t, float> label_events;
		const std::chrono::steady_clock::time_point begin_tp = std::chrono::steady_clock::now();
		int last_label_diff = 0;
		bool master_bypass = false;
	} state_;


	void draw_window_contents() override;

	void process_labels();

	void process_messages();

	void draw_debug_gui();

public:

	label_placer(peak_points& pois, label_pipeline& pipeline, map& map, dodo::perspective_camera& camera, GLFWwindow* window);

	void draw() override;

};

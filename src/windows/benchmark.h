#pragma once

#include <atomic>
#include <memory>
#include <mutex>
#include <utility>
#include <vector>
#include "Camera.h"
#include "camera-controller.h"
#include "gui.h"
#include "peak.h"
#include "pipeline-steps.h"
#include "pipeline.h"

class benchmark_window : public gui::gui_window
{
	constexpr static const char* views_file = "data/benchmark/views.csv";
	constexpr static const char* movements_file = "data/benchmark/movements.csv";
	constexpr static const char* perf_file = "data/benchmark/perf-benchmark.csv";
	constexpr static const char* weight_file = "data/benchmark/weight-benchmark.csv";
	constexpr static const char* flicker_file = "data/benchmark/flicker-benchmark.csv";
	constexpr static const char* states_dir = "data/benchmark/states/";
	constexpr static const char* graphs_dir = "data/benchmark/graphs/";

	peak_points& peaks_;
	std::vector<dodo::perspective_camera> views_;
	std::vector<camera_track> movements_;
	camera_track movement_preview_;
	std::shared_ptr<dodo::perspective_camera> editor_camera_;
	label_pipeline& editor_pipeline_;

	label_pipeline static_pipeline_;
	label_pipeline cull_only_pipeline_;
	std::vector<std::pair<std::string, label_pipeline>> pipelines_;
	std::vector<std::pair<std::string, pipeline::adaptive_margin_label_alg>> overlap_processors_;

	std::atomic_bool running_ = false;
	std::atomic_bool cancel_ = false;
	std::atomic_uint benchmark_progress_ = 0;
	std::atomic_uint benchmark_size_ = 0;
	std::vector<std::string> benchmark_log_;
	std::mutex benchmark_log_mutex_;

	struct
	{
		float camera_near = .1f;
		float camera_far = 1500.f;
		float camera_fov = 80.f;
		int screen_width = 1920;
		int screen_height = 1080;
		float camera_speed = 50.f;
	} params_;

	struct
	{
		int gen_count = 50;
		int view_preview_index = 0;
		int movement_preview_index = 0;
		int alg_index = 0;
		bool preview_update_labels = false;
		bool sync_editor_pipeline = false;
		int performance_samples = 100;
		bool write_log = true;
		bool write_states = true;
		bool write_graph = false;
	} gui_;

	dodo::perspective_camera generate_camera();
	pipeline_data generate_pipeline_data(const dodo::perspective_camera& camera);

	void save_views();
	void load_views();

	void save_movements();
	void load_movements();

	void start_performance_benchmark(bool write_log = true, bool write_states = true, bool write_graph = false);
	void start_flicker_benchmark();
	void create_weight_benchmark();

	void configure_pipeline(label_pipeline& pipeline, pipeline::adaptive_margin_label_alg& overlap_processor);

protected:
	void draw_window_contents() override;

public:
	benchmark_window(peak_points& peaks, label_pipeline& editor_pipeline, std::shared_ptr<dodo::perspective_camera> camera);
	~benchmark_window() override = default;

	void load_editor_configuration(int index);
	void draw() override;
};

/*
need to:
- generate large number of random camera states and movements
- save those camera states and movements
- (performance):
	- load camera state
	- run pipeline on it several times
	- measure performance and calculate average
	- save result to file
- weight:
	- load camera state
	- calculate algorithmic weight
	- store algorithmic weight in metadata
	- export conflict graph for it
- flicker:
	- load camera movement
	- run flicker benchmark
	- calculate flicker average
	- store flicker results in file

class requires:
- camera states and movements (load from files)
- list of pipelines (hard code)
*/

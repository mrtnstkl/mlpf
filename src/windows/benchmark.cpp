#include "benchmark.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <memory>
#include <mutex>
#include <random>
#include <string>
#include <thread>

#include "Camera.h"
#include "adma.h"
#include "conflict-graph.h"
#include "geo.h"
#include "imgui.h"
#include "label-state.h"
#include "label.h"
#include "pipeline-steps.h"
#include "pipeline.h"
#include "timer.h"


dodo::perspective_camera benchmark_window::generate_camera()
{
	static float lon_range[] = {8.0f, 17.0f};
	static float alt_range[] = {4000.0f, 80'000.0f};
	static float lat_range[] = {46.0f, 48.0f};

	static float pitch_range[] = {-std::numbers::pi / 2, 0};
	static float yaw_range[] = {0, std::numbers::pi * 2};

	static std::random_device rd;
	static std::mt19937 gen(rd());

	static auto lon_dist = std::uniform_real_distribution<float>(lon_range[0], lon_range[1]);
	static auto lat_dist = std::uniform_real_distribution<float>(lat_range[0], lat_range[1]);
	static auto alt_dist = std::uniform_real_distribution<float>(alt_range[0], alt_range[1]);

	static auto pitch_dist = std::uniform_real_distribution<float>(pitch_range[0], pitch_range[1]);
	static auto yaw_dist = std::uniform_real_distribution<float>(yaw_range[0], yaw_range[1]);

	dodo::perspective_camera camera;
	camera.set_fov(params_.camera_fov);
	camera.set_aspect_ratio(params_.screen_width, params_.screen_height);
	camera.set_near(params_.camera_near);
	camera.set_far(params_.camera_far);

	camera.set_position(geo::real_to_world(lat_dist(gen), lon_dist(gen), alt_dist(gen)));
	camera.set_pitch(pitch_dist(gen));
	camera.set_yaw(yaw_dist(gen));

	return camera;
}

pipeline_data benchmark_window::generate_pipeline_data(const dodo::perspective_camera& camera)
{
	pipeline_data data;
	data.camera_matrix = camera.camera_matrix();
	data.camera_position = camera.position();
	data.screen_dimensions = {params_.screen_width, params_.screen_height};
	return data;
}

void benchmark_window::save_views()
{
	try
	{
		std::ofstream file(views_file);
		for (const auto& view : views_)
		{
			file << view.position().x << "," << view.position().y << "," << view.position().z << ","
				<< view.pitch() << "," << view.yaw() << "," << view.fov() << "," << view.aspect_ratio() << "\n";
		}
	}
	catch (const std::exception& e)
	{
		std::cerr << "failed to save views: " << e.what() << std::endl;
	}
}

void benchmark_window::load_views()
{
	views_.clear();
	try
	{
		std::ifstream file(views_file);
		std::string line;
		while (std::getline(file, line))
		{
			std::stringstream ss(line);
			float x, y, z, pitch, yaw, fov, aspect;
			char sep;
			ss >> x >> sep >> y >> sep >> z >> sep >> pitch >> sep >> yaw >> sep >> fov >> sep >> aspect;
			dodo::perspective_camera camera;
			camera.set_near(params_.camera_near);
			camera.set_far(params_.camera_far);
			camera.set_position({x, y, z});
			camera.set_pitch(pitch);
			camera.set_yaw(yaw);
			camera.set_fov(fov);
			camera.set_aspect_ratio(aspect);
			views_.push_back(camera);
		}
	}
	catch (const std::exception& e)
	{
		std::cerr << "failed to load views: " << e.what() << std::endl;
	}
}

void benchmark_window::save_movements()
{
	try
	{
		std::ofstream file(movements_file);
		for (const auto& movement : movements_)
		{
			const auto start = movement.start_pos();
			const auto end = movement.end_pos();
			const auto target = movement.target_pos();
			file << start.x << "," << start.y << "," << start.z << ","
				<< end.x << "," << end.y << "," << end.z << ","
				<< target.x << "," << target.y << "," << target.z << ","
				<< "\n";
		}
	}
	catch (const std::exception& e)
	{
		std::cerr << "failed to save movements: " << e.what() << std::endl;
	}
}

void benchmark_window::load_movements()
{
	movements_.clear();
	try
	{
		std::ifstream file(movements_file);
		std::string line;
		while (std::getline(file, line))
		{
			std::stringstream ss(line);
			float sx, sy, sz, ex, ey, ez, tx, ty, tz;
			char sep;
			ss >> sx >> sep >> sy >> sep >> sz >> sep >> ex >> sep >> ey >> sep >> ez >> sep >> tx >> sep >> ty >> sep >> tz;
			movements_.emplace_back(glm::vec3{sx, sy, sz}, glm::vec3{ex, ey, ez}, glm::vec3{tx, ty, tz}, params_.camera_speed);
		}
	}
	catch (const std::exception& e)
	{
		std::cerr << "failed to load movements: " << e.what() << std::endl;
	}
}

void benchmark_window::start_performance_benchmark(bool write_log, bool write_states, bool write_graph)
{
	if (running_)
		return;
	running_ = true;
	cancel_ = false;
	benchmark_progress_ = 0;
	benchmark_size_ = views_.size() * overlap_processors_.size() * gui_.performance_samples;
	benchmark_log_.clear();
	std::thread([&, write_log, write_states, write_graph]{
		char log_buffer[256];
		auto label_buffer = peaks_.get_buffer();
		for (size_t view_index = 0; view_index < views_.size(); view_index++)
		{
			auto& camera = views_[view_index];
			for (auto& [overlap_processor_name, overlap_processor] : overlap_processors_)
			{
				cull_only_pipeline_.data() = generate_pipeline_data(camera);
				cull_only_pipeline_.reset(label_buffer);
				cull_only_pipeline_.process();
				const auto n = label_buffer.partition.size();
				auto& pipeline = static_pipeline_;
				configure_pipeline(pipeline, overlap_processor);
				pipeline.data() = generate_pipeline_data(camera);
				const std::string name = std::to_string(view_index) + std::string("_") + overlap_processor_name;
				uint64_t total_time_ns = 0;
				uint64_t total_alg_only_time_ns = 0;
				// run samples
				for (int i = 0; i < gui_.performance_samples; i++)
				{
					if (cancel_)
					{
						running_ = false;
						return;
					}
					for (auto& l : label_buffer.all)
						l.had_label = false;
					std::chrono::time_point<std::chrono::steady_clock> preprocess_end;
					pipeline.reset(label_buffer);
					pipeline.insert_hook_before<pipeline::adaptive_margin_label_alg>("preprocess-timer", [&](struct label_buffer&){
						preprocess_end = std::chrono::steady_clock::now();
					}, true);
					const auto start = std::chrono::steady_clock::now();
					pipeline.process();
					const auto end = std::chrono::steady_clock::now();
					total_time_ns += std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
					total_alg_only_time_ns += std::chrono::duration_cast<std::chrono::nanoseconds>(end - preprocess_end).count();
					++benchmark_progress_;
				}
				const uint64_t avg_time_us = total_time_ns / gui_.performance_samples / 1000;
				const uint64_t avg_alg_time_us = total_alg_only_time_ns / gui_.performance_samples / 1000;
				const size_t label_count = label_buffer.partition.size();
				size_t comparisons = 0;
				if (const auto alg = pipeline.find_step<pipeline::adaptive_margin_label_alg>(); alg.has_value())
					comparisons = alg.value().second->comparison_count();
				else if (const auto alg = pipeline.find_step<pipeline::simple_label_alg>(); alg.has_value())
					comparisons = alg.value().second->comparison_count();
				uint32_t weight = 0;
				// save state
				try
				{
					state label_state(label_buffer, camera);
					weight = label_state.weight.value_or(0);
					label_state.name = name;
					label_state.description = "generated by performance benchmark @ " + timestamp();
					label_state.resolution = {params_.screen_width, params_.screen_height};
					if (write_states)
						std::ofstream (std::string(states_dir) + name + ".st") << label_state.to_json();
				}
				catch (const std::exception& e)
				{
					std::cerr << "failed to save benchmark state: " << e.what() << std::endl;
				}
				// save graph
				if (write_graph)
				{
					if (auto builder = pipeline.find_step<pipeline::utils::simple_label_alg_graph_builder>(); builder.has_value())
					{
						builder->second->camera = camera;
						builder->second->output_path = std::string(graphs_dir) + name + ".cg";
						builder->first->active = true;
						pipeline.reset(label_buffer);
						pipeline.process();
						builder->first->active = false;
					}
					else if (auto builder = pipeline.find_step<pipeline::utils::adaptive_margin_label_alg_graph_builder>(); builder.has_value())
					{
						builder->second->camera = camera;
						builder->second->output_path = std::string(graphs_dir) + name + ".cg";
						builder->first->active = true;
						pipeline.reset(label_buffer);
						pipeline.process();
						builder->first->active = false;
					}
					else {
						std::cerr << "no graph builder found for pipeline " << overlap_processor_name << std::endl;
					}
				}

				std::snprintf(log_buffer, sizeof(log_buffer), "%zu,%s,%zu,%zu,%zu,%d,%zu,%zu",
					view_index, overlap_processor_name.c_str(), comparisons, n, label_count, weight, avg_time_us, avg_alg_time_us);
				std::lock_guard lock(benchmark_log_mutex_);
				benchmark_log_.push_back(log_buffer);
			}
		}
		if (write_log)
		{
			std::lock_guard lock(benchmark_log_mutex_);
			std::ofstream file(perf_file);
			file << "perspective,algorithm,comparisons,n,result-size,weight-sum,time-total,time-alg\n";
			for (const auto& log : benchmark_log_)
				file << log << "\n";
		}
		running_ = false;
	}).detach();
}

void benchmark_window::start_flicker_benchmark()
{
	if (running_)
		return;
	running_ = true;
	cancel_ = false;
	benchmark_progress_ = 0;
	benchmark_size_ = movements_.size() * pipelines_.size() * overlap_processors_.size();
	benchmark_log_.clear();
	std::thread([&]
	{
		char log_buffer[256];
		auto label_buffer = peaks_.get_buffer();
		for (size_t movement_index = 0; movement_index < movements_.size(); movement_index++)
		{
			for (auto& [overlap_name, overlap_processor] : overlap_processors_)
			{
				for (auto& [pipeline_name, pipeline] : pipelines_)
				{
					auto& movement = movements_[movement_index];
					const std::string name = overlap_name + "_" + pipeline_name;
					dodo::perspective_camera camera;
					std::set<uint32_t> last_labels, current_labels, changed_labels;
					std::unordered_multimap<uint32_t, int> label_events; // label_id -> frame

					for (auto& l : label_buffer.all)
						l.had_label = false;

					int frame_counter = 0;
					uint32_t flicker_count = 0;
					uint32_t change_count = 0;
					movement.start(true);
					while (movement.running())
					{
						if (cancel_)
						{
							running_ = false;
							return;
						}
						// run pipeline
						movement.update_camera(camera);
						configure_pipeline(pipeline, overlap_processor);
						pipeline.data() = generate_pipeline_data(camera);
						pipeline.reset(label_buffer);
						pipeline.process();

						// determine changed labels
						current_labels.clear();
						for (const auto& l : label_buffer.partition)
						{
							if (l.has_label)
								current_labels.insert(l.id);
						}
						if (frame_counter == 0) [[unlikely]]
						{
							// first frame
							last_labels = current_labels;
						}
						else
						{
							changed_labels.clear();
							std::set_symmetric_difference(
								last_labels.begin(), last_labels.end(),
								current_labels.begin(), current_labels.end(),
								std::inserter(changed_labels, changed_labels.begin())
							);
							std::swap(last_labels, current_labels);
							change_count += changed_labels.size();
						}

						// remove old events (older than 90 frames)
						std::erase_if(label_events, [&](const auto& e) { return frame_counter - e.second > 90; });
						// enter new events
						for (const auto& l : changed_labels)
							label_events.emplace(l, frame_counter);
						for (auto key : changed_labels)
							flicker_count += label_events.count(key) > 2 ? 1 : 0;
						++frame_counter;
					}
					const float flicker_rate = float(flicker_count) / frame_counter;
					const float change_rate = float(change_count) / frame_counter;
					const float ratio = flicker_rate / change_rate;
					std::snprintf(log_buffer, sizeof(log_buffer), "%zu,%s,%s,%d,%f,%f,%f",
						movement_index, overlap_name.c_str(), pipeline_name.c_str(), frame_counter, change_rate, flicker_rate, ratio);
					std::lock_guard lock(benchmark_log_mutex_);
					benchmark_log_.push_back(log_buffer);
					++benchmark_progress_;
				}
			}
		}
		std::lock_guard lock(benchmark_log_mutex_);
		std::ofstream file(flicker_file);
		file << "movement,algorithm,temporal-config,frames,avg-change,avg-flicker,ratio\n";
		for (const auto& log : benchmark_log_)
			file << log << "\n";
		running_ = false;
	}).detach();
}

void benchmark_window::create_weight_benchmark()
{
	if (running_)
		return;
	running_ = true;
	cancel_ = false;
	benchmark_progress_ = 0;
	benchmark_size_ = 0;
	benchmark_log_.clear();

	// read algorithm weights from state files (.st)
	// then determine optimal weight by reading conflict graph files (.cg) and their respective solutions (.cg.sl)
	// compare the two values, and write results to weight_file

	std::thread ([&]{
		char log_buffer[256];

		for (const auto& entry : std::filesystem::directory_iterator(states_dir))
		{
			if (entry.is_regular_file() && entry.path().extension() == ".st")
				++benchmark_size_;
		}

		for (const auto& entry : std::filesystem::directory_iterator(states_dir))
		{
			if (!entry.is_regular_file() || entry.path().extension() != ".st")
				continue;
			if (cancel_)
			{
				running_ = false;
				return;
			}
			const std::string filename = entry.path().stem().string();
			const uint32_t perspective = std::stoi(filename.substr(0, filename.find('_')));
			const std::string algorithm = filename.substr(filename.find('_') + 1);
			try
			{
				state label_state = state::parse(entry.path().string().c_str());
				const uint32_t algorithmic_weight = *label_state.weight;

				const std::string graph_path = std::string(graphs_dir) + filename + ".cg";
				const std::string solution_path = std::string(graphs_dir) + filename + ".cg.sl";
				auto graph = conflict_graph::parse(graph_path.c_str());
				graph.add_solution(sat_solution::parse(solution_path.c_str()));
				const uint32_t opt_weight = graph.meta()["sol-weight"].get<uint32_t>();
				const float quality = float(algorithmic_weight) / opt_weight;

				std::snprintf(log_buffer, sizeof(log_buffer), "%u,%s,%u,%u,%f",
					perspective, algorithm.c_str(), algorithmic_weight, opt_weight, quality);
				std::lock_guard lock(benchmark_log_mutex_);
				benchmark_log_.push_back(log_buffer);
			}
			catch (const std::exception& e)
			{
				std::cerr << "[create_weight_benchmark] error: " << e.what() << std::endl;
			}
			++benchmark_progress_;
		}

		std::lock_guard lock(benchmark_log_mutex_);
		std::ofstream out(weight_file);
		out << "perspective,algorithm,alg-weight,sat-weight,quality\n";
		for (const auto& log : benchmark_log_)
			out << log << "\n";
		running_ = false;
	}).detach();
}

void benchmark_window::configure_pipeline(label_pipeline& pipeline, pipeline::adaptive_margin_label_alg& overlap_processor)
{
	if (const auto alg = pipeline.find_step<pipeline::adaptive_margin_label_alg>(); alg.has_value())
	{
		alg.value().second->scale_func = overlap_processor.scale_func;
		alg.value().second->generate_scale_map();
	}
	if (const auto builder = pipeline.find_step<pipeline::utils::adaptive_margin_label_alg_graph_builder>(); builder.has_value())
	{
		builder.value().second->scale_func = overlap_processor.scale_func;
		builder.value().second->generate_scale_map();
	}
}

void benchmark_window::load_editor_configuration(int index)
{
	if (index < 0 || static_cast<size_t>(index) >= overlap_processors_.size())
		return;

	gui_.alg_index = index;
	configure_pipeline(editor_pipeline_, overlap_processors_[index].second);
}

void benchmark_window::draw_window_contents()
{
	if (running_)
	{
		const size_t current = benchmark_progress_.load();
		const size_t total = benchmark_size_.load();
		ImGui::Text("running benchmark... %zu/%zu", current, total);
		ImGui::SameLine();
		if (ImGui::SmallButton("cancel"))
			cancel_ = true;
		ImGui::ProgressBar(current / float(total));
		std::lock_guard lock(benchmark_log_mutex_);
		for (const auto& log : benchmark_log_)
			ImGui::Text("%s", log.c_str());
		return;
	}
	ImGui::Text("label buffer size: %zu", peaks_.get_buffer().all.size());

	ImGui::SeparatorText("Generation");
	ImGui::InputInt("##view-gen-count", &gui_.gen_count);
	if (ImGui::Button("generate views"))
	{
		views_.clear();
		for (int i = 0; i < gui_.gen_count; i++)
			views_.push_back(generate_camera());
		save_views();
	}
	ImGui::SameLine();
	if (ImGui::Button("generate movements"))
	{
		movements_.clear();
		auto target = generate_camera().position();
		target.y = 0;
		for (int i = 0; i < gui_.gen_count; i++)
			movements_.emplace_back(generate_camera().position(), generate_camera().position(), target, params_.camera_speed);
		save_movements();
	}
	ImGui::Separator();

	ImGui::Text("%zu views loaded", views_.size());
	ImGui::SameLine();
	if (ImGui::Button("load from file##views"))
		load_views();
	ImGui::SameLine();
	if (ImGui::Button("truncate##views") && gui_.gen_count < views_.size())
		views_.erase(views_.begin() + gui_.gen_count, views_.end());
	ImGui::Text("%zu movements loaded", movements_.size());
	ImGui::SameLine();
	if (ImGui::Button("load from file##movements"))
		load_movements();
	ImGui::SameLine();
	if (ImGui::Button("truncate##movements") && gui_.gen_count < movements_.size())
		movements_.erase(movements_.begin() + gui_.gen_count, movements_.end());

	ImGui::SeparatorText("Preview");
	bool update_preview = false;
	#ifdef MLPF_EXPERIMENTAL
	update_preview |= ImGui::Checkbox("update labels", &gui_.preview_update_labels);
	ImGui::SameLine();
	ImGui::Checkbox("sync pipeline", &gui_.sync_editor_pipeline);

	const std::string& current_alg_name = overlap_processors_[std::clamp(gui_.alg_index, 0, int(overlap_processors_.size() - 1))].first;
	if (ImGui::SliderInt("configuration", &gui_.alg_index, 0, overlap_processors_.size() - 1, current_alg_name.c_str()))
	{
		update_preview = true;
		if (gui_.sync_editor_pipeline)
			load_editor_configuration(gui_.alg_index);
	}
	#endif
	if (ImGui::DragInt("view", &gui_.view_preview_index, .2f, 0, views_.size() - 1))
	{
		update_preview = true;
		if (gui_.view_preview_index >= 0 && gui_.view_preview_index < views_.size())
			*editor_camera_ = views_[gui_.view_preview_index];
	}
	update_preview &= gui_.preview_update_labels;
	if (update_preview && gui_.view_preview_index >= 0 && gui_.view_preview_index < views_.size() && gui_.alg_index >= 0 && gui_.alg_index < pipelines_.size())
	{
		auto& view = views_[gui_.view_preview_index];
		auto& pipeline = pipelines_[gui_.alg_index].second;
		pipeline.data() = generate_pipeline_data(view);
		pipeline.reset(peaks_.get_buffer());
		pipeline.process();
		peaks_.update_buffer();
	}


	if (ImGui::DragInt("movement", &gui_.movement_preview_index, .2f, 0, movements_.size() - 1))
		movement_preview_.stop();
	if (!movement_preview_.running())
	{
		if (ImGui::Button("start movement"))
		{
			if (gui_.movement_preview_index >= 0 && gui_.movement_preview_index < movements_.size())
			{
				movement_preview_ = movements_[gui_.movement_preview_index];
				movement_preview_.start(true);
			}
		}
	}
	else if (ImGui::Button("stop movement"))
		movement_preview_.stop();

	ImGui::SeparatorText("Performance");
	ImGui::InputInt("samples", &gui_.performance_samples);
	ImGui::Text("total samples: %zu", gui_.performance_samples * views_.size() * pipelines_.size());
	ImGui::Checkbox("write log", &gui_.write_log);
	ImGui::SameLine();
	ImGui::Checkbox("write states", &gui_.write_states);
	ImGui::SameLine();
	ImGui::Checkbox("write graph", &gui_.write_graph);
	if (ImGui::Button("start benchmark"))
		start_performance_benchmark(gui_.write_log, gui_.write_states, gui_.write_graph);
	if (ImGui::Button("start flicker benchmark"))
		start_flicker_benchmark();

	ImGui::SeparatorText("Output Processing");
	if (ImGui::Button("evaluate weights"))
	{
		create_weight_benchmark();
	}

}

benchmark_window::benchmark_window(peak_points& peaks, label_pipeline& editor_pipeline, std::shared_ptr<dodo::perspective_camera> camera)
	: gui::gui_window("Benchmarking"), peaks_(peaks), editor_camera_(camera), editor_pipeline_(editor_pipeline), movement_preview_(glm::vec3{0, 0, 0}, glm::vec3{0, 0, 0}, 0)
{
	load_views();
	load_movements();

	cull_only_pipeline_ = label_pipeline::create_preprocess_pipeline();
	static_pipeline_ = []{
		auto p = label_pipeline::create_preprocess_pipeline();
		p.add_step(std::make_unique<pipeline::utils::adaptive_margin_label_alg_graph_builder>())->active = false;
		p.add_step(std::make_unique<pipeline::adaptive_margin_label_alg>())->post_reduce = true;
		return p;
	}();
	pipelines_.emplace_back("t_0", []{
		auto p = label_pipeline::create_preprocess_pipeline();
		p.add_step(std::make_unique<pipeline::adaptive_margin_label_alg>())->post_reduce = true;
		return p;
	}());
	pipelines_.emplace_back("t_1", []{
		auto p = label_pipeline::create_preprocess_pipeline();
		p.find_step<pipeline::weight_calculator>().value().second->persistence = 1.25f;
		p.add_step(std::make_unique<pipeline::adaptive_margin_label_alg>())->post_reduce = true;
		return p;
	}());
	pipelines_.emplace_back("t_2", []{
		auto p = label_pipeline::create_preprocess_pipeline();
		p.find_step<pipeline::weight_calculator>().value().second->persistence = 1.5f;
		p.add_step(std::make_unique<pipeline::adaptive_margin_label_alg>())->post_reduce = true;
		return p;
	}());
	pipelines_.emplace_back("t_3", []{
		auto p = label_pipeline::create_preprocess_pipeline();
		p.add_step(std::make_unique<pipeline::grace_preprocessor>());
		p.add_step(std::make_unique<pipeline::adaptive_margin_label_alg>());
		p.add_step(std::make_unique<pipeline::grace>(16, 300, 1))->post_reduce = true;
		return p;
	}());
	pipelines_.emplace_back("t_4", []{
		auto p = label_pipeline::create_preprocess_pipeline();
		p.add_step(std::make_unique<pipeline::grace_preprocessor>());
		p.add_step(std::make_unique<pipeline::adaptive_margin_label_alg>());
		p.add_step(std::make_unique<pipeline::grace>(16, 600, 1))->post_reduce = true;
		return p;
	}());
	pipelines_.emplace_back("t_5", []{
		auto p = label_pipeline::create_preprocess_pipeline();
		p.find_step<pipeline::weight_calculator>().value().second->persistence = 1.25f;
		p.add_step(std::make_unique<pipeline::grace_preprocessor>());
		p.add_step(std::make_unique<pipeline::adaptive_margin_label_alg>());
		p.add_step(std::make_unique<pipeline::grace>(16, 300, 1))->post_reduce = true;
		return p;
	}());
	pipelines_.emplace_back("t_6", []{
		auto p = label_pipeline::create_preprocess_pipeline();
		p.find_step<pipeline::weight_calculator>().value().second->persistence = 1.5f;
		p.add_step(std::make_unique<pipeline::grace_preprocessor>());
		p.add_step(std::make_unique<pipeline::adaptive_margin_label_alg>());
		p.add_step(std::make_unique<pipeline::grace>(16, 600, 1))->post_reduce = true;
		return p;
	}());

	overlap_processors_.emplace_back("s_0",[]{
		adma_function scale_func;
		scale_func.preset = adma_function::constant;
		scale_func.scale = 4;
		scale_func.shift = 0;
		return pipeline::adaptive_margin_label_alg(scale_func);
	}());
	overlap_processors_.emplace_back("s_1", []{
		adma_function scale_func;
		scale_func.preset = adma_function::log10;
		scale_func.begin = 0;
		scale_func.range = 45;
		scale_func.scale = 3;
		scale_func.shift = 0;
		return pipeline::adaptive_margin_label_alg(scale_func);
	}());
	overlap_processors_.emplace_back("s_2", []{
		adma_function scale_func;
		scale_func.preset = adma_function::pow2;
		scale_func.begin = 0;
		scale_func.range = 100;
		scale_func.scale = 2;
		scale_func.shift = 2.4;
		return pipeline::adaptive_margin_label_alg(scale_func);
	}());
	overlap_processors_.emplace_back("s_3", []{
		adma_function scale_func;
		scale_func.preset = adma_function::saddle;
		scale_func.begin = 0;
		scale_func.range = 70;
		scale_func.scale = 3.5;
		scale_func.shift = 0;
		return pipeline::adaptive_margin_label_alg(scale_func);
	}());
	overlap_processors_.emplace_back("s_4", []{
		adma_function scale_func;
		scale_func.preset = adma_function::smooth_saddle;
		scale_func.begin = 0;
		scale_func.range = 40;
		scale_func.scale = 2.5;
		scale_func.shift = 0;
		return pipeline::adaptive_margin_label_alg(scale_func);
	}());
	overlap_processors_.emplace_back("s_5", []{
		adma_function scale_func;
		scale_func.preset = adma_function::linear;
		scale_func.begin = 0;
		scale_func.range = 50;
		scale_func.scale = 5;
		scale_func.shift = 0;
		return pipeline::adaptive_margin_label_alg(scale_func);
	}());
	overlap_processors_.emplace_back("s_6", []{
		adma_function scale_func;
		scale_func.preset = adma_function::pow2;
		scale_func.begin = 0;
		scale_func.range = 40;
		scale_func.scale = 2;
		scale_func.shift = 0.3;
		return pipeline::adaptive_margin_label_alg(scale_func);
	}());
}

void benchmark_window::draw()
{
	if (movement_preview_.running())
	{
		movement_preview_.update_camera(*editor_camera_);
		if (gui_.preview_update_labels && gui_.alg_index >= 0 && gui_.alg_index < pipelines_.size())
		{
			auto& pipeline = pipelines_[gui_.alg_index].second;
			pipeline.data() = generate_pipeline_data(*editor_camera_);
			pipeline.reset(peaks_.get_buffer());
			pipeline.process();
			peaks_.update_buffer();
		}
	}
	gui::gui_window::draw();
}

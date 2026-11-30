#pragma once

#include <chrono>
#include <memory>

#include "Application.h"
#include "Camera.h"
#include "Framebuffer.h"
#include "Material.h"
#include "Model.h"
#include "Renderer.h"
#include "Shader.h"
#include "Light.h"

#include "Text.h"
#include "Texture.h"
#include "benchmark.h"
#include "glm/fwd.hpp"
#include "gui.h"
#include "image-export.h"
#include "imgui.h"

#include "label-placement.h"
#include "label-state.h"
#include "map-selector.h"
#include "gui-windows.h"
#include "pipeline.h"
#include "prom-assigner.h"
#include "peak.h"
#include "isolation.h"
#include "prominence.h"
#include "camera-controller.h"
#include "renderer-utils.h"

class app : public dodo::application, gui::clients::debug, gui::clients::settings
{
	// rendering
	dodo::materials::standard default_material;
	dodo::materials::standard map_material;
	std::shared_ptr<dodo::texture> checker_texture_;
	std::shared_ptr<dodo::texture> base_map_texture_;
	std::shared_ptr<dodo::texture> peak_marker_texture_;
	std::shared_ptr<dodo::texture> prominence_marker_texture_;
	std::shared_ptr<dodo::texture> isolation_marker_texture_;
	dodo::renderer* renderer_;
	dodo::framebuffer::framebuffer<dodo::texture>* label_framebuffer;
	dodo::model* model_;
	dodo::model* base_map_model_;
	frustum_model* camera_model_;
	dodo::model* marker_;
	dodo::text_block* help_text_;
	dodo::text_block* log_text_;
	dodo::shader::shader_program* map_shader_;
	dodo::shader::shader_program* basic_shader_;
	dodo::shader::shader_program* markers_shader_;
	dodo::shader::shader_program* leader_shader_;
	dodo::shader::shader_program* label_shader_;
	dodo::shader::shader_program* ids_shader_;
	dodo::shader::shader_program* peak_ids_shader_;
	dodo::shader::shader_program* texture_shader_;
	dodo::shader::shader_program* prominence_shader_;
	dodo::shader::shader_program* isolation_shader_;
	std::shared_ptr<dodo::perspective_camera> camera_;
	std::shared_ptr<dodo::directional_light> light_;

	// data
	map* map_;
	std::shared_ptr<peak_dataset> pois_;
	label_pipeline pipeline_ = label_pipeline::create_preprocess_pipeline();
	peak_points* peak_points_;
	prominence_points* prominence_points_;
	isolation_points* isolation_points_;

	// windows
	map_selector_window* map_selector_;
	debug_window debug_window_;
	settings_window settings_window_;
	selection_viewer selection_viewer_;
	prom_assigner* prom_assigner_;
	label_placer* label_placer_;
	camera_controller* camera_controller_;
	label_state_manager* label_state_manager_;
	benchmark_window* benchmark_window_;
	image_export_window* image_export_window_;

	struct
	{
		std::chrono::steady_clock::time_point last_frame;
		float frame_time = 0.f; // in seconds
		uint64_t last_sorting = 0; // in microseconds
		uint64_t last_sorting_buffer_update = 0; // in microseconds
		float mouse_x = 0.f, mouse_y = 0.f;
		bool mouse_left_pressed = false, mouse_right_pressed = false;
		bool is_ghost = false;
		dodo::perspective_camera non_ghost_camera;
	} temporal_;

	struct
	{
		int height, width;
		int last_width, last_height;
		int last_x, last_y;
	} window_info_;

	struct
	{
		ImGuiIO *io = nullptr;
	} imgui_;

	struct
	{
		bool render_gui = false;
		bool show_log = false;
		bool default_texture = false;
		bool terrain_clip = true;
		bool keep_on_gound = false;
		bool hide_base_map = false;
		bool hide_map = false;
		bool show_peaks = true;
		uint8_t label_setting = 1;
		uint8_t marker_setting = 1;
		uint8_t leader_setting = 1;
		bool show_prom_points = false;
		bool show_iso_points = false;
		glm::vec4 clear_color{.5f, .7f, 1.f, 1.f};
		float camera_speed = 25;
	} options_;

	void poll_keys();

	void setup() override;
	void imgui_setup();
	void scene_init() override;
	void scene_destroy() override;

	bool compile_shaders();
	bool reload_textures();

	void update() override;
	void imgui_render();
	void draw_debug_gui() override;
	void draw_settings_gui() override;

	// callbacks
	void on_key(GLFWwindow *window, int key, int scan_code, int action, int mods) override;
	void on_cursor_pos(GLFWwindow *window, double x_pos, double y_pos) override;
	void on_framebuffer_size_change(GLFWwindow *window, int width, int height) override;

	void set_callbacks() override;
};

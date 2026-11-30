#include "app.h"

#include <GLFW/glfw3.h>
#include <iostream>
#include <memory>
#include "Application.h"
#include "Camera.h"
#include "Framebuffer.h"
#include "Light.h"
#include "Material.h"
#include "Mesh.h"
#include "Model.h"
#include "Renderer.h"
#include "Text.h"
#include "Texture.h"
#include "benchmark.h"
#include "glm/fwd.hpp"
#include "backends/imgui_impl_opengl3.h"
#include "backends/imgui_impl_glfw.h"

#include "geo.h"
#include "imgui.h"
#include "implot.h"
#include "label-placement.h"
#include "log.h"
#include "map.h"
#include "message-bus.h"
#include "pipeline-steps.h"
#include "pipeline.h"
#include "prom-assigner.h"
#include "renderer-utils.h"


void app::setup()
{
	constexpr auto width = 1000;
	constexpr auto height = 800;
	constexpr auto refresh_rate = 60;
	constexpr auto fullscreen = false;
	constexpr auto title = "Mountain Label Placement Framework";

	//  init glfw
	if (!glfwInit())
	{
		error_ = true;
		return;
	}

	// set opengl version
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
	glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, GL_TRUE);
	glfwWindowHint(GLFW_REFRESH_RATE, 0);
	glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);
	glfwWindowHint(GLFW_SAMPLES, 4); // enable anti-aliasing

	// create window
	window_ = glfwCreateWindow(width, height, title, nullptr, nullptr);
	if (!window_)
	{
		error_ = true;
		return;
	}
	glfwMakeContextCurrent(window_);

	// init glad
	if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
	{
		MLPF_OUT << "Failed to initialize OpenGL context" << std::endl;
		error_ = true;
		return;
	}
	log_text_ = new dodo::text_block(20, 80, true, true);
	MLPF_OUT.set_second(log_text_->input());
	MLPF_OUT << "OpenGL " << GLVersion.major << "." << GLVersion.minor << " initialized" << std::endl;

	// set opengl debug callback and enable debug output
	if (glDebugMessageCallback != nullptr)
	{
		glDebugMessageCallback(debug_callback, nullptr);
		glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
	}

	glViewport(0, 0, width, height);
}

bool app::compile_shaders()
{
	bool error = false;
#define MLPF_RECOMPILE_SHADER(shader) \
	if (!(shader)->recompile()) \
	{ \
		error = true; \
		std::cerr << "failed to recompile " << (#shader) << ": " << (shader)->error_msg() << std::endl; \
	}
	MLPF_RECOMPILE_SHADER(basic_shader_);
	MLPF_RECOMPILE_SHADER(map_shader_);
	MLPF_RECOMPILE_SHADER(label_shader_);
	MLPF_RECOMPILE_SHADER(markers_shader_);
	MLPF_RECOMPILE_SHADER(leader_shader_);
	MLPF_RECOMPILE_SHADER(ids_shader_);
	MLPF_RECOMPILE_SHADER(peak_ids_shader_);
	MLPF_RECOMPILE_SHADER(texture_shader_);
	MLPF_RECOMPILE_SHADER(prominence_shader_);
	MLPF_RECOMPILE_SHADER(isolation_shader_);
#undef MLPF_RECOMPILE_SHADER
	return !error;
}

bool app::reload_textures()
{
	bool error = false;
	*checker_texture_ = dodo::texture::from_image_file("data/assets/checker.png", true);
	*base_map_texture_ = dodo::texture::from_image_file("data/assets/aut-base.png", true);
	*peak_marker_texture_ = dodo::texture::from_image_file("data/assets/peak.png", true);
	*prominence_marker_texture_ = dodo::texture::from_image_file("data/assets/prom.png", true);
	*isolation_marker_texture_ = dodo::texture::from_image_file("data/assets/iso.png", true);
	return !error;
}

void app::scene_init()
{
	imgui_setup();
	glfwGetWindowSize(window_, &window_info_.width, &window_info_.height);

	// === renderer stuff === //
	// textures
	checker_texture_ = std::make_shared<dodo::texture>();
	base_map_texture_ = std::make_shared<dodo::texture>();
	peak_marker_texture_ = std::make_shared<dodo::texture>();
	prominence_marker_texture_ = std::make_shared<dodo::texture>();
	isolation_marker_texture_ = std::make_shared<dodo::texture>();
	reload_textures();
	// materials
	default_material = dodo::materials::standard{glm::vec3{1, 1, 0}, .2, .5, .5, 32};
	map_material = dodo::materials::standard{glm::vec3(.8), .2, .5, .5, 32, checker_texture_};
	// models
	model_ = new dodo::model(new dodo::standard_mesh(dodo::standard_mesh::generate_sphere(.5, 40, 20)), {0, 0, 0}, default_material);
	base_map_model_ = new dodo::model(
		new dodo::standard_mesh(generate_map_base_mesh(46, 50, 9, 18)), glm::vec3(0),
		dodo::materials::standard{glm::vec3(.8), .5, .5, 0, 1, base_map_texture_},
		glm::vec3(0), {geo::degree_distance, 1, -geo::degree_distance});
	camera_model_ = new frustum_model();
	marker_ = new dodo::model(new dodo::standard_mesh(dodo::standard_mesh::generate_sphere(.05, 4, 2)), {0, 0, 0}, default_material);
	// shaders
	#define MLPF_SHADER "src/shaders/"
	basic_shader_ = new dodo::shader::shader_program(MLPF_SHADER "basic.vert", MLPF_SHADER "basic.frag", false);
	map_shader_ = new dodo::shader::shader_program(MLPF_SHADER "map.vert", MLPF_SHADER "map.frag", false);
	markers_shader_ = new dodo::shader::shader_program(MLPF_SHADER "markers.vert", MLPF_SHADER "markers.frag", false);
	leader_shader_ = new dodo::shader::shader_program(MLPF_SHADER "leaders.vert", MLPF_SHADER "leaders.geom", MLPF_SHADER "leaders.frag", false);
	label_shader_ = new dodo::shader::shader_program(MLPF_SHADER "labels.vert", MLPF_SHADER "labels.geom", MLPF_SHADER "labels.frag", false);
	ids_shader_ = new dodo::shader::shader_program(MLPF_SHADER "ids.vert", MLPF_SHADER "ids.frag", false);
	peak_ids_shader_ = new dodo::shader::shader_program(MLPF_SHADER "peak-ids.vert", MLPF_SHADER "peak-ids.frag", false);
	texture_shader_ = new dodo::shader::shader_program(MLPF_SHADER "texture.vert", MLPF_SHADER "texture.frag", false);
	prominence_shader_ = new dodo::shader::shader_program(MLPF_SHADER "prom.vert", MLPF_SHADER "prom.frag", false);
	isolation_shader_ = new dodo::shader::shader_program(MLPF_SHADER "iso.vert", MLPF_SHADER "iso.frag", false);
	#undef MLPF_SHADER
	if (!compile_shaders())
	{
		error_ = true;
		return;
	}
	// camera
	camera_ = std::make_shared<dodo::perspective_camera>(glm::vec3{0}, glm::vec3{0, 1, 0}, 60, .1, 1500.f);
	camera_->set_yaw(1.5); camera_->set_pitch(-0.2);
	camera_->translate({16.2 * geo::degree_distance, 20, 47.6 * -geo::degree_distance});
	camera_model_->update(*camera_);
	// light
	light_ = std::make_shared<dodo::directional_light>(glm::vec3{0,-1,0});
	// renderer
	renderer_ = new dodo::renderer();
	renderer_->set_camera(camera_);
	renderer_->add_directional_light(light_);
	renderer_->set_clear_color(options_.clear_color);
	renderer_->set_flags(dodo::renderer::render_flags::depth_test | dodo::renderer::render_flags::backface_culling);
	glLineWidth(2);
	label_framebuffer = new dodo::framebuffer::framebuffer<dodo::texture>(window_info_.width, window_info_.height);

	// map
	map_ = new map(map_material, glm::vec3(geo::degree_distance));
	// poi markers
	pois_ = std::make_shared<peak_dataset>();
	peak_points_ = new peak_points(pois_, glm::vec3(geo::degree_distance), markers_shader_, label_shader_, leader_shader_, peak_ids_shader_);
	prominence_points_ = new prominence_points(std::make_shared<std::vector<prominence_point>>(), glm::vec3(geo::degree_distance), prominence_shader_, ids_shader_);
	isolation_points_ = new isolation_points(std::make_shared<std::vector<isolation_point>>(), glm::vec3(geo::degree_distance), isolation_shader_, ids_shader_);
	pois_->load_from_file("data/pois/alps.jsonl");
	prominence_points_->load_points("data/pois/20-prom", true);
	isolation_points_->load_points("data/pois/200-iso-aut", true);

	// windows
	map_selector_ = new map_selector_window(*map_, {peak_points_, prominence_points_, isolation_points_}, checker_texture_);
	map_selector_->select("N47E015", false);
	message_bus::send<"map", "load-everything">();
	prom_assigner_ = new prom_assigner(*pois_, *isolation_points_, *prominence_points_);
	label_placer_ = new label_placer(*peak_points_, pipeline_, *map_, *camera_, window_);
	camera_controller_ = new camera_controller(camera_, camera_->position(), {1550, 13, -5270}, 5.f);
	label_state_manager_ = new label_state_manager(*peak_points_, pipeline_, camera_);
	benchmark_window_ = new benchmark_window(*peak_points_, pipeline_, camera_);
	benchmark_window_->load_editor_configuration(1);
	image_export_window_ = new image_export_window(
		*renderer_, *peak_points_, peak_marker_texture_,
		{{base_map_model_, map_shader_}},
		camera_, window_
	);

	help_text_ = new dodo::text_block(25,80, false, false);
	help_text_->input() << "MLPF v" << MLPF_VERSION << "\n\n" <<
R"(General:
- <H> toggles the GUI
- <F11> toggles fullscreen
- <Esc> exits MLPF
- <M> loads terrain at the current position
- <Shift + M> toggles the 3D terrain tile
- <[Shift +] F12> saves a screenshot
Controlls:
- <W><A><S><D> moves the camera.
- <R> goes up, <F> goes down
- hold <Shift> to go fast, <Ctl> to go slow
- hold left mouse to pan the camera
- <G> detaches from the labeling camera
- <P> starts/stops camera animation
Labeling Pipeline:
- <E> pauses or resumes pipeline execution
- <0-6> loads scale functions s0-s6
)";

	MLPF_OUT << "scene initialization complete" << std::endl;

	pipeline_.find_step<pipeline::frustum_culler>()->second->tolerance = 50;
	auto p = pipeline_.add_step(std::make_unique<pipeline::grace_preprocessor>());
	p = pipeline_.add_step(std::make_unique<pipeline::lerp_adaptive_margin_label_alg>());
	p->post_reduce = true;
	p = pipeline_.add_step(std::make_unique<pipeline::grace>());
	p->post_reduce = true; p->active = false;
	p = pipeline_.add_step(std::make_unique<pipeline::label_shifter>());
	p->active = false;
	temporal_config::preset_config(5).apply_to_pipeline(pipeline_, true);

	message_bus::send<"animation", "pause-play">();
}

void app::scene_destroy()
{
	ImGui_ImplOpenGL3_Shutdown();
	ImGui_ImplGlfw_Shutdown();
	ImPlot::DestroyContext();
	ImGui::DestroyContext();
	MLPF_OUT << "scene destroyed" << std::endl;
}


void app::imgui_setup()
{
	// Setup Dear ImGui context
	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImPlot::CreateContext();

	imgui_.io = &ImGui::GetIO();
	(void)*imgui_.io;
	imgui_.io->ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard; // Enable Keyboard Controls
	imgui_.io->ConfigFlags |= ImGuiConfigFlags_DockingEnable; // Enable Docking
	//imgui_.io->ConfigFlags |= ImGuiConfigFlags_ViewportsEnable; // Enable Multi-Viewport / Platform Windows

	imgui_.io->IniFilename = "data/imgui.ini";

	ImGuiStyle &style = ImGui::GetStyle();
	style.Colors[ImGuiCol_WindowBg] = ImVec4(0, 0, 0, .6f);

	// When viewports are enabled we tweak WindowRounding/WindowBg so platform windows can look identical to regular ones.
	if (imgui_.io->ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
	{
		style.WindowRounding = 0.0f;
		style.Colors[ImGuiCol_WindowBg].w = 1.0f;
	}

	// Setup Platform/Renderer backends
	ImGui_ImplGlfw_InitForOpenGL(this->window_, false);
	ImGui_ImplOpenGL3_Init("#version 150");

	// ImGui::StyleColorsDark();
}

void app::set_callbacks()
{
	dodo::application::set_callbacks();
	ImGui_ImplGlfw_InstallCallbacks(this->window_);
}

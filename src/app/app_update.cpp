#include <chrono>
#include "Framebuffer.h"
#include "Material.h"
#include "Renderer.h"
#include "app.h"

#include "geo.h"
#include "glm/gtc/type_ptr.hpp"
#include "imgui.h"
#include "backends/imgui_impl_opengl3.h"
#include "backends/imgui_impl_glfw.h"
#include "peak.h"

void app::update()
{
	temporal_.frame_time = std::chrono::duration<float>(std::chrono::steady_clock::now() - temporal_.last_frame).count();
	temporal_.last_frame = std::chrono::steady_clock::now();

	poll_keys();

	dodo::framebuffer::get_default().bind();
	renderer_->clear();

	// render models
	if (!options_.hide_base_map)
	{
		renderer_->next_call(dodo::renderer::render_flags::blend);
		renderer_->render_model(*base_map_model_, *map_shader_);
	}
	if (!options_.hide_map)
	{
		renderer_->next_call(dodo::renderer::render_flags::nearest_sampling | dodo::renderer::render_flags::blend);
		renderer_->render_model(map_->model(), *map_shader_);
	}
	model_->set_scaling(glm::vec3(0.1f));
	model_->set_position(camera_controller_->start_position());
	renderer_->render_model(*model_, *basic_shader_);
	model_->set_position(camera_controller_->end_position());
	renderer_->render_model(*model_, *basic_shader_);
	if (temporal_.is_ghost)
	{
		camera_model_->update(temporal_.non_ghost_camera, 1);
		renderer_->next_call(dodo::renderer::render_flags::wireframe, dodo::renderer::render_flags::backface_culling);
		renderer_->render_model(*camera_model_, *basic_shader_, false, GL_LINES);
	}

	if (options_.show_peaks)
	{
		switch (options_.marker_setting)
		{
		case 1:
			peak_points_->render_markers(*renderer_, *peak_marker_texture_);
			break;
		case 2:
			peak_points_->render_all_markers(*renderer_, *peak_marker_texture_);
			break;
		}
		switch (options_.leader_setting)
		{
		case 1:
			peak_points_->render_leaders(*renderer_, window_info_.width, window_info_.height);
			break;
		case 2:
			peak_points_->render_all_leaders(*renderer_, window_info_.width, window_info_.height);
			break;
		}
		switch (options_.label_setting)
		{
		case 1:
			peak_points_->render_labels(*renderer_, window_info_.width, window_info_.height, true, false);
			peak_points_->render_labels(*renderer_, window_info_.width, window_info_.height, false, true);
			break;
		}
	}

	// render prominence markers
	if (options_.show_prom_points)
		prominence_points_->render_markers(*renderer_, *prominence_marker_texture_);
	// render isolation markers
	if (options_.show_iso_points)
		isolation_points_->render_markers(*renderer_, *isolation_marker_texture_);

	dodo::framebuffer::get_default().bind();
	if (!options_.render_gui)
		renderer_->render_text(*help_text_, {.01, .01}, 2, dodo::color::BLACK);

	if (options_.show_log)
		renderer_->render_text(*log_text_, {.4, 0}, 2, dodo::color::BLACK);

	if (temporal_.is_ghost)
		std::swap(temporal_.non_ghost_camera, *camera_);
	imgui_render();
	if (temporal_.is_ghost)
		std::swap(temporal_.non_ghost_camera, *camera_);
}


void app::imgui_render()
{
	ImGui_ImplOpenGL3_NewFrame();
	ImGui_ImplGlfw_NewFrame();
	ImGui::NewFrame();

	ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport(), ImGuiDockNodeFlags_PassthruCentralNode);

	#ifdef MLPF_DEBUG
	static bool show_demo_window = false;
	if (show_demo_window) ImGui::ShowDemoWindow(&show_demo_window);
	static bool show_plot_demo_window = false;
	if (show_plot_demo_window) ImPlot::ShowDemoWindow(&show_plot_demo_window);
	#endif

	if (map_selector_ != nullptr)
		map_selector_->draw();

	// label texture creation
	const bool generate_label_texture = peak_points_->requires_texture_update();
	if (generate_label_texture)
	{
		peak_points_->prepare_texture_drawing();
	}

	// render windows
	prom_assigner_->draw();
	label_placer_->draw();
	camera_controller_->draw();
	label_state_manager_->draw();
	benchmark_window_->draw();
	image_export_window_->draw();

	debug_window_.push(this, "app");
	debug_window_.push(map_, "map");
	debug_window_.push(peak_points_, "poi_points");
	debug_window_.draw();

	settings_window_.push(this, "General");
	settings_window_.push(map_selector_, "Map");
	settings_window_.push(peak_points_, "Peaks");
	settings_window_.draw();

	selection_viewer_.draw();

	// render menu bar
	if (ImGui::BeginMainMenuBar())
	{
		if (ImGui::BeginMenu("Menu"))
		{
			#ifdef MLPF_DEBUG
			show_demo_window |= ImGui::MenuItem("ImGui Demo Window");
			show_plot_demo_window |= ImGui::MenuItem("ImPlot Demo Window");
			#endif
			#define MLPF_MENU_ITEM(guiwindow) \
				if (ImGui::MenuItem(guiwindow->title())){guiwindow->show(); ImGui::SetWindowFocus(guiwindow->title());}
			MLPF_MENU_ITEM(map_selector_);
			MLPF_MENU_ITEM(camera_controller_);
			MLPF_MENU_ITEM(prom_assigner_);
			MLPF_MENU_ITEM(label_placer_);
			MLPF_MENU_ITEM(label_state_manager_);
			MLPF_MENU_ITEM((&debug_window_));
			MLPF_MENU_ITEM((&settings_window_));
			MLPF_MENU_ITEM(benchmark_window_);
			MLPF_MENU_ITEM(image_export_window_);
			#undef MLPF_MENU_ITEM
			ImGui::EndMenu();
		}

		const float buttonWidth = ImGui::CalcTextSize("Hide GUI").x + ImGui::GetStyle().FramePadding.x * 2.0f;
		ImGui::SetCursorPosX((ImGui::GetWindowWidth() - buttonWidth) * 0.5f);
		if (ImGui::Button("Hide GUI"))
			options_.render_gui = false;
		ImGui::EndMainMenuBar();
	}

	ImGui::Render();

	// label texture creation
	if (generate_label_texture)
		peak_points_->render_label_texture();

	// render gui
	if (options_.render_gui)
		ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

void app::draw_debug_gui()
{
	ImGui::Text("Application average %.3f ms/frame (%.1f FPS)", 1000.f / imgui_.io->Framerate, imgui_.io->Framerate);
	ImGui::Text("%d vertices, %d indices (%d triangles)", imgui_.io->MetricsRenderVertices,
				imgui_.io->MetricsRenderIndices, imgui_.io->MetricsRenderIndices / 3);

	ImGui::Text("depth sorting: %zd + %zd us", temporal_.last_sorting, temporal_.last_sorting_buffer_update);

	const auto camera_pos = camera_->position();
	const auto [map_lat, map_lon] = map_->get_origin();
	ImGui::Text("Camera:");
	ImGui::Indent();
	ImGui::Text("world position: {x: %.2f, y: %.2f, z: %.2f}", camera_pos.x, camera_pos.y, camera_pos.z);
	ImGui::Text("real coordinates: {lat: %.4f, lon: %.4f}",
				camera_pos.z / -geo::degree_distance, camera_pos.x / geo::degree_distance);
	ImGui::Text("altitude: %.0f meters", camera_pos.y * 1000.f);
	ImGui::Text("pitch: %.2f, yaw: %.2f", camera_->pitch(), camera_->yaw());
	ImGui::Unindent();

	if (ImGui::TreeNode("Toggles"))
	{
		ImGui::Text("terrain-clip: %s", options_.terrain_clip ? "on" : "off");
		ImGui::Text("grounded: %s", options_.keep_on_gound ? "on" : "off");
		ImGui::Text("wireframe: %s", renderer_->flags() & dodo::renderer::render_flags::wireframe ? "on" : "off");
		ImGui::Text("backface-culling: %s", renderer_->flags() & dodo::renderer::render_flags::backface_culling ? "on" : "off");
		ImGui::TreePop();
	}
}

void app::draw_settings_gui()
{
	ImGui::SliderFloat("speed", &options_.camera_speed, .1f, 50.f, "%.3fkm/s");
	float fov = camera_->fov();
	if (ImGui::SliderFloat("fov", &fov, 40.f, 120.f, "%.0f")) [[unlikely]]
	{
		camera_->set_fov(fov);
	}
	if (ImGui::ColorEdit3("sky", glm::value_ptr(options_.clear_color))) [[unlikely]]
	{
		renderer_->set_clear_color(options_.clear_color);
	}

	if (ImGui::TreeNodeEx("layers", ImGuiTreeNodeFlags_DefaultOpen))
	{
		ImGui::Checkbox("hide base map", &options_.hide_base_map);
		ImGui::Checkbox("hide map", &options_.hide_map);
		ImGui::Checkbox("peaks", &options_.show_peaks);
		ImGui::Indent();
		static const char* peak_settings[] = {"none", "active", "all"};
		ImGui::PushID("labels");
		ImGui::Text("labels: ");
		ImGui::SameLine();
		if (ImGui::Selectable(peak_settings[options_.label_setting]))
			options_.label_setting = (options_.label_setting + 1) % 2;
		ImGui::PopID();
		ImGui::PushID("markers");
		ImGui::Text("markers:");
		ImGui::SameLine();
		if (ImGui::Selectable(peak_settings[options_.marker_setting]))
			options_.marker_setting = (options_.marker_setting + 1) % 3;
		ImGui::PopID();
		ImGui::PushID("leaders");
		ImGui::Text("leaders:");
		ImGui::SameLine();
		if (ImGui::Selectable(peak_settings[options_.leader_setting]))
			options_.leader_setting = (options_.leader_setting + 1) % 3;
		ImGui::PopID();
		ImGui::Unindent();
		ImGui::Checkbox("prom markers", &options_.show_prom_points);
		ImGui::Checkbox("iso markers", &options_.show_iso_points);
		ImGui::TreePop();
	}
}


void app::poll_keys()
{
	static bool right_pressed = false;
	if (glfwGetMouseButton(window_, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS)
	{
		//if (!right_pressed)
		{
			using namespace dodo::framebuffer;
			framebuffer<none, renderbuffer>	terrain_occlusion(window_info_.width, window_info_.height);
			terrain_occlusion.bind();
			renderer_->clear();
			renderer_->render_model(map_->model(), *map_shader_);

			id_selector sel(window_info_.width, window_info_.height);
			terrain_occlusion.blit_to(sel.framebuffer(), GL_DEPTH_BUFFER_BIT);
			const auto poi_selection = sel.process(peak_points_, *renderer_, temporal_.mouse_x, temporal_.mouse_y);
			terrain_occlusion.blit_to(sel.framebuffer(), GL_DEPTH_BUFFER_BIT);
			const auto prom_selection = sel.process(prominence_points_, *renderer_, temporal_.mouse_x, temporal_.mouse_y);
			terrain_occlusion.blit_to(sel.framebuffer(), GL_DEPTH_BUFFER_BIT);
			const auto iso_selection = sel.process(isolation_points_, *renderer_, temporal_.mouse_x, temporal_.mouse_y);
			if (poi_selection->has_result)
			{
				//MLPF_OUT << "selected peak " << peak_points_->get(poi_selection->id).name << std::endl;
				selection_viewer_.set("Peak", new peak(peak_points_->get(poi_selection->id)));
			}
			else
				selection_viewer_.clear("Peak");
			if (prom_selection->has_result)
				selection_viewer_.set("Prominence", new prominence_point(prominence_points_->get(prom_selection->id)));
			else
				selection_viewer_.clear("Prominence");
			if (iso_selection->has_result)
				selection_viewer_.set("Isolation", new isolation_point(isolation_points_->get(iso_selection->id)));
			else
				selection_viewer_.clear("Isolation");

			if (poi_selection->has_result || prom_selection->has_result || iso_selection->has_result)
			{
				selection_viewer_.show();
			}
		}
		right_pressed = true;
	}
	else
	{
		right_pressed = false;
	}

	//options_.render_hud = glfwGetKey(window_, GLFW_KEY_LEFT_ALT) != GLFW_PRESS;
	imgui_.io->SetAppAcceptingEvents(options_.render_gui);
	if (!options_.render_gui)
	{
		ImGui::SetNextFrameWantCaptureKeyboard(false);
		ImGui::SetNextFrameWantCaptureMouse(false);
	}

	const auto old_pos = camera_->position();

	float delta = options_.camera_speed * temporal_.frame_time;
	glm::vec3 move_vec = camera_->view_vector();
	move_vec.y = 0;
	if (glm::length(move_vec) < .01f)
		return;
	if (glfwGetKey(window_, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS)
		delta *= 10;
	else if (glfwGetKey(window_, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS)
		delta /= 10;
	glm::vec3 lateral_vec = glm::normalize(glm::cross(move_vec, {0, 1, 0})) * delta;
	move_vec = normalize(move_vec) * delta;
	if (glfwGetKey(window_, GLFW_KEY_W) == GLFW_PRESS)
		camera_->translate(move_vec);
	if (glfwGetKey(window_, GLFW_KEY_S) == GLFW_PRESS)
		camera_->translate(-move_vec);
	if (glfwGetKey(window_, GLFW_KEY_A) == GLFW_PRESS)
		camera_->translate(-lateral_vec);
	if (glfwGetKey(window_, GLFW_KEY_D) == GLFW_PRESS)
		camera_->translate(lateral_vec);
	if (glfwGetKey(window_, GLFW_KEY_R) == GLFW_PRESS)
		camera_->translate({0, delta, 0});
	if (glfwGetKey(window_, GLFW_KEY_F) == GLFW_PRESS)
		camera_->translate({0, -delta, 0});

	if (options_.keep_on_gound || options_.terrain_clip)
	{
		const auto dem_at_camera = map_->get_height(
			camera_->position().z / -geo::degree_distance,
			camera_->position().x / geo::degree_distance) * .001f;
		if (options_.keep_on_gound || camera_->position().y < dem_at_camera + .1)
			camera_->set_position({camera_->position().x, dem_at_camera + .1, camera_->position().z});
	}

	if (!temporal_.is_ghost && camera_->position() != old_pos)
		message_bus::send<"animation", "stop">();
}

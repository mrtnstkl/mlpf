#include "app.h"

#include <GLFW/glfw3.h>

#include "message-bus.h"
#include "log.h"

void app::on_key(GLFWwindow *window, int key, int scan_code, int action, int mods)
{
	if (imgui_.io->WantCaptureKeyboard || action != GLFW_PRESS)
	{
		return;
	}
	if (key >= GLFW_KEY_0 && key <= GLFW_KEY_6)
	{
		MLPF_OUT << "scale function set: S" << key - GLFW_KEY_0 << std::endl;
		benchmark_window_->load_editor_configuration(key - GLFW_KEY_0);
		return;
	}
	if (key >= GLFW_KEY_KP_0 && key <= GLFW_KEY_KP_6)
	{
		MLPF_OUT << "scale function set: S" << key - GLFW_KEY_0 << std::endl;
		benchmark_window_->load_editor_configuration(key - GLFW_KEY_KP_0);
		return;
	}
	using flags = dodo::renderer::render_flags;
	switch (key)
	{
	case GLFW_KEY_E:
		message_bus::send<"labels", "master-toggle">();
		break;
	case GLFW_KEY_SPACE:
		message_bus::send<"labels", "run-pipeline">();
		break;
	case GLFW_KEY_P:
		message_bus::send<"animation", "pause-play">();
		break;
	case GLFW_KEY_C:
		message_bus::send<"animation", "lock-toggle">();
		break;
	case GLFW_KEY_X:
		message_bus::send<"labels", "clean-labels">();
		break;
	case GLFW_KEY_G:
		if (!temporal_.is_ghost)
			temporal_.non_ghost_camera = *camera_;
		else
			std::swap(*camera_, temporal_.non_ghost_camera);
		temporal_.is_ghost = !temporal_.is_ghost;
		break;
	case GLFW_KEY_V:
		options_.terrain_clip = !options_.terrain_clip;
		options_.keep_on_gound = false;
		MLPF_OUT << "ground-clip: " << (options_.terrain_clip ? "on" : "off") << std::endl;
		break;
	case GLFW_KEY_H:
		options_.render_gui = !options_.render_gui;
		break;
	case GLFW_KEY_L:
		options_.show_log = !options_.show_log;
		break;
	case GLFW_KEY_M:
		if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS)
		{
			options_.hide_map = !options_.hide_map;
			MLPF_OUT << "terrain: " << (options_.hide_map ? "hidden" : "visible") << std::endl;
		}
		else
		{
			bool exists = map_selector_->select(
				camera_->position().z / -geo::degree_distance,
				camera_->position().x / geo::degree_distance,
				false
			);
			if (!exists)
				MLPF_OUT << "no map tile found for current position" << std::endl;
			else
				MLPF_OUT << "loading tile" << std::endl;
			options_.hide_map = false;
		}
		break;
	case GLFW_KEY_ESCAPE:
		MLPF_OUT << "exiting" << std::endl;
		glfwSetWindowShouldClose(window, true);
		break;
	case GLFW_KEY_F2:
		reload_textures();
		MLPF_OUT << "textures reloaded" << std::endl;
		break;
	case GLFW_KEY_F3:
		MLPF_OUT << "reloading shaders..." << std::endl;
		compile_shaders();
		MLPF_OUT << "reloading shaders complete" << std::endl;
		break;
	case GLFW_KEY_F4:
		renderer_->set_flags(~renderer_->flags(), flags::wireframe);
		MLPF_OUT << "wireframe: " << (renderer_->flags() & flags::wireframe ? "on" : "off") << std::endl;
		break;
	case GLFW_KEY_F5:
		renderer_->set_flags(~renderer_->flags(), flags::backface_culling);
		MLPF_OUT << "backface-culling: " << (renderer_->flags() & flags::backface_culling ? "on" : "off") << std::endl;
		break;
	case GLFW_KEY_F11:
		if (glfwGetWindowMonitor(window) == nullptr)
		{
			glfwGetWindowPos(window_, &window_info_.last_x, &window_info_.last_y);
			glfwGetFramebufferSize(window_, &window_info_.last_width, &window_info_.last_height);
			const GLFWvidmode* mode = glfwGetVideoMode(glfwGetPrimaryMonitor());
			glfwSetWindowMonitor(window, glfwGetPrimaryMonitor(), 0, 0, mode->width, mode->height, GLFW_DONT_CARE);
		}
		else
		{
			glfwSetWindowMonitor(window, nullptr, window_info_.last_x, window_info_.last_y, window_info_.last_width, window_info_.last_height, GLFW_DONT_CARE);
		}
		break;
	case GLFW_KEY_F12:
		if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS)
			message_bus::send<"screenshot", "capture">();
		else
			message_bus::send<"screenshot", "quick-capture">();
		break;
	default:;
	}
}

void app::on_cursor_pos(GLFWwindow *window, double x_pos, double y_pos)
{
	y_pos = window_info_.height - y_pos;

	if (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS)
	{
		if (imgui_.io->WantCaptureMouse)
		{
			return;
		}
		if (temporal_.mouse_left_pressed)
		{
			constexpr float rotate_amount = -.005f;
			const auto old_camera_pos = camera_->position();
			camera_->set_yaw(camera_->yaw() + rotate_amount * static_cast<float>(temporal_.mouse_x - x_pos));
			camera_->set_pitch(std::clamp(camera_->pitch() + rotate_amount * static_cast<float>(temporal_.mouse_y - y_pos), -1.5f, 1.5f));
		}
		else
		{
			temporal_.mouse_left_pressed = true;
		}
	}
	else
	{
		temporal_.mouse_left_pressed = false;
	}

	temporal_.mouse_x = x_pos;
	temporal_.mouse_y = y_pos;
}

void app::on_framebuffer_size_change(GLFWwindow *window, int width, int height)
{
	if (width == 0 || height == 0)
		return;
	window_info_.width = width;
	window_info_.height = height;
	glViewport(0, 0, width, height);
	camera_->set_aspect_ratio(width, height);
	delete label_framebuffer;
	label_framebuffer = new dodo::framebuffer::framebuffer<dodo::texture>(width, height);
}

#pragma once

#include <memory>
#include <utility>
#include <vector>
#include "Camera.h"
#include "Framebuffer.h"
#include "GLFW/glfw3.h"
#include "Model.h"
#include "Renderer.h"
#include "Shader.h"
#include "Texture.h"
#include "gui.h"
#include "label-state.h"
#include "message-bus.h"
#include "peak.h"


class image_export_window : public gui::gui_window
{
	std::unique_ptr<dodo::framebuffer::framebuffer<dodo::texture>> framebuffer_;
	dodo::renderer& renderer_;
	peak_points& peaks_;
	std::shared_ptr<dodo::texture> peak_texture_;
	std::vector<std::pair<dodo::model*, dodo::shader::shader_program*>> models_;
	std::shared_ptr<dodo::perspective_camera> camera_;
	GLFWwindow* window_;

	mailbox mailbox_{"screenshot"};

	struct
	{
		char bulk_state_path[256] = "data/benchmark/perf-states";
		std::string bulk_feedback;
	} gui_;


	void capture();
	void capture(const state& s);
	void save(const char* path);

protected:

	void draw_window_contents() override;

public:
	image_export_window(dodo::renderer &renderer, peak_points &peaks, std::shared_ptr<dodo::texture> peak_texture,
						std::vector<std::pair<dodo::model *, dodo::shader::shader_program *>> models,
						std::shared_ptr<dodo::perspective_camera> camera, GLFWwindow* window);

	void draw() override;
};

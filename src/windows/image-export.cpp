#include "image-export.h"
#include <filesystem>
#include <memory>

#include "Camera.h"
#include "Renderer.h"
#include "gui.h"
#include "imgui.h"
#include "log.h"
#include "stb_image_write.h"

void image_export_window::capture()
{
	int w, h;
    glfwGetFramebufferSize(window_, &w, &h);
	framebuffer_ = std::make_unique<dodo::framebuffer::framebuffer<dodo::texture>>(w, h);
	framebuffer_->bind();
	renderer_.clear();
	renderer_.set_camera(camera_);
	for (auto [model, shader] : models_)
	{
		renderer_.next_call(dodo::renderer::render_flags::blend);
		renderer_.render_model(*model, *shader);
	}
	peaks_.render_markers(renderer_, *peak_texture_);
	peaks_.render_leaders(renderer_, w, h);
	peaks_.render_labels(renderer_, w, h);
}

void image_export_window::capture(const state &s)
{
	try
	{
		const int w = s.resolution.value().first;
		const int h = s.resolution.value().second;
		framebuffer_ = std::make_unique<dodo::framebuffer::framebuffer<dodo::texture>>(w, h);
		framebuffer_->bind();
		glViewport(0, 0, w, h);
		renderer_.clear();

		s.apply_to_camera(*camera_, true, true);
		s.apply_to_labels(peaks_);

		renderer_.set_camera(camera_);
		for (auto [model, shader] : models_)
		{
			renderer_.render_model(*model, *shader);
		}
		peaks_.render_markers(renderer_, *peak_texture_);
		peaks_.render_leaders(renderer_, w, h);
		peaks_.render_labels(renderer_, w, h);
	}
	catch (const std::exception &e)
	{
		std::cerr << "error capturing state: " << e.what() << std::endl;
	}
}

void image_export_window::save(const char *path)
{
	if (framebuffer_ == nullptr)
		return;
	const int w = framebuffer_->width();
	const int h = framebuffer_->height();

	glBindTexture(GL_TEXTURE_2D, framebuffer_->color().handle());
	GLubyte* pixels = (GLubyte*)malloc(w * h * 4);
	glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
	glBindTexture(GL_TEXTURE_2D, 0);
	stbi_flip_vertically_on_write(true);
	stbi_write_png(path, w, h, 4, pixels, 4 * w);
	MLPF_OUT << "image saved to " << path << std::endl;
	free(pixels);
}

void image_export_window::draw_window_contents()
{
	ImGui::SeparatorText("Screenshot");
	if (ImGui::Button("export"))
	{
		capture();
		save(("data/screenshots/" + timestamp() + ".png").c_str());
	}

	ImGui::SeparatorText("Bulk Render States");
	ImGui::InputText("path", gui_.bulk_state_path, sizeof(gui_.bulk_state_path));
	if (ImGui::Button("run"))
	{
		try
		{
			const state state_bak(peaks_.get_buffer(), *camera_);
			const auto folder_path = std::filesystem::path(gui_.bulk_state_path);
			for (auto &entry : std::filesystem::directory_iterator(folder_path))
			{
				if (entry.is_regular_file() && entry.path().extension() == ".st")
				{
					const auto state = state::parse(entry.path().string().c_str());
					const auto img_path = folder_path / entry.path().filename().replace_extension(".png");
					capture(state);
					save(img_path.string().c_str());
				}
			}
			state_bak.apply_to_labels(peaks_);
			state_bak.apply_to_camera(*camera_, true, true);
			int w, h;
			glfwGetFramebufferSize(window_, &w, &h);
			glViewport(0, 0, w, h);
			gui_.bulk_feedback = "bulk render complete";
		}
		catch (const std::exception &e)
		{
			gui_.bulk_feedback = e.what();
		}
	}

	ImGui::Text("%s", gui_.bulk_feedback.c_str());

}

image_export_window::image_export_window(dodo::renderer &renderer, peak_points &peaks,
										 std::shared_ptr<dodo::texture> peak_texture,
										 std::vector<std::pair<dodo::model *, dodo::shader::shader_program *>> models,
										 std::shared_ptr<dodo::perspective_camera> camera, GLFWwindow *window)
	: gui::gui_window("Screenshot")
	, renderer_(renderer)
	, peaks_(peaks)
	, peak_texture_(peak_texture)
	, models_(std::move(models))
	, camera_(camera)
	, window_(window)
{
}

void image_export_window::draw()
{
	while (auto msg = mailbox_.receive())
	{
		switch (msg)
		{
		case "capture"_hash:
			capture();
			save(("data/screenshots/" + timestamp() + ".png").c_str());
			break;
		case "quick-capture"_hash:
			capture();
			save("data/quick-capture.png");
			break;
		}
	}
	gui::gui_window::draw();
}

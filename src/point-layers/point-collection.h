#pragma once

#include <iostream>
#include <memory>
#include <stdint.h>
#include "Framebuffer.h"
#include "Model.h"
#include "Renderer.h"
#include "Texture.h"
#include "backends/imgui_impl_opengl3.h"
#include "imgui.h"
#include "timer.h"
#include "log.h"


class cropable
{
protected:
	dodo::model vertex_model_;
	struct
	{
		float lat, lon;
		float lat_extent, lon_extent;
	} region_;
public:
	cropable();
	virtual void crop_to_region(float lat, float lon, float lat_extent = 1, float lon_extent = 1);
	virtual void crop_to_last();
	virtual void set_origin(float lat, float lon);
	dodo::model &model();
};


template <typename Container>
class point_collection : public cropable
{
protected:
	using Value = Container::value_type;
	std::shared_ptr<Container> collection_;

	dodo::shader::shader_program* markers_shader_;

	virtual void generate_mesh() = 0;

public:
	point_collection(std::shared_ptr<Container> collection, glm::vec3 scale, dodo::shader::shader_program* markers_shader);
	virtual void render_markers(dodo::renderer &renderer, dodo::texture& marker_texture) = 0;
	Value& get(uint32_t id);
	auto begin();
	auto end();
};


template <typename Container>
class labeled_point_collection : public point_collection<Container>
{
protected:
	ImVec4 text_color{0, 0, 0, 1};
	ImVec4 bg_color{1, 1, 1, 1};
	ImVec2 padding{2, 1};
	struct
	{
		bool up_to_date = true;
		uint32_t heigth = 0, width = 0;
		std::shared_ptr<dodo::texture> label_texture;
		ImDrawList *imgui_draw_list = nullptr;
	} labels_texture_data_;
	static constexpr uint32_t label_atlas_width = 1024 * 8;
	dodo::shader::shader_program* label_shader_;
	struct label_draw_info
	{
		uint32_t id;
		float u, v, w, h;
		const char *text_begin, *text_end;
	};
	/**
	 * @brief	Returns information relevant for drawing the label of a given index.
	 * @param index	the index of the label.
	 * @return the draw information for the label (atlas uv, dimensions, text string)
	 */
	virtual label_draw_info vertex_label_draw_info(uint32_t index) = 0;
	/**
	 * @brief	Submits the draw commands for the label atlas to the given imgui draw list.
	 * @param draw_list	the imgui draw list to submit the draw commands to
	 */
	virtual void draw_label_atlas(ImDrawList *draw_list);

public:
	labeled_point_collection(std::shared_ptr<Container> collection, glm::vec3 scale, dodo::shader::shader_program* markers_shader, dodo::shader::shader_program* label_shader);
	virtual void crop_to_region(float lat, float lon, float lat_extent = 1, float lon_extent = 1) override;
	virtual void render_labels(dodo::renderer &renderer, float window_width, float window_height, bool show_text = true, bool use_padding = false) = 0;
	bool requires_texture_update();
	void prepare_texture_drawing();
	void render_label_texture();
};


// ============== point_collection ==============

template <typename T>
point_collection<T>::point_collection(std::shared_ptr<T> collection, glm::vec3 scale, dodo::shader::shader_program *markers_shader)
	: collection_(collection), markers_shader_(markers_shader)
{
	vertex_model_.set_scaling({scale.x, scale.y, -scale.z});
	vertex_model_.set_material(dodo::materials::none{});
}

template <typename T>
point_collection<T>::Value& point_collection<T>::get(uint32_t id)
{
	return (*collection_)[size_t(id)];
}
template <typename T>
auto point_collection<T>::begin()
{
	return collection_->begin();
}
template <typename T>
auto point_collection<T>::end()
{
	return collection_->end();
}

// ============== labeled_point_collection ==============

template <typename T>
labeled_point_collection<T>::labeled_point_collection(std::shared_ptr<T> collection, glm::vec3 scale, dodo::shader::shader_program* markers_shader, dodo::shader::shader_program* label_shader)
	: point_collection<T>(collection, scale, markers_shader), label_shader_(label_shader)
{
}
template <typename T>
void labeled_point_collection<T>::crop_to_region(float lat, float lon, float lat_extent, float lon_extent)
{
	point_collection<T>::crop_to_region(lat, lon, lat_extent, lon_extent);
}
template <typename T>
bool labeled_point_collection<T>::requires_texture_update()
{
	return !labels_texture_data_.up_to_date;
}
template <typename T>
void labeled_point_collection<T>::draw_label_atlas(ImDrawList *draw_list)
{
	const auto poi_count = cropable::vertex_model_.mesh().vertex_count();
	for (size_t i = 0; i < poi_count; ++i)
	{
		const label_draw_info vertex = vertex_label_draw_info(i);
		labels_texture_data_.imgui_draw_list->AddRectFilled({vertex.u, vertex.v},
															{vertex.u + vertex.w, vertex.v + vertex.h}, 0x000000ff);
		labels_texture_data_.imgui_draw_list->AddText(ImGui::GetFont(), ImGui::GetFontSize(), {vertex.u, vertex.v},
													  0xffffffff, vertex.text_begin, vertex.text_end);
	}
}
template <typename T>
void labeled_point_collection<T>::prepare_texture_drawing()
{
	timer timer;
	labels_texture_data_.imgui_draw_list = new ImDrawList(ImGui::GetDrawListSharedData());
	labels_texture_data_.imgui_draw_list->AddDrawCmd();
	labels_texture_data_.imgui_draw_list->_ResetForNewFrame();
	labels_texture_data_.imgui_draw_list->PushClipRect({0.f, 0.f}, ImVec2(labels_texture_data_.width, labels_texture_data_.heigth));
	labels_texture_data_.imgui_draw_list->PushTextureID(ImGui::GetIO().Fonts->TexID);

	ImGui::SetNextWindowPos(ImVec2(0, 0));
	ImGui::SetNextWindowSize(ImVec2(labels_texture_data_.width, labels_texture_data_.heigth));
	ImGui::Begin("_label_texture", nullptr,
				 0 | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMouseInputs |
					 ImGuiWindowFlags_NoDecoration);
	draw_label_atlas(labels_texture_data_.imgui_draw_list);
	ImGui::End();
	MLPF_OUT << "label atlas drawn (" << timer.get() << ")" << std::endl;
}
template <typename T>
void labeled_point_collection<T>::render_label_texture()
{
	assert(labels_texture_data_.imgui_draw_list != nullptr);
	timer timer;

	// backup framebuffer
	GLint old_draw_fbo_id = 0, old_read_fbo_id = 0;
	glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &old_draw_fbo_id);
	glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &old_read_fbo_id);

	// create and bind new framebuffer for texture rendering
	dodo::framebuffer::framebuffer<dodo::texture> label_texture_framebuffer(labels_texture_data_.width, labels_texture_data_.heigth);
	label_texture_framebuffer.bind();

	// tell imgui to render the prepared draw list
	ImDrawData label_draw_data = ImDrawData();
	label_draw_data.Clear();
	label_draw_data.Valid = true;
	label_draw_data.DisplayPos = {0.f, 0.f};
	label_draw_data.DisplaySize = ImVec2(labels_texture_data_.width, labels_texture_data_.heigth);
	label_draw_data.FramebufferScale = ImVec2(1.f, 1.f);
	label_draw_data.Textures = &ImGui::GetPlatformIO().Textures;
	label_draw_data.AddDrawList(labels_texture_data_.imgui_draw_list);
	ImGui_ImplOpenGL3_RenderDrawData(&label_draw_data);
	delete labels_texture_data_.imgui_draw_list;
	labels_texture_data_.imgui_draw_list = nullptr;
	labels_texture_data_.label_texture = label_texture_framebuffer.color_ptr();

	labels_texture_data_.up_to_date = true;
	MLPF_OUT << "label atlas rendered (" << timer.get() << ")" << std::endl;
}

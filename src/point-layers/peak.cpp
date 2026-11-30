#include "peak.h"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <span>
#include <stdint.h>
#include <string>
#include <vector>

#include "Mesh.h"
#include "imgui.h"
#include "json.hpp"

#include "geo.h"
#include "processors.h"
#include "timer.h"
#include "log.h"
#include "label.h"

std::vector<peak> peak::load_from_file(const char *path, bool discard_missing_elevation)
{
	std::vector<peak> pois;
	std::ifstream file(path);
	std::string line;
	while (file.good())
	{
		try
		{
			std::getline(file, line);
			auto json = nlohmann::json::parse(line);
			peak p;
			p.name = json["name"].get<std::string>();
			p.lat = json["lat"].get<float>();
			p.lon = json["lon"].get<float>();
			if (json.contains("tags"))
			{
				if (json["tags"].contains("ele")) [[likely]]
					p.height = std::atof(json["tags"]["ele"].get<std::string>().c_str());
				else if (discard_missing_elevation)
					continue;
				if (json["tags"].contains("prominence"))
					p.prominence = std::atof(json["tags"]["prominence"].get<std::string>().c_str());
			}
			else
			{
				if (json.contains("ele")) [[likely]]
					p.height = json["ele"].get<float>();
				else if (discard_missing_elevation)
					continue;
				if (json.contains("prom"))
					p.prominence = json["prom"].get<float>();
				if (json.contains("iso"))
					p.isolation = json["iso"].get<float>();
			}
			pois.push_back(std::move(p));
		}
		catch (...)
		{
		}
	}
	return pois;
}

void peak::save_to_file(std::vector<peak>& pois, const char* path)
{
	std::ofstream file(path);
	for (auto& p : pois)
	{
		file << nlohmann::json{
			{"name", p.name},
			{"lat", p.lat},
			{"lon", p.lon},
			{"ele", p.height},
			{"iso", p.isolation},
			{"prom", p.prominence},
		}.dump() << '\n';
	}
}

void peak::draw()
{
	ImGui::Text("%s", name.c_str());
	ImGui::Text("%.4f lat, %.4f lon", lat, lon);
	ImGui::Text("%.0f m", height);
	ImGui::Text("%.0f m prominence", prominence);
	ImGui::Text("%.0f m isolation", isolation * 1000.f);
}

void peak::vertex_struct::configure_vao(GLuint vao, GLuint vbo, GLuint vib)
{
	// bind VAO
	glBindVertexArray(vao);

	// bind VBO
	glBindBuffer(GL_ARRAY_BUFFER, vbo);

	using namespace dodo::shader;

	// enable attributes
	// position (x, y, z)
	glEnableVertexAttribArray(input_locations::vertex_position);
	glVertexAttribPointer(input_locations::vertex_position, 3, GL_FLOAT, GL_FALSE, sizeof(vertex_struct), (void *)(offsetof(vertex_struct, x)));
	// label atlas coordinates (u, v)
	glEnableVertexAttribArray(1);
	glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(vertex_struct), (void *)offsetof(vertex_struct, u));
	// label dimensions (w, h)
	glEnableVertexAttribArray(2);
	glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(vertex_struct), (void *)offsetof(vertex_struct, w));
	// vertex id
	glEnableVertexAttribArray(3);
	glVertexAttribIPointer(3, 1, GL_UNSIGNED_INT, sizeof(vertex_struct), (void *)offsetof(vertex_struct, id));
	// importance
	glEnableVertexAttribArray(4);
	glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, sizeof(vertex_struct), (void *)offsetof(vertex_struct, importance));
	// shift
	glEnableVertexAttribArray(5);
	glVertexAttribPointer(5, 1, GL_FLOAT, GL_FALSE, sizeof(vertex_struct), (void *)offsetof(vertex_struct, shift));

	// bind index buffer
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, vib);

	// unbind VAO, then VBO
	glBindVertexArray(NULL);
	glBindBuffer(GL_ARRAY_BUFFER, NULL);
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, NULL);
}

peak::vertex_struct::vertex_struct(float x, float y, float z, float u, float v, float w, float h, uint32_t id, float importance, float shift)
	: x(x), y(y), z(z), u(u), v(v), w(w), h(h), id(id), importance(importance), shift(shift)
{
}

void peak_dataset::partition()
{
	quadrants_.clear();
	std::sort(data_.begin(), data_.end(), [](const peak &a, const peak &b) { return a.lat < b.lat; });

	for (auto lat_start = data_.begin(); lat_start != data_.end();)
	{
		struct comp_lat
		{
			bool operator()(const peak& p, int v) const { return int(p.lat) < v; }
			bool operator()(int v, const peak& p) const { return v < int(p.lat); }
		};
		auto [lat_bucket_begin, lat_bucket_end] = std::equal_range(lat_start, data_.end(), lat_start->lat, comp_lat{});
		std::sort(lat_bucket_begin, lat_bucket_end, [](const peak &a, const peak &b) { return a.lon < b.lon; });

		for (auto lon_start = lat_bucket_begin; lon_start != lat_bucket_end;)
		{
			struct comp_lon
			{
				bool operator()(const peak& p, int v) const { return int(p.lon) < v; }
				bool operator()(int v, const peak& p) const { return v < int(p.lon); }
			};
			auto [lon_bucket_begin, lon_bucket_end] = std::equal_range(lon_start, lat_bucket_end, lon_start->lon, comp_lon{});
			quadrants_[{lon_start->lat, lon_start->lon}] = {lon_bucket_begin, lon_bucket_end};
			lon_start = lon_bucket_end;
		}
		lat_start = lat_bucket_end;
	}
}

peak_dataset::peak_dataset(std::vector<peak> data)
	: data_(std::move(data))
{
}

peak_dataset::peak_dataset(const char* path)
{
	timer timer;
	load_from_file(path);
	MLPF_OUT << "pois loaded (" << timer.get<std::chrono::milliseconds>() << "ms)" << std::endl;
}

void peak_dataset::load_from_file(const char* path, bool discard_missing_elevation)
{
	timer timer;
	data_ = peak::load_from_file(path, discard_missing_elevation);
	MLPF_OUT << "pois loaded (" << timer.get<std::chrono::milliseconds>() << "ms)" << std::endl;
	partition();
}

void peak_dataset::save_to_file(const char* path)
{
	peak::save_to_file(data_, path);
}

std::span<peak> peak_dataset::all()
{
	return data_;
}

std::span<peak> peak_dataset::quadrant(int16_t lat, int16_t lon)
{
	const auto it = quadrants_.find({lat, lon});
	return it != quadrants_.end() ? it->second : std::span<peak>{};
}

std::pair<size_t, size_t> peak_dataset::id_range()
{
	return {0, data_.size()};
}

std::pair<size_t, size_t> peak_dataset::id_range(int16_t lat, int16_t lon)
{
	const auto quadrant_range = quadrant(lat, lon);
	const peak* data_begin = data_.data();
	const peak* quadrant_begin = quadrant_range.data();
	return quadrant_range.empty()
		? std::pair<size_t, size_t>{0, 0}
		: std::pair<size_t, size_t>{quadrant_begin - data_begin, quadrant_begin - data_begin + quadrant_range.size()};
}

std::vector<peak>::iterator peak_dataset::begin()
{
	return data_.begin();
}

std::vector<peak>::iterator peak_dataset::end()
{
	return data_.end();
}

peak& peak_dataset::operator[](size_t i)
{
	return data_[i];
}

void peak_points::generate_mesh()
{
	load_peaks();
	generate_vertices();
}

void peak_points::load_peaks()
{
	const float text_height = ImGui::CalcTextSize("foo").y;
	struct {
		float u = 0.f, v = 0.f;
	} label_atlas_coord;

	label_state_.all.clear();
	for (int16_t lat = region_.lat; lat < region_.lat + region_.lat_extent; ++lat)
	{
		for (int16_t lon = region_.lon; lon < region_.lon + region_.lon_extent; ++lon)
		{
			uint32_t id_counter = collection_->id_range(lat, lon).first;
			for (auto &peak : collection_->quadrant(lat, lon))
			{
				// determine label atlas coordinates
				const float text_length = ImGui::CalcTextSize(&peak.name[0], &peak.name[0] + peak.name.size()).x;
				if (label_atlas_coord.u + text_length >= label_atlas_width) [[unlikely]]
				{
					label_atlas_coord.u = 0;
					label_atlas_coord.v += text_height;
				}
				// populate world label buffer
				label_state_.all.emplace_back(
					peak.lon, (peak.height / 1000.f) / geo::degree_distance, peak.lat,
					label_atlas_coord.u, label_atlas_coord.v, text_length, text_height,
					0, id_counter++
				);
				label_atlas_coord.u += text_length;
			}
		}
	}
	processors::importance_setter(*this)(label_state_.all);

	// prepare label atlas rerender
	labels_texture_data_.width = label_atlas_width;
	labels_texture_data_.heigth = label_atlas_coord.v + text_height;
	labels_texture_data_.up_to_date = false;

	// generate mesh
	auto *mesh = new dodo::mesh<peak::vertex_struct>;
	for (auto &poi : label_state_.all)
		mesh->add_vertex({});
	mesh->allocate_buffers(GL_DYNAMIC_DRAW, GL_STATIC_DRAW);
	mesh->update_buffer_data(dodo::mesh_base::buffer_flags::vertex_buffer);
	vertex_model_.set_mesh(mesh);

	label_state_.reset_partition();
}

void peak_points::generate_vertices()
{
	auto *mesh = (dodo::mesh<peak::vertex_struct> *)&vertex_model_.mesh();
	for (size_t i = 0; auto &p : label_state_.partition)
	{
		mesh->get_vertex(i++) = peak::vertex_struct{
			p.x, p.y, p.z,
			p.u, p.v, p.w, p.h,
			p.id, p.importance, p.shift
		};
	}
	mesh->update_buffer_data(dodo::mesh_base::buffer_flags::vertex_buffer);
}


peak_points::label_draw_info peak_points::vertex_label_draw_info(uint32_t index)
{
	const peak::vertex_struct vertex = ((dodo::mesh<peak::vertex_struct> *)&vertex_model_.mesh())->get_vertex(index);
	static const char fallback_label[] = "???";
	const char* text_begin = fallback_label;
	const char* text_end = fallback_label + sizeof(fallback_label);

	if (index < collection_->all().size())
	{
		const auto& name = (*collection_)[index].name;
		text_begin = &name[0];
		text_end = &name[0] + name.size();
	}
	return {vertex.id, vertex.u, vertex.v, vertex.w, vertex.h, text_begin, text_end};
}

void peak_points::draw_label_atlas(ImDrawList *draw_list)
{
	for (auto &label : label_state_.all)
	{
		const auto &name = (*collection_)[label.id].name;
		draw_list->AddRectFilled({label.u, label.v}, {label.u + label.w, label.v + label.h}, 0x000000ff);
		draw_list->AddText({label.u, label.v}, 0xffffffff, &name[0], &name[0] + name.size());
	}
}

peak_points::peak_points(std::shared_ptr<peak_dataset> peak_dataset, glm::vec3 scale,
					   dodo::shader::shader_program *markers_shader, dodo::shader::shader_program *label_shader,
					   dodo::shader::shader_program *leaders_shader, dodo::shader::shader_program *id_shader)
	: labeled_point_collection<::peak_dataset>(peak_dataset, scale, markers_shader, label_shader), leaders_shader_(leaders_shader), id_shader_(id_shader)
{
}

float peak_points::leader_scale() const
{
	return leader_scale_;
}

void peak_points::crop_to_region(float lat, float lon, float lat_extent, float lon_extent)
{
	labeled_point_collection<peak_dataset>::crop_to_region(lat, lon, lat_extent, lon_extent);
	generate_mesh();
}


void peak_points::update_buffer()
{
	generate_vertices();
}

label_buffer& peak_points::get_buffer()
{
	return label_state_;
}

void peak_points::set_buffer(const label_buffer &state)
{
	label_state_ = state;
}

void peak_points::swap_buffer(label_buffer &other)
{
	std::swap(label_state_, other);
}

void peak_points::render_markers(dodo::renderer &renderer, dodo::texture &marker_texture)
{
	render_markers(renderer, marker_texture, label_state_.partition.size());
}

void peak_points::render_markers(dodo::renderer &renderer, dodo::texture &marker_texture, size_t count)
{
	const auto vertex_count = vertex_model_.mesh().vertex_count();
	vertex_model_.mesh().set_vertex_count(std::min(vertex_count, count));

	using flags = dodo::renderer::render_flags;
	renderer.prepare_state(flags::points | flags::blend);
	renderer.next_call(flags::points);
	markers_shader_->set_uniform<"color_texture">(marker_texture, 0);
	markers_shader_->set_uniform<"leader_scale">(leader_scale_);
	renderer.render_model(vertex_model_, *markers_shader_, true);

	vertex_model_.mesh().set_vertex_count(vertex_count);
}

void peak_points::render_labels(dodo::renderer &renderer, float window_width, float window_height, bool show_text, bool use_padding)
{
	const auto vertex_count = vertex_model_.mesh().vertex_count();
	vertex_model_.mesh().set_vertex_count(label_state_.partition.size());

	using flags = dodo::renderer::render_flags;
	glEnable(GL_STENCIL_TEST);
	glStencilFunc(GL_ALWAYS, 1, 0xFF); // set stencil buffer to 1 where label backgrounds are rendered
	glStencilMask(0xFF); // write to all bits in the stencil buffer
	glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
	glClear(GL_STENCIL_BUFFER_BIT);
	renderer.prepare_state(flags::blend | flags::depth_test, flags::backface_culling | flags::nearest_sampling);
	glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
	renderer.next_call(flags::points);
	label_shader_->set_uniform<"screen_dimensions">(window_width, window_height);
	label_shader_->set_uniform<"label_atlas_dimensions">((float)labels_texture_data_.width, (float)labels_texture_data_.heigth);
	label_shader_->set_uniform<"leader_scale">(leader_scale_);
	label_shader_->set_uniform<"bg_color">(bg_color.x, bg_color.y, bg_color.z, bg_color.w);
	if (show_text)
		label_shader_->set_uniform<"text_color">(text_color.x, text_color.y, text_color.z, text_color.w);
	else
		label_shader_->set_uniform<"text_color">(bg_color.x, bg_color.y, bg_color.z, bg_color.w);
	if (use_padding)
		label_shader_->set_uniform<"label_padding">(padding.x, padding.y);
	else
		label_shader_->set_uniform<"label_padding">(0.f, 0.f);
	if (labels_texture_data_.label_texture != nullptr)
		label_shader_->set_uniform<"color_texture">(*labels_texture_data_.label_texture, 0);
	renderer.render_model(vertex_model_, *label_shader_, true);

	vertex_model_.mesh().set_vertex_count(vertex_count);
}

void peak_points::render_leaders(dodo::renderer &renderer, float window_width, float window_height)
{
	render_leaders(renderer, window_width, window_height, label_state_.partition.size());
}

void peak_points::render_leaders(dodo::renderer &renderer, float window_width, float window_height, size_t count)
{
	const auto vertex_count = vertex_model_.mesh().vertex_count();
	vertex_model_.mesh().set_vertex_count(std::min(vertex_count, count));

	using flags = dodo::renderer::render_flags;
	renderer.prepare_state(flags::wireframe | flags::blend);
	renderer.next_call(flags::points);
	leaders_shader_->set_uniform<"leader_scale">(leader_scale_);
	renderer.render_model(vertex_model_, *leaders_shader_, true);

	vertex_model_.mesh().set_vertex_count(vertex_count);
}

void peak_points::render_all_markers(dodo::renderer &renderer, dodo::texture &marker_texture)
{
	render_markers(renderer, marker_texture, SIZE_MAX);
}

void peak_points::render_all_leaders(dodo::renderer &renderer, float window_width, float window_height)
{
	render_leaders(renderer, window_width, window_height, SIZE_MAX);
}

void peak_points::draw_selector_ids(dodo::renderer &renderer, uint32_t id_offset)
{
	using flags = dodo::renderer::render_flags;
	renderer.prepare_state(flags::points, flags::blend);
	renderer.next_call(flags::points);
	id_shader_->set_uniform<"leader_scale">(leader_scale_);
	id_shader_->set_uniform<"id_offset">(id_offset);
	renderer.render_model(vertex_model_, *id_shader_, true);
}

void peak_points::draw_debug_gui()
{
		ImGui::Text("Dataset:");
	ImGui::Indent();
	ImGui::Text("available: %zu", collection_->all().size());
	ImGui::Text("clipped: %zu", collection_->quadrant(region_.lat, region_.lon).size());
	ImGui::Unindent();

	ImGui::Text("Label Atlas:");
	ImGui::Indent();
	ImGui::BeginDisabled(labels_texture_data_.label_texture == nullptr);
	ImGui::Text("dimensions: {width: %d, height: %d}", labels_texture_data_.width, labels_texture_data_.heigth);
	static bool modal_open = false;
	modal_open |= ImGui::Button("show");
	ImGui::EndDisabled();
	ImGui::Unindent();
	if (modal_open && ImGui::Begin("Label Atlas", &modal_open, ImGuiWindowFlags_HorizontalScrollbar))
	{
		if (labels_texture_data_.label_texture != nullptr)
			ImGui::Image((void *)(size_t(0) | labels_texture_data_.label_texture->handle()),
						 ImVec2(labels_texture_data_.width, labels_texture_data_.heigth), {0.f, 1.f}, {1.f, 0.f});
		else
			ImGui::Text("empty");
		ImGui::End();
	}

	ImGui::Text("Poi Model:");
	ImGui::Indent();
	const auto model_scaling = vertex_model_.scaling();
	ImGui::Text("scaling: {x: %.2f, y: %.2f, z: %.2f}", model_scaling.x, model_scaling.y, model_scaling.z);
	const auto model_translation = vertex_model_.position();
	ImGui::Text("translation: {x: %.2f, y: %.2f, z: %.2f}", model_translation.x, model_translation.y, model_translation.z);
	ImGui::Unindent();
}

void peak_points::draw_settings_gui()
{
	if (ImGui::TreeNode("label style"))
	{
		//if (ImGui::DragFloat("offset", &vertical_shift, .01f, 0.f, 10.f))
		//{
		//	points_model_.set_position({points_model_.position().x, vertical_shift, points_model_.position().z});
		//}
		ImGui::DragFloat("factor", &leader_scale_, .00001f, 0.f, .01f, "%.5f");
		ImGui::ColorEdit4("text", (float*)&text_color);
		ImGui::ColorEdit4("background", (float*)&bg_color);
		ImGui::SliderFloat2("padding", (float*)&padding, 0.f, 10.f);
		ImGui::TreePop();
	}
	if (ImGui::Button("save loaded peaks to file"))
	{
		timer timer;
		const std::filesystem::path save_path = "data/pois/peaks-out.jsonl";
		collection_->save_to_file(save_path.string().c_str());
		MLPF_OUT << "wrote peak data to " << save_path << " (" << timer.get<std::chrono::milliseconds>() << "ms)" << std::endl;
	}
}

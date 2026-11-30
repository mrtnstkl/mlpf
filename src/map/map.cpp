#include "map.h"

#include <chrono>
#include <functional>
#include <future>
#include <iostream>
#include "Mesh.h"
#include "geo.h"
#include "imgui.h"
#include "timer.h"
#include "log.h"


std::future<std::function<void()>> map::load(const char *path)
{
	if (loading_)
		return {};
	loading_ = true;

	// the mesh can only be created and set in the render thread,
	// because the invoked mesh constructor and destructor use opengl buffers
	dodo::standard_mesh* mesh = new dodo::standard_mesh;

	return std::async(std::launch::async,
		[&, mesh, path = std::string(path)]() -> std::function<void()>
		{
			timer timer;
			MLPF_OUT << "loading hgt file \"" << path << '"' << std::endl;
			auto* new_hgt = new hgt_data;
			if (hgt_data::load(path.c_str(), *new_hgt))
			{
				MLPF_OUT << "hgt loading successful (" << timer.get<std::chrono::milliseconds>() << "ms)" << std::endl;
			}
			else
			{
				MLPF_OUT << "hgt loading failed!" << std::endl;
				loading_ = false;
				delete mesh;
				return nullptr;
			}
			timer.reset();
			new_hgt->generate_mesh(*mesh);
			MLPF_OUT << "map mesh generated (" << timer.get<std::chrono::milliseconds>() << "ms)" << std::endl;

			return [&, new_hgt, mesh](){
				std::lock_guard lock(access_mutex_);
				height_map_ = std::move(*new_hgt);
				delete new_hgt;
				mesh->write_buffers();
				map_model_.set_mesh(mesh);
				map_model_.set_position({height_map_.lon * geo::degree_distance, 0, height_map_.lat * -geo::degree_distance});
				loaded_ = true;
				loading_ = false;
				MLPF_OUT << "map loading finished" << std::endl;
			};
		});
}

bool map::loading() { return loading_; }

dodo::model &map::model() { return map_model_; }

std::lock_guard<std::mutex> map::get_lock() { return std::lock_guard(access_mutex_); }

map::map(dodo::material material, glm::vec3 scale) : map_model_(nullptr, glm::vec3(0), material, glm::vec3(0), scale)
{
	auto *mesh = new dodo::standard_mesh(dodo::standard_mesh::generate_2d_rect(10, 10));
	map_model_.set_mesh(mesh);
}

uint32_t map::get_height(float lat, float lon) const
{
	return loaded_ ? height_map_.at(lat, lon) : 0;
}

std::pair<float, float> map::get_origin() const
{
	return {height_map_.lat, height_map_.lon};
}

void map::set_material(dodo::material material) { map_model_.set_material(material); }

void map::draw_debug_gui()
{
	if (loading_)
	{
		ImGui::Text("loading...");
	}
	else
	{
		ImGui::Text("coordinates: {lat: %.1f, lon: %.1f}", height_map_.lat, height_map_.lon);
		ImGui::Text("resolution: %d", height_map_.resolution);

		ImGui::Text("Map Model:");
		ImGui::Indent();
		const auto model_scaling = map_model_.scaling();
		ImGui::Text("scaling: {x: %.2f, y: %.2f, z: %.2f}", model_scaling.x, model_scaling.y, model_scaling.z);
		const auto model_translation = map_model_.position();
		ImGui::Text("translation: {x: %.2f, y: %.2f, z: %.2f}", model_translation.x, model_translation.y, model_translation.z);
		ImGui::Unindent();
	}
}

dodo::standard_mesh generate_map_base_mesh(float lat_min, float lat_max, float lon_min, float lon_max)
{
	dodo::standard_mesh mesh;

	const auto lower_left = mesh.add_vertex({lon_min, 0, lat_min, 0, 1, 0, 0, 0});
	const auto upper_right = mesh.add_vertex({lon_max, 0, lat_max, 0, 1, 0, 1, 1});

	mesh.add_triangle(lower_left, upper_right, mesh.add_vertex({lon_min, 0, lat_max, 0, 1, 0, 0, 1}));
	mesh.add_triangle(upper_right, lower_left, mesh.add_vertex({lon_max, 0, lat_min, 0, 1, 0, 1, 0}));

	mesh.write_buffers();
	return mesh;
}

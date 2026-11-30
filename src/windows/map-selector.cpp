#include "map-selector.h"

#include <chrono>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>
#include <format>

#include "Material.h"
#include "Texture.h"
#include "gui.h"
#include "imgui.h"
#include "log.h"


void map_selector_window::draw_window_contents()
{
	// hgt list
	const bool loading = map_.loading();
	if (loading)
	{
		ImGui::BeginDisabled();
	}
	ImGui::Checkbox("crop pois to tile", &gui_.crop_points_checkbox);
	if (ImGui::Button("uncrop pois"))
		load_everything();
	if (ImGui::BeginListBox("##hgt files", {-1,500}))
	{
		for (int i = 0; i < file_list_.size(); i++)
		{
			const bool is_selected = (file_list_selected_index_ == i);
			if (ImGui::Selectable(file_list_[i].filename().replace_extension().string().c_str(), is_selected))
			{
				select(file_list_[i].filename().replace_extension().string().c_str(), gui_.crop_points_checkbox);
			}
			// Set the initial focus when opening the combo (scrolling + keyboard navigation focus)
			if (is_selected)
				ImGui::SetItemDefaultFocus();
		}
		ImGui::EndListBox();
	}
	if (loading)
	{
		ImGui::EndDisabled();
		ImGui::Text("loading...");
	}
}

void map_selector_window::load_file_list()
{
	file_list_.clear();
	file_list_selected_index_ = -1;
	for (auto file : std::filesystem::recursive_directory_iterator(hgt_path))
	{
		if (file.is_regular_file() && file.path().extension() == ".hgt")
		{
			file_list_.push_back(file.path());
		}
	}
	MLPF_OUT << "found " << file_list_.size() << " hgt files" << std::endl;
}

void map_selector_window::load_everything()
{
	for (auto *layer : point_layers_)
		layer->crop_to_region(-90, -180, 180, 360);
}

map_selector_window::map_selector_window(map &map, std::initializer_list<cropable*> point_layers, std::shared_ptr<dodo::texture> default_texture) :
	map_(map), point_layers_(point_layers), default_texture_(default_texture), gui::gui_window("Map Selector", true, false)
{
	map_settings_.material = dodo::materials::standard{glm::vec3(1), .5, .0, .5, 1, default_texture};
	map_.set_material(map_settings_.material);
	load_file_list();
}

bool map_selector_window::select(const char *filename, bool crop_points_to_tile)
{
	int i = 0;
	for (auto &path : file_list_)
	{
		if (path.filename().replace_extension() == filename)
		{
			map_load_finalizer_ = map_.load(path.string().c_str());
			crop_points_to_tile_ = crop_points_to_tile;
			file_list_selected_index_ = i;
			map_texture_ = nullptr;
			const auto texture = std::filesystem::path(texture_path) / (std::string(filename) + ".png");
			if (std::filesystem::is_regular_file(texture))
			{
				map_texture_ = std::make_shared<dodo::texture>(dodo::texture::from_image_file(texture.string().c_str(), true));
				if (map_settings_.want_tile_texture)
				{
					map_settings_.material.texture = map_texture_;
					map_.set_material(map_settings_.material);
				}
				MLPF_OUT << "loaded map texture \"" << texture.string() << '"' << std::endl;
			}
			else
			{
				MLPF_OUT << "no map texture found for \"" << filename << '"' << std::endl;
				map_settings_.material.texture = default_texture_;
				map_.set_material(map_settings_.material);
			}
			return true;
		}
		++i;
	}
	return false;
}

bool map_selector_window::select(int lat, int lon, bool crop_points_to_tile)
{
	const std::string filename = std::format("{}{:02d}{}{:03d}",
		lat < 0 ? 'S' : 'N', std::abs(lat),
		lon < 0 ? 'W' : 'E', std::abs(lon));
	return select(filename.c_str(), crop_points_to_tile);
}

void map_selector_window::draw()
{
	if (map_load_finalizer_.valid() && map_load_finalizer_.wait_for(std::chrono::milliseconds(0)) == std::future_status::ready)
	{
		if (auto finalize = map_load_finalizer_.get())
		{
			finalize();
			if (crop_points_to_tile_)
			{
				const auto [lat, lon] = map_.get_origin();
				for (auto *layer : point_layers_)
					layer->crop_to_region(lat, lon);
			}
		}
	}
	while (auto msg = mailbox_.receive())
		if (msg == "load-everything"_hash)
			load_everything();
	gui::gui_window::draw();
}

void map_selector_window::draw_settings_gui()
{
	gui::scoped_stack_id gui_id(this);
	bool material_changed = false;

	// texture
	const bool map_texture_exists = map_texture_ != nullptr;
	if (!map_texture_exists) ImGui::BeginDisabled();
	if (ImGui::Checkbox("Custom Texture", &map_settings_.want_tile_texture))
	{
		map_settings_.material.texture = map_settings_.want_tile_texture ? map_texture_ : default_texture_;
		material_changed = true;
	}
	if (!map_texture_exists) ImGui::EndDisabled();

	if (ImGui::TreeNode("map material"))
	{
		material_changed |= ImGui::ColorEdit3("Color", glm::value_ptr(map_settings_.material.color));
		material_changed |= ImGui::SliderFloat("Ambient", &map_settings_.material.ambient, 0.0f, 1.0f);
		material_changed |= ImGui::SliderFloat("Diffuse", &map_settings_.material.diffuse, 0.0f, 1.0f);
		material_changed |= ImGui::SliderFloat("Specular", &map_settings_.material.specular, 0.0f, 1.0f);
		material_changed |= ImGui::SliderFloat("Specular Alpha", &map_settings_.material.specular_alpha, 0.0f, 128.0f);
		ImGui::TreePop();
	}

	if (material_changed)
		map_.set_material(map_settings_.material);

	if (ImGui::Button("load entire dataset")) [[unlikely]]
		load_everything();
}

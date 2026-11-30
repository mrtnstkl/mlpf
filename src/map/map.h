#pragma once

#include <future>
#include <mutex>
#include <utility>
#include "Material.h"
#include "Mesh.h"
#include "Model.h"
#include "geo.h"
#include "glm/fwd.hpp"
#include "gui.h"
#include "hgt.h"

/**
 * @brief	Contains height data and a renderable model of the map.
 * 			Provides functionality for asynchronously loading hgt files.
 */
class map : public gui::clients::debug
{
	hgt_data height_map_;
	dodo::model map_model_;

	std::atomic_bool loading_ = false;
	std::atomic_bool loaded_ = false;
	std::mutex access_mutex_;

public:
	map(dodo::material material = dodo::materials::standard{}, glm::vec3 scale = glm::vec3(geo::degree_distance));

	std::future<std::function<void()>> load(const char* path);

	void set_material(dodo::material material);

	std::lock_guard<std::mutex> get_lock();

	uint32_t get_height(float lat, float lon) const;
	std::pair<float, float> get_origin() const;

	dodo::model &model();
	bool loading();

	void draw_debug_gui() override;

};

dodo::standard_mesh generate_map_base_mesh(float lat_min, float lat_max, float lon_min, float lon_max);

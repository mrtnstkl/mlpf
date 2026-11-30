#pragma once

#include <memory>
#include <vector>
#include "gui.h"
#include "point-collection.h"
#include "selector.h"


struct prominence_point : public gui::gui_content
{
	float lat, lon;
	float height;
	float prominence;
	uint32_t id;
	static std::vector<prominence_point> load_from_file(const char *path);
	static std::vector<prominence_point> load_from_binary_file(const char *path);
	void draw() override;

	struct vertex_struct
	{
		float x, y, z;
		uint32_t id;
		float prom;
		static void configure_vao(GLuint vao, GLuint vbo, GLuint vib);
		static constexpr GLuint first_free_input_location = 3;
	};
};


class prominence_points : public point_collection<std::vector<prominence_point>>, public selector_client
{
	dodo::shader::shader_program* id_shader_;
	void generate_mesh() override;

public:
	prominence_points(std::shared_ptr<std::vector<prominence_point>> dataset, glm::vec3 scale, dodo::shader::shader_program *markers_shader, dodo::shader::shader_program *id_shader);
	bool load_points(const char* path, bool binary = false);
	void crop_to_region(float lat, float lon, float lat_extent, float lon_extent) override;
	void render_markers(dodo::renderer &renderer, dodo::texture &marker_texture) override;
	void draw_selector_ids(dodo::renderer &renderer, uint32_t id_offset) override;
};

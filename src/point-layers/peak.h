#pragma once

#include <map>
#include <span>
#include <string>
#include <vector>

#include "gui.h"
#include "point-collection.h"
#include "selector.h"
#include "label.h"


struct peak : public gui::gui_content
{
	std::string name;
	float lat, lon;
	float height;
	float prominence = 0, isolation = 0;
	static std::vector<peak> load_from_file(const char* path, bool discard_missing_elevation = true);
	static void save_to_file(std::vector<peak>& pois, const char* path);
	void draw() override;

	struct vertex_struct
	{
		float x, y, z;
		float u, v;
		float w, h;
		uint32_t id;
		float importance = 0;
		float shift = 0;
		static void configure_vao(GLuint vao, GLuint vbo, GLuint vib);
		static constexpr GLuint first_free_input_location = 6;
		vertex_struct() = default;
		vertex_struct(float x, float y, float z, float u, float v, float w, float h, uint32_t id, float importance = 0, float shift = 0);
	};
};


class peak_dataset
{
	std::vector<peak> data_;
	std::map<std::pair<int16_t, int16_t>, std::span<peak>> quadrants_;

	/**
	 * @brief	Partitions the dataset into quadrants.
	 * @note	Changes the order of data_ and populates quadrants_.
	 */
	void partition();

public:
	using value_type = peak;
	peak_dataset() = default;
	/**
	 * @brief	Loads the dataset from a file.
	 * @param path	the path to the file to load from
	 */
	explicit peak_dataset(const char* path);
	/**
	 * @brief	Constructs the dataset from a vector of peaks.
	 * @param data	the vector of peaks to construct the dataset from
	 */
	explicit peak_dataset(std::vector<peak> data);

	/**
	 * @brief	Loads the dataset from a file.
	 * @param path						the path to the file to load from
	 * @param discard_missing_elevation	if true, peaks with missing elevation data will be discarded
	 * @note 	The file should contain one peak per line, in json format.
	 */
	void load_from_file(const char* path, bool discard_missing_elevation = true);
	/**
	 * @brief	Saves the dataset to a file.
	 * @param path	the path to the file to save to. If the file already exists, it will be overwritten
	 * @note 	The file will contain one peak per line, in json format.
	 */
	void save_to_file(const char* path);

	/**
	 * @brief	Returns a view of all peaks in the dataset.
	 */
	std::span<peak> all();
	/**
	 * @brief	Returns a view of all peaks in a given quadrant.
	 */
	std::span<peak> quadrant(int16_t lat, int16_t lon);
	/**
	 * @brief	Returns the range of ids in the dataset.
	 */
	std::pair<size_t, size_t> id_range();
	/**
	 * @brief	Returns the range of ids in a given quadrant.
	 */
	std::pair<size_t, size_t> id_range(int16_t lat, int16_t lon);

	/**
	 * @brief	Equivalent to all().begin().
	 */
	std::vector<peak>::iterator begin();
	/**
	 * @brief	Equivalent to all().end().
	 */
	std::vector<peak>::iterator end();
	/**
	 * @brief	Returns the peak with the given id.
	 */
	peak& operator[](size_t i);
};


class peak_points : public labeled_point_collection<peak_dataset>, public selector_client, public gui::clients::settings, public gui::clients::debug
{

	using labeled_point_collection<peak_dataset>::collection_;
	using labeled_point_collection<peak_dataset>::vertex_model_;
	label_buffer label_state_;

	dodo::shader::shader_program* leaders_shader_;
	dodo::shader::shader_program* id_shader_;

	float leader_scale_ = .0f;

	void generate_mesh() override;
	void load_peaks();
	void generate_vertices();

	label_draw_info vertex_label_draw_info(uint32_t index) override;
	void draw_label_atlas(ImDrawList* draw_list) override;

public:
	peak_points(std::shared_ptr<peak_dataset> peak_dataset, glm::vec3 scale,
			   dodo::shader::shader_program *markers_shader, dodo::shader::shader_program *label_shader,
			   dodo::shader::shader_program *leaders_shader, dodo::shader::shader_program *id_shader);

	float leader_scale() const;

	void crop_to_region(float lat, float lon, float lat_extent, float lon_extent) override;

	void update_buffer();

	label_buffer& get_buffer();
	void set_buffer(const label_buffer& state);
	void swap_buffer(label_buffer &other);

	void render_markers(dodo::renderer &renderer, dodo::texture &marker_texture) override;
	void render_markers(dodo::renderer &renderer, dodo::texture &marker_texture, size_t count);
	void render_labels(dodo::renderer &renderer, float window_width, float window_height, bool show_text = true, bool use_padding = false) override;
	void render_leaders(dodo::renderer &renderer, float window_width, float window_height);
	void render_leaders(dodo::renderer &renderer, float window_width, float window_height, size_t count);

	void render_all_markers(dodo::renderer &renderer, dodo::texture &marker_texture);
	void render_all_leaders(dodo::renderer &renderer, float window_width, float window_height);

	void draw_selector_ids(dodo::renderer &renderer, uint32_t id_offset) override;

	void draw_debug_gui() override;
	void draw_settings_gui() override;
};

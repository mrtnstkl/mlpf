#pragma once

#include <filesystem>
#include <functional>
#include <initializer_list>
#include <memory>
#include <vector>

#include "Material.h"
#include "Texture.h"
#include "gui.h"
#include "map.h"
#include "message-bus.h"
#include "point-collection.h"

/**
 * @brief A gui window that displays available hgt files.
 * 		The window controls the map model and point layers.
 */
class map_selector_window : public gui::gui_window, public gui::clients::settings
{
	static constexpr auto hgt_path = "data/map";
	static constexpr auto texture_path = "data/map";

	map& map_;
	std::vector<cropable*> point_layers_;
	std::shared_ptr<dodo::texture> default_texture_;
	std::shared_ptr<dodo::texture> map_texture_;

	struct {
		dodo::materials::standard material;
		bool want_tile_texture = true;
	} map_settings_;

	struct {
		bool crop_points_checkbox = false;
	} gui_;

	std::future<std::function<void()>> map_load_finalizer_;
	bool crop_points_to_tile_ = true;
	std::vector<std::filesystem::path> file_list_;
	int file_list_selected_index_ = 0;

	mailbox mailbox_{"map"};

	void load_file_list();
	void load_file(const char *path);
	void load_everything();

protected:
	void draw_window_contents() override;

public:
	map_selector_window(map &map, std::initializer_list<cropable*> point_layers, std::shared_ptr<dodo::texture> default_texture);

	bool select(const char *filename, bool crop_points_to_tile = true);
	bool select(int lat, int lon, bool crop_points_to_tile = true);

	void draw() override;

	virtual void draw_settings_gui() override;
};

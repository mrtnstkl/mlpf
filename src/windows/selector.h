#pragma once

#include <list>
#include <map>
#include <optional>
#include <stdint.h>
#include <string>
#include <vector>
#include "Framebuffer.h"
#include "Renderer.h"
#include "gui.h"

class selector_client
{
public:
	virtual void draw_selector_ids(dodo::renderer &renderer, uint32_t id_offset) = 0;
};

class id_selector
{
public:
	struct selector_ticket
	{
		selector_client* client;
		bool fulfilled = false;
		bool has_result = false;
		uint32_t id;
	};

private:
	std::list<selector_ticket> tickets_;
	dodo::framebuffer::framebuffer_rr framebuffer_;
	const int width_;
	const int height_;
	std::optional<std::list<selector_ticket>::iterator> start_ticket_;

public:
	id_selector(int widht, int height);

	[[nodiscard]] std::list<selector_ticket>::iterator push(selector_client *client);
	void clear();
	dodo::framebuffer::framebuffer_rr& framebuffer();
	void process(dodo::renderer &renderer, float x, float y);
	[[nodiscard]] std::list<selector_ticket>::iterator process(selector_client *client, dodo::renderer &renderer, float x, float y);
};

class selection_viewer : public gui::gui_window
{
	std::map<std::string, gui::gui_content*> content_;
	std::map<std::string, bool> filter_;

	void draw_window_contents() override;

public:
	selection_viewer();
	~selection_viewer() override;
	void set(std::string key, gui::gui_content *content);
	void clear();
	void clear(std::string key);
};

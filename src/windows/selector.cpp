#include "selector.h"
#include <optional>
#include <stdint.h>
#include "glm/fwd.hpp"
#include "imgui.h"

static void spread_non_zeros(uint32_t* arr, const int rows, const int cols)
{
	// turns an array like this:
	// 1 0 0 0 0 0
	// 0 0 0 0 0 3
	// 0 2 0 0 0 0
	// 0 0 0 0 0 0
	// 0 0 0 0 0 0
	// into an array like this:
	// 1 1 1 1 3 3
	// 1 2 2 3 3 3
	// 2 2 2 2 3 3
	// 2 2 2 2 3 3
	// 2 2 2 2 3 3

	for (int step = 0; step < std::max(rows, cols); ++step)
	{
		// Shift all non-zero elements to the right
		for (int i = 0; i < rows; i++)
		{
			for (int j = cols - 2; j >= 0; j--)
			{
				if (arr[i * cols + j] != 0 && arr[i * cols + (j + 1)] == 0)
					arr[i * cols + (j + 1)] = arr[i * cols + j];
			}
		}
		// Shift all non-zero elements to the left
		for (int i = 0; i < rows; i++)
		{
			for (int j = 1; j < cols; j++)
			{
				if (arr[i * cols + j] != 0 && arr[i * cols + (j - 1)] == 0)
					arr[i * cols + (j - 1)] = arr[i * cols + j];
			}
		}
		// Shift all non-zero elements up
		for (int i = 1; i < rows; i++)
		{
			for (int j = 0; j < cols; j++)
			{
				if (arr[i * cols + j] != 0 && arr[(i - 1) * cols + j] == 0)
					arr[(i - 1) * cols + j] = arr[i * cols + j];
			}
		}
		// Shift all non-zero elements down
		for (int i = rows - 2; i >= 0; i--)
		{
			for (int j = 0; j < cols; j++)
			{
				if (arr[i * cols + j] != 0 && arr[(i + 1) * cols + j] == 0)
					arr[(i + 1) * cols + j] = arr[i * cols + j];
			}
		}
	}
}

id_selector::id_selector(int widht, int height)
	: framebuffer_(widht, height, GL_R32UI, GL_DEPTH_COMPONENT), width_(widht), height_(height)
{
	framebuffer_.bind();
	glClearColor(0, 0, 0, 0);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

std::list<id_selector::selector_ticket>::iterator id_selector::push(selector_client *client)
{
	tickets_.push_back({client, false, false, 0});
	if (!start_ticket_.has_value())
	{
		start_ticket_ = --tickets_.end();
	}
	return --tickets_.end();
}

void id_selector::clear()
{
	start_ticket_ = {};
}

dodo::framebuffer::framebuffer_rr& id_selector::framebuffer()
{
	return framebuffer_;
}

std::list<id_selector::selector_ticket>::iterator id_selector::process(selector_client *client, dodo::renderer &renderer, float x, float y)
{
	clear();
	auto ticket = push(client);
	process(renderer, x, y);
	clear();
	return ticket;
}

void id_selector::process(dodo::renderer &renderer, float x, float y)
{
	if (!start_ticket_.has_value())
	{
		return;
	}

	framebuffer_.bind();
	glClearColor(0, 0, 0, 0);
	glClear(GL_COLOR_BUFFER_BIT);
	uint32_t i = 1;
	for (auto ticket = start_ticket_.value(); ticket != tickets_.end(); ++ticket)
	{
		ticket->client->draw_selector_ids(renderer, i++ << 27);
	}

	static constexpr float sample_size = 64;
	static uint32_t click_buffer_sample[size_t(sample_size * sample_size)];
	const glm::ivec2 sample_rect_pos = {
		static_cast<GLint>(std::clamp(x - sample_size / 2.f, 0.f, width_ - sample_size)),
		static_cast<GLint>(std::clamp(y - sample_size / 2.f, 0.f, height_ - sample_size))
	};
	glReadPixels(sample_rect_pos.x, sample_rect_pos.y, sample_size, sample_size,
		GL_RED_INTEGER, GL_UNSIGNED_INT, static_cast<void*>(click_buffer_sample));
	spread_non_zeros(click_buffer_sample, sample_size, sample_size);
	const glm::ivec2 relative_coords = {
		static_cast<int>(x) - sample_rect_pos.x,
		static_cast<int>(y) - sample_rect_pos.y
	};
	const uint32_t clicked_value = click_buffer_sample[relative_coords.y * int(sample_size) + relative_coords.x];

	i = 1;
	for (auto ticket = start_ticket_.value(); ticket != tickets_.end(); ++ticket)
	{
		ticket->fulfilled = true;
		if (i++ == clicked_value >> 27)
		{
			ticket->id = clicked_value & 0b00000111'11111111'11111111'11111111;
			ticket->has_result = true;
		}
	}

	glClear(GL_DEPTH_BUFFER_BIT);
}

selection_viewer::selection_viewer()
	: gui::gui_window("Inspector")
{
}
selection_viewer::~selection_viewer()
{
	clear();
}
void selection_viewer::set(std::string key, gui::gui_content *content)
{
	content_[key] = content;
	filter_.insert({key, true});
}
void selection_viewer::clear()
{
	for (auto& [key, value] : content_)
	{
		delete value;
	}
	content_.clear();
}
void selection_viewer::clear(std::string key)
{
	if (auto it = content_.find(key); it != content_.end())
	{
		delete it->second;
		content_.erase(it);
	}
}
void selection_viewer::draw_window_contents()
{
	ImGui::Text("Right click into the view");
	bool first = true;
	for (auto &[key, val] : filter_)
	{
		if (!first)
			ImGui::SameLine();
		first = false;
		ImGui::Checkbox(key.c_str(), &val);
	}
	for (auto &it : content_)
	{
		if (filter_.at(it.first))
		{
			ImGui::SeparatorText(it.first.c_str());
			it.second->draw();
		}
	}
}

#include <utility>
#include <vector>
#include "gui.h"
#include "imgui.h"

class debug_window : public gui::gui_window
{
	std::vector<std::pair<gui::clients::debug *, const char *>> clients_;

public:
	debug_window() : gui::gui_window("Debug", true, false) {}

	void draw_window_contents() override
	{
		for (auto [client, header] : clients_)
		{
			if (header != nullptr) ImGui::SeparatorText(header);
			//if (header == nullptr || ImGui::CollapsingHeader(header))
			client->draw_debug_gui();
		}
		clients_.clear();
	}
	void push(gui::clients::debug *client, const char *header = nullptr)
	{
		if (client != nullptr)
			clients_.emplace_back(client, header);
	}
};

class settings_window : public gui::gui_window
{
	std::vector<std::pair<gui::clients::settings *, const char *>> clients_;

public:
	settings_window() : gui::gui_window("Settings", true, false) {}

	void draw_window_contents() override
	{
		for (auto [client, header] : clients_)
		{
			if (header != nullptr) ImGui::SeparatorText(header);
			// if (header == nullptr || ImGui::CollapsingHeader(header))
			client->draw_settings_gui();
		}
		clients_.clear();
	}
	void push(gui::clients::settings *client, const char *header = nullptr)
	{
		if (client != nullptr)
			clients_.emplace_back(client, header);
	}
};

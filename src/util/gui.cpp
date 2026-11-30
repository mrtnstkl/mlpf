#include "gui.h"

#include "imgui.h"



void gui::gui_help_marker(const char* desc, bool same_line)
{
	if (same_line) ImGui::SameLine();
	ImGui::TextDisabled("(?)");
	if (ImGui::IsItemHovered())
	{
		ImGui::BeginTooltip();
		ImGui::PushTextWrapPos(ImGui::GetFontSize() * 35.0f);
		ImGui::TextUnformatted(desc);
		ImGui::PopTextWrapPos();
		ImGui::EndTooltip();
	}
}

void gui::draw_gui_content_as_window(gui_content& gui, const char* title)
{
	ImGui::Begin(title);
	gui.draw();
	ImGui::End();
}

gui::gui_window::gui_window(const char* title, bool closable, bool start_closed)
	: closable_(closable), title_(title), open_(!start_closed)
{
}

void gui::gui_window::draw()
{
	if (!closable_)
	{
		ImGui::Begin(title_);
		draw_window_contents();
		ImGui::End();
	}
	else if (open_)
	{
		if (ImGui::Begin(title_, &open_))
			draw_window_contents();
		ImGui::End();
	}
}

void gui::gui_window::show()
{
	open_ = true;
}

void gui::gui_window::hide()
{
	open_ = false;
}

const char* gui::gui_window::title() const
{
	return title_;
}

bool gui::gui_window::hidden() const
{
	return !open_;
}
gui::log::color gui::log::pase_hex(char c)
{
	if (c >= '0' && c <= '9')
		return color(c - '0');
	if (c >= 'a' && c <= 'f')
		return color(c - 'a' + 10);
	return white;
}
char gui::log::hexify(color c)
{
	if (c < 10)
		return '0' + c;
	return 'a' + c - 10;
}
void gui::log::draw()
{
	static std::string line;
	while (std::getline(input_buffer_, line))
	{
		if (line[0] == '^' && line.size() >= 2)
			log_messages_.emplace_back(std::move(line).substr(2), pase_hex(line[1]));
		else
			log_messages_.emplace_back(std::move(line), white);
	}
	for (const auto &[message, color] : log_messages_)
	{
		ImGui::TextColored(color_table[color], "%s", message.c_str());
	}
}
void gui::log::clear()
{
	input_buffer_.str("");
	input_buffer_.clear();
	log_messages_.clear();
}

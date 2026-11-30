#pragma once
#include <atomic>
#include <cstddef>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "imgui.h"

#define MLPF_TOOLTIP(desc) if (ImGui::IsItemHovered()) { ImGui::BeginTooltip(); ImGui::PushTextWrapPos(ImGui::GetFontSize() * 25.0f); ImGui::TextUnformatted(desc); ImGui::PopTextWrapPos(); ImGui::EndTooltip(); }

namespace gui
{
	class scoped_stack_id
	{
	public:
		scoped_stack_id(const void* address)
		{
			ImGui::PushID((size_t)address);
		}
		scoped_stack_id(int id)
		{
			ImGui::PushID(id);
		}
		~scoped_stack_id()
		{
			ImGui::PopID();
		}
	};

	class drawable
	{
	protected:
		inline static std::atomic_int gui_id_counter_{0};
		int gui_id_ = ++gui_id_counter_;
	public:
		virtual ~drawable() = default;
		virtual void draw() = 0;
	};

	class gui_content : public drawable
	{
	public:
		void draw() override = 0;
	};

	class gui_window : public drawable
	{
		const bool closable_;
		const char* title_;

		bool open_;

	protected:
		virtual void draw_window_contents() = 0;

	public:
		explicit gui_window(const char* title, bool closable = true, bool start_closed = false);
		~gui_window() override = default;

		void draw() override;

		void show();
		void hide();

		const char* title() const;

		bool hidden() const;
	};


	void gui_help_marker(const char* desc, bool same_line = true);

	void draw_gui_content_as_window(gui_content& gui, const char* title = nullptr);

	void set_imgui_style(ImVec4* colors);

	namespace clients
	{
		struct debug
		{
			virtual void draw_debug_gui() = 0;
		};
		struct settings
		{
			virtual void draw_settings_gui() = 0;
		};
	}

	class log : public gui_content
	{
	public:
		enum color : uint8_t
		{
			grey = 0,
			light_grey,
			red,
			light_red,
			green,
			light_green,
			yellow,
			light_yellow,
			blue,
			light_blue,
			purple,
			light_purple,
			cyan,
			light_cyan,
			white,
			black
		};
	private:
		std::stringstream input_buffer_;
		std::vector<std::pair<std::string, color>> log_messages_;

		static color pase_hex(char c);
		static char hexify(color c);

		static inline ImVec4 color_table[16] = {
			ImVec4(0.5f, 0.5f, 0.5f, 1.0f),
			ImVec4(0.7f, 0.7f, 0.7f, 1.0f),
			ImVec4(1.0f, 0.0f, 0.0f, 1.0f),
			ImVec4(1.0f, 0.5f, 0.5f, 1.0f),
			ImVec4(0.0f, 1.0f, 0.0f, 1.0f),
			ImVec4(0.5f, 1.0f, 0.5f, 1.0f),
			ImVec4(1.0f, 1.0f, 0.0f, 1.0f),
			ImVec4(1.0f, 1.0f, 0.5f, 1.0f),
			ImVec4(0.0f, 0.0f, 1.0f, 1.0f),
			ImVec4(0.5f, 0.5f, 1.0f, 1.0f),
			ImVec4(1.0f, 0.0f, 1.0f, 1.0f),
			ImVec4(1.0f, 0.5f, 1.0f, 1.0f),
			ImVec4(0.0f, 1.0f, 1.0f, 1.0f),
			ImVec4(0.5f, 1.0f, 1.0f, 1.0f),
			ImVec4(1.0f, 1.0f, 1.0f, 1.0f),
			ImVec4(0.0f, 0.0f, 0.0f, 1.0f),
		};

	public:
		void draw() override;
		void clear();
		template<typename T>
		log& operator<<(const T& t)
		{
			input_buffer_ << t;
			return *this;
		}
		log& operator<<(const color& c)
		{
			input_buffer_ << "^" << hexify(c);
			return *this;
		}
	};
}

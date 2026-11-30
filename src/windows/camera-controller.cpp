#include "camera-controller.h"

#include <algorithm>
#include <iostream>

#include "Camera.h"
#include "geo.h"
#include "imgui.h"
#include "json.hpp"
#include "message-bus.h"

void camera_track::calculate_move_vector()
{
	move_vector_ = glm::normalize(end_position_ - start_position_) / geo::degree_distance;
}

camera_track::camera_track(glm::vec3 start, glm::vec3 end, float speed)
	: camera_track(start, end, end + (end - start), speed)
{
	lock_camera_ = false;
}

camera_track::camera_track(glm::vec3 start, glm::vec3 end, glm::vec3 target, float speed)
	: start_position_(start), end_position_(end), target_position_(target), speed_(speed * geo::degree_distance)
{
	dolly_position_ = start_position_;
	calculate_move_vector();
	lock_camera_ = true;
}

glm::vec3 camera_track::start_pos() const
{
	return start_position_;
}

glm::vec3 camera_track::end_pos() const
{
	return end_position_;
}

glm::vec3 camera_track::target_pos() const
{
	return target_position_;
}

void camera_track::set_start(glm::vec3 start)
{
	start_position_ = start;
	calculate_move_vector();
}

void camera_track::set_end(glm::vec3 end)
{
	end_position_ = end;
	calculate_move_vector();
}

void camera_track::set_target(glm::vec3 target)
{
	target_position_ = target;
}

void camera_track::set_speed(float speed)
{
	speed_ = speed;
}

void camera_track::stop()
{
	running_ = false;
}

void camera_track::start(bool lock_to_framerate)
{
	lock_to_framerate_ = lock_to_framerate;
	dolly_position_ = start_position_;
	last_update_ = std::chrono::steady_clock::now();
	running_ = true;
}

bool camera_track::running()
{
	return running_;
}

glm::vec3 camera_track::get_position()
{
	if (!running_)
		return dolly_position_;
	const auto now = std::chrono::steady_clock::now();
	const float delta = std::chrono::duration<float>(now - last_update_).count();
	last_update_ = now;
	glm::vec3 next = dolly_position_ + move_vector_ * speed_ * (lock_to_framerate_ ? 0.016666f : delta);

	// if we overshoot the end position, set position to the end position
	if (glm::dot(next - dolly_position_, end_position_ - dolly_position_) < 0)
	{
		if (loop_)
		{
			next = start_position_;
			message_bus::send<"labels", "clean-labels">();
		}
		else
		{
			next = end_position_;
			running_ = false;
		}
	}
	dolly_position_ = next;
	return dolly_position_;
}

void camera_track::update_camera(dodo::perspective_camera& camera)
{
	camera.set_position(get_position());
	if (lock_camera_ && camera.position() != target_position_)
		camera.look_at(target_position_);
}

void camera_controller::parse_positions_file()
{
	positions_.clear();
	try
	{
		std::ifstream file(positions_file_);
		auto json = nlohmann::json::parse(file);
		for (auto it = json.begin(); it != json.end(); ++it)
		{
			positions_.emplace_back(it.key(),
				geo::real_to_world(it.value()[0].get<float>(), it.value()[1].get<float>(), it.value()[2].get<float>()));
		}
		std::sort(positions_.begin(), positions_.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
	}
	catch (nlohmann::json::exception& e)
	{
		std::cerr << "Error parsing positions file: " << e.what() << std::endl;
	}
}

void camera_controller::draw_window_contents()
{
	ImGui::SeparatorText("Positions");
	if (ImGui::Button("reload##positions"))
		parse_positions_file();
	ImGui::SameLine();
	ImGui::Checkbox("Lock Position", &gui_.lock_position);
	ImGui::SameLine();
	ImGui::Checkbox("Lock Target", &gui_.lock_target);
	ImGui::SliderFloat("pos shift", &gui_.position_offset, 0, 30, "%.2f km");
	ImGui::SliderFloat("target shift", &gui_.target_offset, -20, 10, "%.2f km");
	if (ImGui::BeginTable("positions-table", 2, ImGuiTableFlags_Resizable | ImGuiTableFlags_Borders | ImGuiTableFlags_ScrollY, ImVec2(0.0f, ImGui::GetTextLineHeightWithSpacing() * 8)))
	{
		ImGui::TableSetupScrollFreeze(0, 1);
		ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthFixed);
		ImGui::TableSetupColumn("Target", ImGuiTableColumnFlags_WidthStretch);
		ImGui::TableHeadersRow();
		for (size_t i = 0; i < positions_.size(); ++i)
		{
			ImGui::PushID(i);
			const auto& [name, pos] = positions_[i];
			bool is_target = i == gui_.selected_target;
			ImGui::TableNextColumn();
			if (ImGui::Selectable(name.c_str()))
			{
				gui_.selected_position = i;
				camera_->set_position(pos + glm::vec3{0, gui_.position_offset, 0});
				if (gui_.selected_target >= 0 && gui_.selected_target < positions_.size() && gui_.selected_target != i)
					camera_->look_at(positions_[gui_.selected_target].second + glm::vec3{0, gui_.target_offset, 0});
			}
			ImGui::TableNextColumn();
			if (ImGui::Selectable(is_target ? "(default target)" : ""))
			{
				gui_.selected_target = i;
				target_position_ = pos + glm::vec3{0, gui_.target_offset, 0};
				if (camera_->position() != target_position_)
					camera_->look_at(target_position_);
			}
			ImGui::PopID();
		}
		ImGui::EndTable();
	}

	ImGui::SeparatorText("Camera Track");
	ImGui::Text("Start");
	ImGui::SameLine();
	if (ImGui::Button("set##start"))
		set_start(camera_->position());
	ImGui::SameLine();
	if (ImGui::Button("goto##start"))
		camera_->set_position(start_position_);
	ImGui::SameLine();
	ImGui::Text("(%.2f, %.2f, %.2f)", start_position_.x, start_position_.y, start_position_.z);
	ImGui::Text("End  ");
	ImGui::SameLine();
	if (ImGui::Button("set##end"))
		set_end(camera_->position());
	ImGui::SameLine();
	if (ImGui::Button("goto##end"))
		camera_->set_position(end_position_);
	ImGui::SameLine();
	ImGui::Text("(%.2f, %.2f, %.2f)", end_position_.x, end_position_.y, end_position_.z);

	ImGui::SeparatorText("Animation");
	if (running_)
	{
		if (ImGui::Button("  Pause  "))
			running_ = false;
	}
	else if (dolly_position_ == start_position_ || dolly_position_ == end_position_)
	{
		if (ImGui::Button("  Start  "))
		{
			running_ = true;
			dolly_position_ = start_position_;
		}
	}
	else
	{
		if (ImGui::Button("  Resume "))
			running_ = true;
	}
	ImGui::SameLine();
	if (ImGui::Button("Reset"))
	{
		dolly_position_ = start_position_;
		camera_->set_position(dolly_position_);
		message_bus::send<"labels", "clean-labels">();
	}
	ImGui::SameLine();
	ImGui::Checkbox("Loop", &loop_);
	float speed = speed_ / geo::degree_distance;
	if (ImGui::SliderFloat("Speed", &speed, 0.0f, 50.0f, "%.3fkm/s"))
		set_speed(speed * geo::degree_distance);

	ImGui::Text("Mount Position: (%.2f, %.2f, %.2f)", dolly_position_.x, dolly_position_.y, dolly_position_.z);
	ImGui::Text("Track Progress: %.2f%%", 100 * glm::distance(dolly_position_, start_position_) / glm::distance(start_position_, end_position_));
	ImGui::Spacing();
}

void camera_controller::draw_settings_gui()
{
	ImGui::InputText("Positions Source", positions_file_, sizeof(positions_file_));
}

void camera_controller::draw()
{
	if (running())
	{
		lock_camera_ = gui_.lock_target;
		update_camera(*camera_);
	}
	else
	{
		if (gui_.lock_position && gui_.selected_position >= 0 && gui_.selected_position < positions_.size())
			camera_->set_position(positions_[gui_.selected_position].second + glm::vec3{0, gui_.position_offset, 0});
		if (gui_.lock_target && gui_.selected_target >= 0 && gui_.selected_target < positions_.size())
			camera_->look_at(positions_[gui_.selected_target].second + glm::vec3{0, gui_.target_offset, 0});
		last_update_ = std::chrono::steady_clock::now();
	}
	while (auto msg = mailbox_.receive())
	{
		switch (msg)
		{
		case "lock-toggle"_hash:
			gui_.lock_target = !gui_.lock_target;
			break;
		case "pause-play"_hash:
			if (camera_->position() == end_position_)
				start();
			else
				running_ = !running_;
			break;
		case "stop"_hash:
			running_ = false;
		}
	}
	gui::gui_window::draw();
}

camera_controller::camera_controller(std::shared_ptr<dodo::perspective_camera> camera, glm::vec3 start, glm::vec3 end, float speed)
	: camera_track(start, end, speed), gui::gui_window("Camera"), camera_(camera)
{
	parse_positions_file();
}

glm::vec3 camera_controller::start_position()
{
	return start_position_;
}

glm::vec3 camera_controller::end_position()
{
	return end_position_;
}

#pragma once

#include <memory>
#include <vector>
#include <chrono>

#include "Camera.h"
#include "glm/ext/vector_float3.hpp"
#include "glm/fwd.hpp"

#include "gui.h"
#include "message-bus.h"


class camera_track
{
protected:
	glm::vec3 dolly_position_;
	glm::vec3 start_position_, end_position_;
	glm::vec3 target_position_;
	float speed_;
	glm::vec3 move_vector_;
	bool running_ = false;
	bool loop_ = true;
	bool lock_camera_ = false;
	bool lock_to_framerate_ = false;

	std::chrono::time_point<std::chrono::steady_clock> last_update_;

	void calculate_move_vector();

public:
	camera_track(glm::vec3 start, glm::vec3 end, float speed);
	camera_track(glm::vec3 start, glm::vec3 end, glm::vec3 target, float speed);

	glm::vec3 start_pos() const;
	glm::vec3 end_pos() const;
	glm::vec3 target_pos() const;

	void set_start(glm::vec3 start);
	void set_end(glm::vec3 end);
	void set_target(glm::vec3 target);
	void set_speed(float speed);

	void stop();
	void start(bool lock_to_framerate = false);
	bool running();
	glm::vec3 get_position();
	void update_camera(dodo::perspective_camera& camera);
};

class camera_controller : public camera_track, public gui::gui_window, public gui::clients::settings
{
	char positions_file_[128] = "data/positions.json";

	std::shared_ptr<dodo::perspective_camera> camera_;
	mailbox mailbox_{"animation"};

	std::vector<std::pair<std::string, glm::vec3>> positions_;
	struct
	{
		int selected_position = -1;
		int selected_target = -1;
		float position_offset = 10;
		float target_offset = 0;
		bool lock_position = false;
		bool lock_target = false;
	} gui_;

	void parse_positions_file();

protected:
	void draw_window_contents() override;
	void draw_settings_gui() override;

public:
	camera_controller(std::shared_ptr<dodo::perspective_camera> camera, glm::vec3 start, glm::vec3 end, float speed);
	void draw() override;
	glm::vec3 start_position();
	glm::vec3 end_position();
};

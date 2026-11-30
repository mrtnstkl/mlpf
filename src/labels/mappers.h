#pragma once

#include <functional>
#include <utility>

#include "glm/fwd.hpp"

#include "label.h"


namespace mappers
{
	using float_pair = std::pair<float, float>;
	using mapper_function = std::function<float_pair(const label&)>;

	mapper_function mock_mapper(float x = 0, float y = 0);
	mapper_function frustum_only_mapper(float screen_width, float screen_height, glm::mat4 camera_matrix);
	mapper_function screenspace_mapper(float screen_width, float screen_height, glm::mat4 camera_matrix, float offset = 0, float leader_scale = 0);
}

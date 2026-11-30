#include "mappers.h"

#include "glm/ext/matrix_float4x4.hpp"

#include "geo.h"


mappers::mapper_function mappers::mock_mapper(float x, float y)
{
	return [=](const label &) { return std::make_pair(x, y); };
}

mappers::mapper_function mappers::frustum_only_mapper(float screen_width, float screen_height, glm::mat4 camera_matrix)
{
	return [=](const label &v) -> std::pair<float, float>
	{
		static float modf_dump;
		const glm::vec3 world_pos = {
			std::modf(v.x, &modf_dump) * geo::degree_distance,
			v.y * geo::degree_distance,
			std::modf(v.z, &modf_dump) * -geo::degree_distance};
		const glm::vec4 clip_space_pos = camera_matrix * glm::vec4(world_pos, 1.0);
		if (clip_space_pos.w <= 0.f)
			return std::make_pair(INFINITY, INFINITY); // label is behind the camera
		// perform perspective divide to transform to NDC
		const glm::vec3 ndc_space_pos = glm::vec3(clip_space_pos) / clip_space_pos.w;
		constexpr float f = 1.f;
		if (ndc_space_pos.x < -f || ndc_space_pos.x > f || ndc_space_pos.y < -f || ndc_space_pos.y > f)
			return std::make_pair(INFINITY, INFINITY);
		// transform NDC space [-1, 1] range into screen space [0, screen_size]
		return std::make_pair((ndc_space_pos.x + 1.f) / 2.f * screen_width - v.w / 2.f,
							  (1.f - ndc_space_pos.y) / 2.f * screen_height - v.h / 2.f);
	};
}

mappers::mapper_function mappers::screenspace_mapper(float screen_width, float screen_height, glm::mat4 camera_matrix, float offset, float leader_scale)
{
	return leader_scale == 0.f
	? (mapper_function) [=](const label &v) -> std::pair<float, float>
	{
		const glm::vec3 world_pos = {
			v.x * geo::degree_distance,
			v.y * geo::degree_distance,
			v.z * -geo::degree_distance};
		const glm::vec4 clip_space_pos = camera_matrix * glm::vec4(world_pos, 1.0);
		if (clip_space_pos.w <= 0.f)
			return std::make_pair(INFINITY, INFINITY); // label is behind the camera
		// perform perspective divide to transform to NDC
		const glm::vec3 ndc_space_pos = glm::vec3(clip_space_pos) / clip_space_pos.w;
		// transform NDC space [-1, 1] range into screen space [0, screen_size]
		return std::make_pair((ndc_space_pos.x + 1.f) / 2.f * screen_width,
							  (1.f - ndc_space_pos.y) / 2.f * screen_height + offset);
	}
	: [=](const label &v) -> std::pair<float, float>
	{
		const glm::vec3 world_pos = {
			v.x * geo::degree_distance,
			v.y * geo::degree_distance + std::pow(v.distance * geo::degree_distance, 2.f) * leader_scale,
			v.z * -geo::degree_distance};
		const glm::vec4 clip_space_pos = camera_matrix * glm::vec4(world_pos, 1.0);
		if (clip_space_pos.w <= 0.f)
			return std::make_pair(INFINITY, INFINITY); // label is behind the camera
		// perform perspective divide to transform to NDC
		const glm::vec3 ndc_space_pos = glm::vec3(clip_space_pos) / clip_space_pos.w;
		// transform NDC space [-1, 1] range into screen space [0, screen_size]
		return std::make_pair((ndc_space_pos.x + 1.f) / 2.f * screen_width,
							  (1.f - ndc_space_pos.y) / 2.f * screen_height + offset);
	};


}

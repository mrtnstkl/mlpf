#pragma once

#include "Mesh.h"
#include "Model.h"
#include "Camera.h"

class frustum_model : public dodo::model
{
	float scale_;
	std::span<dodo::vertex_structs::vertex3_norm_uv> vertices_;
	glm::mat4 last_camera_matrix_ = glm::mat4(0);

	void update_mesh(float near, float far, float fov, float aspect_ratio);

public:
	frustum_model(float scale = 1.0f);

	void update(const dodo::perspective_camera &camera, float custom_far_plane = 0.f);
};

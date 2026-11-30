#include "renderer-utils.h"

void frustum_model::update_mesh(float near, float far, float fov, float aspect_ratio)
{
	constexpr glm::vec3 pos = {0, 0, 0};
	// vectors
	constexpr glm::vec3 up = {0, 1, 0};
	constexpr glm::vec3 view = {0, 0, -1};
	constexpr glm::vec3 right = {1, 0, 0};
	// Calculate centers of near and far planes
	const glm::vec3 near_center = pos + view * near;
	const glm::vec3 far_center = pos + view * far;
	// Calculate half heights and half widths of the near and far planes
	const float tan_fov = tan(glm::radians(fov) / 2.0f);
	const float near_height = tan_fov * near;
	const float near_width = near_height * aspect_ratio;
	const float far_height = tan_fov * far;
	const float far_width = far_height * aspect_ratio;

	const auto set_vertex_pos = [](dodo::vertex_structs::vertex3_norm_uv &vertex, const glm::vec3 &pos)
	{
		vertex.x = pos.x;
		vertex.y = pos.y;
		vertex.z = pos.z;
	};
	// Calculate corners of near plane
	set_vertex_pos(vertices_[0], near_center + up * near_height - right * near_width); // Top Left
	set_vertex_pos(vertices_[1], near_center + up * near_height + right * near_width); // Top Right
	set_vertex_pos(vertices_[2], near_center - up * near_height + right * near_width); // Bottom Right
	set_vertex_pos(vertices_[3], near_center - up * near_height - right * near_width); // Bottom Left
	// Calculate corners of far plane
	set_vertex_pos(vertices_[4], far_center + up * far_height - right * far_width); // Top Left
	set_vertex_pos(vertices_[5], far_center + up * far_height + right * far_width); // Top Right
	set_vertex_pos(vertices_[6], far_center - up * far_height + right * far_width); // Bottom Right
	set_vertex_pos(vertices_[7], far_center - up * far_height - right * far_width); // Bottom Left
	mesh_->write_buffers();
}
frustum_model::frustum_model(float scale) : dodo::model(nullptr), scale_(scale)
{
	auto *mesh = new dodo::standard_mesh;
	mesh->vertices().resize(8);
	mesh->set_vertex_count(8);
	mesh->indices() = {
		0, 1, 1, 2, 2, 3, 3, 0, // near plane
		4, 5, 5, 6, 6, 7, 7, 4, // far plane
		0, 4, 1, 5, 2, 6, 3, 7 // connections
	};
	mesh->set_index_count(24);
	vertices_ = mesh->vertex_view();
	mesh->write_buffers();
	set_mesh(mesh);
}
void frustum_model::update(const dodo::perspective_camera &camera, float custom_far_plane)
{
	if (last_camera_matrix_ != camera.camera_matrix())
	{
		last_camera_matrix_ = camera.camera_matrix();
		update_mesh(camera.near(), custom_far_plane > 0 ? camera.near() + custom_far_plane : camera.far(), camera.fov(), camera.aspect_ratio());
	}
	set_position(camera.position());
	set_orientation({camera.pitch(), -camera.yaw() - glm::pi<float>(), 0});
}

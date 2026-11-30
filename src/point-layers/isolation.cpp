#include "isolation.h"

#include <stdint.h>
#include "Mesh.h"
#include "binary-io.h"

#include "geo.h"
#include "timer.h"
#include "log.h"


std::vector<isolation_point> isolation_point::load_from_file(const char *path)
{
	std::vector<isolation_point> elements;
	std::ifstream file(path);
	uint32_t id_counter = 0;
	while (file.good())
	{
		try
		{
			isolation_point p;
			char ch;
			float discard;
			// latitude, longitude, elevation, ILP_latitude, ILP_longitude, isolation
			file >> p.lat >> ch >> p.lon >> ch >> p.height >> ch >> discard >> ch >> discard >> ch >> p.isolation;
			p.id = id_counter++;
			elements.push_back(std::move(p));
		}
		catch (...)
		{
		}
	}
	return elements;
}

std::vector<isolation_point> isolation_point::load_from_binary_file(const char *path)
{
	std::vector<isolation_point> elements;
	binary_reader file(path);
	uint32_t id_counter = 0;
	while (file.good())
	{
		try
		{
			isolation_point p;
			char ch;
			float discard;
			// latitude, longitude, elevation, ILP_latitude, ILP_longitude, isolation
			file.read(&p.lat, sizeof(float));
			file.read(&p.lon, sizeof(float));
			file.read(&p.height, sizeof(float));
			file.read(&discard, sizeof(float));
			file.read(&discard, sizeof(float));
			file.read(&p.isolation, sizeof(float));
			p.id = id_counter++;
			elements.push_back(std::move(p));
		}
		catch (...)
		{
		}
	}
	return elements;
}

void isolation_point::draw()
{
	ImGui::Text("%.4f lat, %.4f lon", lat, lon);
	ImGui::Text("%.0f m", height);
	ImGui::Text("%.0f m isolation", isolation * 1000.f);
}

void isolation_point::vertex_struct::configure_vao(GLuint vao, GLuint vbo, GLuint vib)
{
	// bind VAO
	glBindVertexArray(vao);

	// bind VBO
	glBindBuffer(GL_ARRAY_BUFFER, vbo);

	using namespace dodo::shader;

	// enable attributes
	// position (x, y, z)
	glEnableVertexAttribArray(input_locations::vertex_position);
	glVertexAttribPointer(input_locations::vertex_position, 3, GL_FLOAT, GL_FALSE, sizeof(vertex_struct), (void *)(offsetof(vertex_struct, x)));
	// vertex id
	glEnableVertexAttribArray(1);
	glVertexAttribIPointer(1, 1, GL_UNSIGNED_INT, sizeof(vertex_struct), (void *)offsetof(vertex_struct, id));
	// isolation
	glEnableVertexAttribArray(2);
	glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(vertex_struct), (void *)offsetof(vertex_struct, iso));

	// bind index buffer
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, vib);

	// unbind VAO, then VBO
	glBindVertexArray(NULL);
	glBindBuffer(GL_ARRAY_BUFFER, NULL);
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, NULL);
}


void isolation_points::generate_mesh()
{
	crop_to_last();
}

isolation_points::isolation_points(std::shared_ptr <std::vector <isolation_point>> dataset, glm::vec3 scale, dodo::shader::shader_program *markers_shader, dodo::shader::shader_program *id_shader)
	: point_collection<std::vector<isolation_point>>(dataset, scale, markers_shader), id_shader_(id_shader)
{
}

bool isolation_points::load_points(const char* path, bool binary)
{
	timer timer;
	*collection_ = binary ? isolation_point::load_from_binary_file(path) : isolation_point::load_from_file(path);
	MLPF_OUT << "iso points loaded (" << timer.get<std::chrono::milliseconds>() << "ms)" << std::endl;
	return !collection_->empty();
}

void isolation_points::crop_to_region(float lat, float lon, float lat_extent, float lon_extent)
{
	auto *mesh = new dodo::mesh<isolation_point::vertex_struct>;
	for (isolation_point &poi : *collection_)
	{
		if (poi.lat < lat || poi.lat > lat + lat_extent || poi.lon < lon || poi.lon > lon + lon_extent)
			continue;
		mesh->add_vertex({poi.lon, (poi.height / 1000.f) / geo::degree_distance, poi.lat, poi.id, poi.isolation});
	}
	mesh->allocate_buffers(GL_DYNAMIC_DRAW, GL_STATIC_DRAW);
	mesh->update_buffer_data(dodo::mesh_base::buffer_flags::vertex_buffer);
	vertex_model_.set_mesh(mesh);
}

void isolation_points::render_markers(dodo::renderer &renderer, dodo::texture &marker_texture)
{
	using flags = dodo::renderer::render_flags;
	renderer.prepare_state(flags::points | flags::blend);
	renderer.next_call(flags::points);
	markers_shader_->set_uniform<"color_texture">(marker_texture, 0);
	renderer.render_model(vertex_model_, *markers_shader_, true);
}

void isolation_points::draw_selector_ids(dodo::renderer &renderer, uint32_t id_offset)
{
	using flags = dodo::renderer::render_flags;
	renderer.prepare_state(flags::points, flags::blend);
	renderer.next_call(flags::points);
	id_shader_->set_uniform<"id_offset">(id_offset);
	renderer.render_model(vertex_model_, *id_shader_, true);
}

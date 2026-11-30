#include "hgt.h"

#include <cstdint>
#include <filesystem>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include <algorithm>

#include "Mesh.h"

#include "binary-io.h"
#include "geo.h"
#include "log.h"


bool hgt_data::load(const char* path, hgt_data& dest)
{
	std::stringstream filename;
	filename << std::filesystem::path(path).filename().string();
	char ns, ew;
	int lat, lon;
	filename >> ns >> lat >> ew >> lon;
	dest.lon = ns == 'N' ? lon : -lon;
	dest.lat = ew == 'E' ? lat : -lat;

	binary_reader reader(path);
	if (!reader.good())
	{
		std::cerr << "ERROR: could not open hgt file \"" << path << "\""<< std::endl;
		return false;
	}
	const auto file_size = reader.file_size();
	uint32_t resolution;
	// determine resolution
	switch (file_size)
	{
	case 2 * 1201 * 1201:
		resolution = 1201;
		break;
	case 2 * 3601 * 3601:
		resolution = 3601;
		break;
	default:
		// invalid
		std::cerr << "ERROR: hgt file \"" << path << "\" has an invalid size" << std::endl;
		return false;
	}
	dest.resolution = resolution;

	uint32_t i = 0;
	delete[] dest.data;
	dest.data = new uint32_t[resolution * resolution];
	uint32_t last_h = 0;
	while (reader.good() && i < resolution * resolution)
	{
		// hgt files are big-endian, so we need to rotate the bytes
		uint16_t h = reader.read<uint8_t>();
		h = (h << 8) | reader.read<uint8_t>();

		if (h >> 15) [[unlikely]] // quick and dirty fix for missing height values
			dest.data[i] = last_h;
		else
			last_h = dest.data[i] = h;
		++i;
	}
	return true;
}

hgt_data::~hgt_data() { delete[] data; }

void hgt_data::generate_mesh(dodo::standard_mesh &mesh) const
{
	auto indices = std::vector<uint32_t>(resolution * resolution);
	const float grid_size = 1.f / resolution;
	const float height_scale = 1.f / ((geo::earth_curcumference * 1000.f) / 360.f);

	std::string normal_cache_file = std::string(".cache/mlpf/normals/") + std::to_string(resolution) + "_" +
		std::to_string(lat) + "_" + std::to_string(lon) + ".cache";
	std::filesystem::create_directories(std::filesystem::path(normal_cache_file).parent_path());
	const bool cache_exists = std::filesystem::is_regular_file(normal_cache_file);

	// add veritces
	if (cache_exists)
	{
		binary_reader cache(normal_cache_file.c_str());
		for (uint32_t i = 0; i < resolution * resolution; ++i)
		{
			indices[i] = mesh.add_vertex(dodo::vertex_structs::vertex3_norm_uv{
				grid_size * (i % resolution), height_scale * data[i], grid_size * uint32_t(i / resolution) - 1.f,
				cache.read<float>(), cache.read<float>(), cache.read<float>(),
				grid_size * (i % resolution), 1.f - grid_size * uint32_t(i / resolution)});
		}
		cache.close();
		MLPF_OUT << "normals loaded from cache" << std::endl;
	}
	else
	{
		for (uint32_t i = 0; i < resolution * resolution; ++i)
		{
			indices[i] = mesh.add_vertex(dodo::vertex_structs::vertex3_norm_uv{
				grid_size * (i % resolution), height_scale * data[i], grid_size * uint32_t(i / resolution) - 1.f,
				0, 0, 0,
				grid_size * (i % resolution), 1.f - grid_size * uint32_t(i / resolution)});
		}
	}

	// add triangles
	for (uint32_t y = 0; y < resolution - 1; ++y)
	{
		for (uint32_t x = 0; x < resolution - 1; ++x)
		{
			mesh.add_triangle(indices[y * resolution + x + 1], indices[y * resolution + x], indices[(y + 1) * resolution + x]);
			mesh.add_triangle(indices[y * resolution + x + 1], indices[(y + 1) * resolution + x], indices[(y + 1) * resolution + x + 1]);
		}
	}
	if (!cache_exists)
	{
		MLPF_OUT << "generating normals" << std::endl;
		mesh.generate_normals();
		MLPF_OUT << "writing normals to cache" << std::endl;
		binary_writer cache(normal_cache_file.c_str());
		for (uint32_t i = 0; i < resolution * resolution; ++i)
		{
			auto &v = mesh.get_vertex(i);
			cache.write<float>(v.norm_x);
			cache.write<float>(v.norm_y);
			cache.write<float>(v.norm_z);
		}
		cache.close();
	}
}

dodo::standard_mesh hgt_data::generate_mesh() const
{
	dodo::standard_mesh mesh;
	generate_mesh(mesh);
	MLPF_OUT << "writing gpu buffer" << std::endl;
	mesh.write_buffers();
	return mesh;
}

uint32_t hgt_data::at(uint32_t x, uint32_t y) const { return data[y * resolution + x]; }

uint32_t hgt_data::at(float lat, float lon) const
{
	return data[std::clamp<uint32_t>((1.f - (lat - this->lat)) * resolution, 0, resolution - 1) * resolution +
				std::clamp<uint32_t>((lon - this->lon) * resolution, 0, resolution - 1)];
}

hgt_data::hgt_data(hgt_data &&other) : resolution(other.resolution), lat(other.lat), lon(other.lon), data(other.data)
{
	other.data = nullptr;
}

hgt_data &hgt_data::operator=(hgt_data &&other)
{
	resolution = other.resolution;
	lat = other.lat;
	lon = other.lon;
	data = other.data;
	other.data = nullptr;
	return *this;
}

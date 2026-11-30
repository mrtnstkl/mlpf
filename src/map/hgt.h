#pragma once

#include <cstdint>
#include "Mesh.h"

struct hgt_data
{
	uint32_t resolution = 0;
	float lat = 0.f, lon = 0.f;
	uint32_t* data = nullptr;

	hgt_data() = default;
	~hgt_data();

	hgt_data(const hgt_data &) = delete;
	hgt_data(hgt_data &&other);
	hgt_data &operator=(const hgt_data &) = delete;
	hgt_data &operator=(hgt_data &&other);

	static bool load(const char* path, hgt_data& dest);

	uint32_t at(uint32_t x, uint32_t y) const;
	uint32_t at(float lat, float lon) const;

	void generate_mesh(dodo::standard_mesh &mesh) const;
	dodo::standard_mesh generate_mesh() const;
};

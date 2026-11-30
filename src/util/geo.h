#pragma once

#include <cmath>
#include <numbers>
#include "glm/ext/vector_float3.hpp"


namespace geo
{
	// the earth's radius in kilometers
	constexpr float earth_radius = 6371;
	// the earth's circumference in kilometers
	constexpr float earth_curcumference = 40075;
	// the kilometers that are covered by degree of the earth's surface
	constexpr float degree_distance = earth_curcumference / 360;

	// computes the length in km of a circle of latitude
	inline float latitude_length(float lat)
	{
		return 2.f * std::numbers::pi * earth_radius * std::cos(lat * std::numbers::pi / 180.f);
	}
	inline float distance_to_degrees(float km)
	{
		return km / (earth_curcumference / 360.f);
	}
	inline float degrees_to_radians(float deg)
	{
		return (deg * std::numbers::pi / 180);
	}
	inline float haversine_distance(float lat1, float lng1, float lat2, float lng2)
	{
		// convert latitude and longitude from degrees to radians
		lat1 = degrees_to_radians(lat1);
		lng1 = degrees_to_radians(lng1);
		lat2 = degrees_to_radians(lat2);
		lng2 = degrees_to_radians(lng2);
		// haversine formula
		const float d_lat = lat2 - lat1;
		const float d_lng = lng2 - lng1;
		const float a = sin(d_lat / 2) * sin(d_lat / 2) + cos(lat1) * cos(lat2) * sin(d_lng / 2) * sin(d_lng / 2);
		const float c = 2 * atan2(sqrt(a), sqrt(1 - a));
		return earth_radius * c;
	}
	inline glm::vec3 real_to_world(float lat, float lon, float ele)
	{
		return {lon * degree_distance, ele / 1000, lat * -degree_distance};
	}
}

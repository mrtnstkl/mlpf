#include "point-collection.h"

cropable::cropable()
	: vertex_model_(new dodo::standard_mesh)
{
}

void cropable::crop_to_region(float lat, float lon, float lat_extent, float lon_extent)
{
	region_.lat = lat;
	region_.lon = lon;
	region_.lat_extent = lat_extent;
	region_.lon_extent = lon_extent;
}

void cropable::crop_to_last()
{
	crop_to_region(region_.lat, region_.lon, region_.lat_extent, region_.lon_extent);
}

void cropable::set_origin(float lat, float lon)
{
	const auto scale = vertex_model_.scaling();
	vertex_model_.set_position({-lon * scale.x, 0, -lat * scale.z});
}

dodo::model &cropable::model()
{
	return vertex_model_;
}

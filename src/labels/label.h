#pragma once

#include <vector>
#include <span>
#include <functional>
#include <cstdint>

struct label
{
// Not modified after load:
	float x, y, z;        // position of the peak in world space
	float u, v;           // texture coordinates in the label atlas
	float w, h;           // width and height of the label
	float importance = 0; // precomputed importance
	uint32_t id;

// Runtime state (modified during pipeline execution):
	float ss_x = 0, ss_y = 0; // screen-space coordinates of the label
	float distance = 0;       // distance of the peak to the viewer
	float weight = 0;         // calculated weight of the label
	float shift = 0;          // vertical translation of the label in screen space
	bool has_label = false;   // whether the peak's label is active
	bool had_label = false;   // whether the label was active in the previous frame
	int grace_period = 0;     // frame counter for the grace period
};

struct label_buffer
{
	using processor_function = std::function<void(std::span<label>)>;
	using ss_processor_function = processor_function;
	using ss_mapper_function = std::function<std::pair<float, float>(const label&)>;

	std::vector<label> all;
	std::span<label> partition; // the active partition

	label_buffer() = default;
	label_buffer(label_buffer&&) = default;
	label_buffer& operator=(label_buffer&&) = default;
	label_buffer(const label_buffer&);
	label_buffer& operator=(const label_buffer&);

	/**
	 * @brief	Resets the active partition to include the entire label buffer.
	 */
	void reset_partition();
	/**
	 * @brief	Shrinks the active partition to only include labels that have been marked as visible.
	 */
	void shrink_partition();
	/**
	 * @brief	Resets the active partition to include the entire label buffer and then shrinks it.
	 */
	void reshrink_partition();
};

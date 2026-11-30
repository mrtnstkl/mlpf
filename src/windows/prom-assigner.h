#pragma once

#include <vector>
#include "gui.h"
#include "isolation.h"
#include "peak.h"
#include "prominence.h"

class prom_assigner : public gui::gui_window
{

	peak_dataset &peaks_;
	isolation_points &isos_;
	prominence_points &proms_;

	struct 
	{
		float max_iso_distance = .2, max_prom_distance = .2;
		float min_iso_value = 0, min_prom_value = 0;
		bool dump_changes = false;
	} assignment_parameters_;

	struct
	{
		std::vector<float> x_axis, y_axis;
	} plot_;

	void draw_window_contents() override;

	void assign_iso_prom();

public:
	explicit prom_assigner(peak_dataset &peaks, isolation_points &isos, prominence_points &proms);
};

#include "prom-assigner.h"
#include <algorithm>
#include <array>
#include <fstream>
#include <iterator>
#include <span>
#include <utility>
#include <vector>
#include "geo.h"
#include "imgui.h"
#include "implot.h"
#include "isolation.h"
#include "peak.h"
#include "prominence.h"

void prom_assigner::draw_window_contents()
{
	// this is still very work in progress

	ImGui::Text("POIs: %zu", peaks_.all().size());
	ImGui::Text("Prom Points: %zu", std::distance(proms_.begin(), proms_.end()));
	ImGui::Text("Iso Points: %zu", std::distance(isos_.begin(), isos_.end()));

	ImGui::SeparatorText("Reload POI Dataset");
	static char path[128] = "data/pois/alps.jsonl";
	ImGui::InputText("path", path, sizeof(path));
	if (ImGui::Button("reload poi dataset"))
	{
		peaks_.load_from_file(path);
	}

	ImGui::SeparatorText("Assign Prominence Values");

	if (ImGui::TreeNode("parameters"))
	{
		ImGui::DragFloat("max_iso_distance", &assignment_parameters_.max_iso_distance, .001f);
		ImGui::DragFloat("max_prom_distance", &assignment_parameters_.max_prom_distance, .001f);
		ImGui::DragFloat("min_iso_value", &assignment_parameters_.min_iso_value);
		ImGui::DragFloat("min_prom_value", &assignment_parameters_.min_prom_value);
		ImGui::TreePop();
	}
	ImGui::Checkbox("dump changes", &assignment_parameters_.dump_changes);
	if (ImGui::Button("assign prominences"))
	{
		plot_.x_axis.clear();
		plot_.y_axis.clear();
		assign_iso_prom();
	}
	if (ImPlot::BeginPlot("Prominence: Before - After"))
	{
		const ImVec4 marker_color = ImPlot::GetColormapColor(1);
		ImPlot::PlotScatter("Prominences", plot_.x_axis.data(), plot_.y_axis.data(),
			static_cast<int>(plot_.x_axis.size()),
			{ImPlotProp_Marker, ImPlotMarker_Cross, ImPlotProp_MarkerSize, 5.0f,
			 ImPlotProp_MarkerFillColor, marker_color, ImPlotProp_MarkerLineColor, marker_color});
		ImPlot::EndPlot();
	}
}

void prom_assigner::assign_iso_prom()
{
	std::ofstream log_file;
	if (assignment_parameters_.dump_changes)
		log_file.open(".cache/mlpf/assignment_log.csv");

	struct bucket
	{
		std::vector<isolation_point> isos;
		std::vector<prominence_point> proms;
	};
	std::vector<peak*> pois;
	auto buckets = new std::array<std::array<bucket, 300>, 600>;
	for(auto & p : peaks_.all())
		pois.emplace_back(&p);

	// sort pois by descending elevation
	std::sort(pois.begin(), pois.end(), [](const peak* a, const peak* b) { return a->height > b->height; });

	// collect all isos and proms into buckets
	for (const isolation_point &ip : isos_)
	{
		if (ip.isolation > assignment_parameters_.min_iso_value)
			(*buckets)[ip.lat * 10.f][ip.lon * 10.f].isos.emplace_back(ip);
	}
	for (const prominence_point &pp : proms_)
	{
		if (pp.prominence > assignment_parameters_.min_prom_value)
			(*buckets)[pp.lat * 10.f][pp.lon * 10.f].proms.emplace_back(pp);
	}

	// iterate over the sorted pois
	for (peak* poi : pois)
	{
		const float iso_before = poi->isolation;
		const float prom_before = poi->prominence;

		// find closest iso and prom points in the vicinity
		size_t bucket_i = poi->lat * 10.f, bucket_j = poi->lon * 10.f;
		const auto bucket_kernel = {
			&(*buckets)[bucket_i - 1][bucket_j - 1],
			&(*buckets)[bucket_i - 1][bucket_j],
			&(*buckets)[bucket_i - 1][bucket_j + 1],
			&(*buckets)[bucket_i][bucket_j - 1],
			&(*buckets)[bucket_i][bucket_j],
			&(*buckets)[bucket_i][bucket_j + 1],
			&(*buckets)[bucket_i + 1][bucket_j - 1],
			&(*buckets)[bucket_i + 1][bucket_j],
			&(*buckets)[bucket_i + 1][bucket_j + 1],
		};
		std::pair<std::vector<isolation_point>*, std::vector<isolation_point>::iterator> closest_iso;
		std::pair<std::vector<prominence_point>*, std::vector<prominence_point>::iterator> closest_prom;
		float closest_iso_distance = INFINITY;
		float closest_prom_distance = INFINITY;
		for (auto* bucket : bucket_kernel)
		{
			for (auto it = bucket->isos.begin(); it != bucket->isos.end(); ++it)
			{
				const auto distance = geo::haversine_distance(it->lat, it->lon, poi->lat, poi->lon);
				if (distance < closest_iso_distance)
				{
					closest_iso_distance = distance;
					closest_iso = {&bucket->isos, it};
				}
			}
			for (auto it = bucket->proms.begin(); it != bucket->proms.end(); ++it)
			{
				const auto distance = geo::haversine_distance(it->lat, it->lon, poi->lat, poi->lon);
				if (distance < closest_prom_distance)
				{
					closest_prom_distance = distance;
					closest_prom = {&bucket->proms, it};
				}
			}
		}

		if (closest_prom_distance < assignment_parameters_.max_prom_distance)
		{
			poi->prominence = closest_prom.second->prominence;
			closest_prom.first->erase(closest_prom.second);
		}
		if (closest_iso_distance < assignment_parameters_.max_iso_distance)
		{
			poi->isolation = closest_iso.second->isolation;
			closest_iso.first->erase(closest_iso.second);
		}

		if (assignment_parameters_.dump_changes && (iso_before != 0.f || prom_before != 0.f))
		{
			log_file << poi->name << ';' << prom_before << ';' << poi->prominence << ';' << std::abs(prom_before - poi->prominence) << '\n' << std::flush;
			plot_.x_axis.push_back(prom_before);
			plot_.y_axis.push_back(poi->prominence);
		}
	}

	delete buckets;
}

prom_assigner::prom_assigner(peak_dataset &peaks, isolation_points &isos, prominence_points &proms)
	: gui::gui_window("Prom Assigner", true, true), peaks_(peaks), isos_(isos), proms_(proms)
{
}

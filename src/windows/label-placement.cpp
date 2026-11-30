#include "label-placement.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <memory>
#include <ranges>
#include <set>
#include <span>
#include <string>

#include "Camera.h"
#include "Framebuffer.h"
#include "gui.h"
#include "imgui.h"
#include "implot.h"
#include "label.h"
#include "map.h"
#include "mappers.h"
#include "message-bus.h"
#include "peak.h"
#include "pipeline-steps.h"
#include "pipeline.h"
#include "timer.h"

void label_placer::draw_window_contents()
{
	bool open;
	constexpr ImGuiTreeNodeFlags node_flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick | ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_FramePadding;
	constexpr ImGuiTreeNodeFlags node_flags_leaf = node_flags | ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_Bullet;
	constexpr ImGuiTreeNodeFlags node_flags_selected = node_flags | ImGuiTreeNodeFlags_Selected;
	constexpr ImGuiTreeNodeFlags node_flags_leaf_selected = node_flags_leaf | ImGuiTreeNodeFlags_Selected;
#define MLPF_TREENODE(label, var) \
	open = ImGui::TreeNodeEx(label, var ? node_flags_selected : node_flags, label " %s", var ? "- ACTIVE" : "");\
	if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) { var = !var; state_.master_bypass |= true; } void()
#define MLPF_TREENODE_LEAF(label, var) \
	ImGui::TreeNodeEx(label, var ? node_flags_leaf_selected : node_flags_leaf, label " %s", var ? "- ACTIVE" : "");\
	if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) { var = !var; state_.master_bypass |= true; } void()
#define MLPF_NODE_OPEN open

	// ========== General ==========
	ImGui::Checkbox("Master Toggle", &gui_.master_toggle);
	#ifdef MLPF_EXPERIMENTAL
	ImGui::SameLine();
	ImGui::Checkbox("Reactive", &gui_.only_on_move);
	#endif
	ImGui::Indent();
	ImGui::DragInt("Refresh Limit", &gui_.rate_limit, 1.f, 0, 1000, "%d ms");
	ImGui::Unindent();

	ImGui::Spacing();

	MLPF_TREENODE("Lerp", gui_.use_lerp);
	if (MLPF_NODE_OPEN)
	{
		ImGui::SliderFloat("time", &gui_.lerp_time, .1f, 3.f, "%.1f s");
		ImGui::SliderFloat("grow", &gui_.lerp_grow, .1f, 5.f, "%.2f");
		ImGui::SliderFloat("decay", &gui_.lerp_decay, .1f, 5.f, "%.2f");
		ImGui::TreePop();
	}

	MLPF_TREENODE("Label Limit (experimental)", gui_.use_label_cap);
	if (MLPF_NODE_OPEN)
	{
		#ifdef MLPF_EXPERIMENTAL
		temporal_.bypass |= ImGui::Checkbox("limit by coverage", &gui_.use_coverage_target);
		#endif
		if (gui_.use_coverage_target)
			state_.master_bypass |= ImGui::SliderFloat("Label Cap##coverage", &gui_.coverage_target, 0.f, .25f, "%.3f");
		else
			state_.master_bypass |= ImGui::DragInt("Label Cap", &gui_.label_cap, 1.f, 0, 300);
		ImGui::TreePop();
	}
	ImGui::Spacing();
	ImGui::Separator();

	// ========== Metrics ==========
	if (ImGui::CollapsingHeader("Metrics"))
	{
		#ifdef MLPF_EXPERIMENTAL
		if (ImGui::TreeNodeEx("detailed", ImGuiTreeNodeFlags_NoTreePushOnOpen))
		{
			for (auto [name, value] : metrics_)
				ImGui::Text("%s %zu us", name, value);
		}
		#endif
		ImGui::Spacing();
		ImGui::Text("Total           %zu us", metrics_total_);

		// ========== Debug ==========
		ImGui::SeparatorText("Debug");
		ImGui::Checkbox("Overlay", &gui_.debug_overlay);

		// vertex table
		if (ImGui::TreeNode("Buffer View"))
		{
			uint32_t total_weight = 0;
			ImGui::SliderInt("Table Height", &gui_.debug_table_height, 1, 50);
			ImGui::Checkbox("Active Only", &gui_.debug_table_only_active);
			constexpr ImGuiTableFlags flags = ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersOuter | ImGuiTableFlags_BordersV | ImGuiTableFlags_Resizable | ImGuiTableFlags_Reorderable | ImGuiTableFlags_Hideable;
			if (ImGui::BeginTable("vertex_table", 7, flags, ImVec2(0.0f, ImGui::GetTextLineHeightWithSpacing() * gui_.debug_table_height)))
			{
				ImGui::TableSetupScrollFreeze(0, 1); // Make top row always visible
				ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_None);
				ImGui::TableSetupColumn("Prominence", ImGuiTableColumnFlags_None);
				ImGui::TableSetupColumn("Importance", ImGuiTableColumnFlags_None);
				ImGui::TableSetupColumn("Distance", ImGuiTableColumnFlags_None);
				ImGui::TableSetupColumn("Weight", ImGuiTableColumnFlags_None);
				ImGui::TableSetupColumn("Visible", ImGuiTableColumnFlags_None);
				ImGui::TableSetupColumn("Grace", ImGuiTableColumnFlags_None);
				ImGui::TableHeadersRow();

				for (auto& v : pois_.get_buffer().all)
				{
					if (!v.has_label && gui_.debug_table_only_active)
						continue;
					total_weight += v.weight;
					ImGui::TableNextRow();
					auto& poi = pois_.get(v.id);
					ImGui::TableSetColumnIndex(0);
					ImGui::Text("%s", poi.name.c_str());
					ImGui::TableSetColumnIndex(1);
					ImGui::Text("%.0f", poi.prominence);
					ImGui::TableSetColumnIndex(2);
					ImGui::Text("%.3f", v.importance);
					ImGui::TableSetColumnIndex(3);
					ImGui::Text("%.3f", v.distance);
					ImGui::TableSetColumnIndex(4);
					ImGui::Text("%.3f", v.weight);
					ImGui::TableSetColumnIndex(5);
					ImGui::Text("%s", v.has_label ? "Y" : "n");
					ImGui::TableSetColumnIndex(6);
					ImGui::Text("%d", v.grace_period);
				}
				ImGui::EndTable();
			}
			ImGui::Text("Total Weight: %d", total_weight);
			ImGui::TreePop();
		}

		// label diff plot
		static size_t history = state_.label_diff_buffer_x.size();
		static size_t frame_count = 0;
		if (ImGui::TreeNode("Label Change Plot"))
		{
			const auto now = std::chrono::duration<float>(std::chrono::steady_clock::now() - state_.begin_tp).count();
			if (state_.last_label_diff >= 0)
			{
				state_.label_diff_buffer_x.insert(++frame_count);
				state_.label_diff_buffer_y.insert(state_.last_label_diff);
				state_.label_diff_buffer_timestamps.insert(now);
				state_.last_label_diff = -1;
			}
			std::span<float> label_diff_data = {state_.label_diff_buffer_y.data(), state_.label_diff_buffer_y.size()};
			float total = 0;
			float total_1_sec = 0;
			float total_1_sec_count = 0;
			size_t last_1_sec_index = 0;
			float last_1_sec_time = now;
			for (size_t i = 0; i < label_diff_data.size(); ++i)
			{
				total += label_diff_data[i];
				if (state_.label_diff_buffer_timestamps.data()[i] > now - 1.f)
				{
					total_1_sec += label_diff_data[i];
					total_1_sec_count += 1;
					if (state_.label_diff_buffer_timestamps.data()[i] < last_1_sec_time)
					{
						last_1_sec_time = state_.label_diff_buffer_timestamps.data()[i];
						last_1_sec_index = i;
					}
				}
			}
			const float average = total / state_.label_diff_buffer_y.fill_count();
			const float average_1_sec = total_1_sec / total_1_sec_count;
			if (ImPlot::BeginPlot("##label-change-plot", ImVec2(-1, 150)))
			{
				ImPlot::SetupAxes("", "change", ImPlotAxisFlags_NoTickLabels, ImPlotAxisFlags_LockMin);
				ImPlot::SetupAxisLimits(ImAxis_X1, float(frame_count) - history, frame_count, ImGuiCond_Always);
				ImPlot::SetupAxisLimits(ImAxis_Y1, 0, 10);
				ImPlot::PlotShaded("Changes", state_.label_diff_buffer_x.data(), state_.label_diff_buffer_y.data(),
					static_cast<int>(state_.label_diff_buffer_x.size()), 0.0,
					{ImPlotProp_FillAlpha, 0.8f, ImPlotProp_Offset, state_.label_diff_buffer_x.head_index()});
				ImPlot::PlotInfLines("Average", &average, 1, {ImPlotProp_Flags, ImPlotInfLinesFlags_Horizontal});
				ImPlot::PlotInfLines("1s Boundary", &state_.label_diff_buffer_x.data()[last_1_sec_index], 1);
				ImPlot::PlotInfLines("1s Average", &average_1_sec, 1, {ImPlotProp_Flags, ImPlotInfLinesFlags_Horizontal});
				ImPlot::EndPlot();
			}
			ImGui::Text("Average Changes per Frame, Second: %.3f  %.3f", average, average_1_sec);
			ImGui::SameLine();
			if (ImGui::Button("clear"))
			{
				state_.label_diff_buffer_x.clear();
				state_.label_diff_buffer_y.clear();
				state_.label_diff_buffer_timestamps.clear();
			}
			ImGui::TreePop();
		}

		// label counts
		#ifdef MLPF_EXPERIMENTAL
		if (ImGui::BeginTable("Label Counts", 3, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchSame))
		{
			int rendered_label_count = pois_.get_buffer().partition.size();
			int total_label_count = pois_.get_buffer().all.size();
			int active_label_count = 0;
			for (const auto& v : pois_.get_buffer().all)
				total_label_count += v.has_label ? 1 : 0;
			ImGui::TableSetupColumn("Rendered");
			ImGui::TableSetupColumn("Active");
			ImGui::TableSetupColumn("Total");
			ImGui::TableHeadersRow();
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::Text("%d", rendered_label_count);
			ImGui::TableSetColumnIndex(1);
			ImGui::Text("%d", active_label_count);
			ImGui::TableSetColumnIndex(2);
			ImGui::Text("%d", total_label_count);
			ImGui::EndTable();
		}
		#else
		int active_label_count = pois_.get_buffer().partition.size();
		ImGui::Text("Active Partition: %.3d", active_label_count);
		#endif
	}
	ImGui::Separator();

	// ========== Actions ==========
	#ifdef MLPF_EXPERIMENTAL
	if (ImGui::CollapsingHeader("Actions"))
	{
		if (ImGui::Selectable("Hide all"))
		{
			processors::label_setter(false)(pois_.get_buffer().all);
			pois_.get_buffer().reshrink_partition();
			pois_.update_buffer();
		}
		if (ImGui::Selectable("Unhide all"))
		{
			processors::label_setter(true)(pois_.get_buffer().all);
			pois_.get_buffer().reshrink_partition();
			pois_.update_buffer();
		}
		if (ImGui::Selectable("Hide Half"))
		{
			processors::random_hider(2)(pois_.get_buffer().all);
			pois_.get_buffer().reshrink_partition();
			pois_.update_buffer();
		}
		if (ImGui::Selectable("Prominence as Importance"))
		{
			processors::importance_setter(pois_)(pois_.get_buffer().all);
			pois_.update_buffer();
		}
		if (ImGui::Selectable("Equal Importance"))
		{
			for (auto &l : pois_.get_buffer().all)
				l.importance = 1.f;
			pois_.update_buffer();
		}
	}
	ImGui::Separator();
	#endif

	#ifdef MLPF_EXPERIMENTAL
	if (ImGui::CollapsingHeader("SAT Solver"))
	{
		temporal_.bypass |= gui_.export_conflict_graph |= ImGui::Button("export");
		ImGui::SameLine();
		if (ImGui::Button("invoke"))
		{
			const int status = std::system(
#ifdef _WIN32
				"wsl "
#endif
				"./vendor/maxhs data/states/graph_export.txt -printSoln > data/states/sat_solution.txt"
			);
			if (status != 0)
				gui_.sat_feedback = "SAT solver failed";
			else
				gui_.sat_feedback.clear();
		}
		if (!gui_.sat_feedback.empty())
			ImGui::Text("%s", gui_.sat_feedback.c_str());
	}
	ImGui::Separator();
	#endif

	// ========== Pipeline ==========
	if (ImGui::CollapsingHeader("Label Pipeline", ImGuiTreeNodeFlags_DefaultOpen))
	{
		for (auto& t : temporal_presets_)
		{
			if (ImGui::SmallButton(t.title()))
			{
				t.apply_to_pipeline(pipeline_, true);
				message_bus::send<"labels", "clean-labels">();
			}
			if (ImGui::IsItemHovered())
			{
				ImGui::BeginTooltip();
				t.draw();
				ImGui::EndTooltip();
			}
			ImGui::SameLine();
		}
		ImGui::Text("temporal presets");
		for (auto& s : scalefunc_presets_)
		{
			if (ImGui::SmallButton(s.title()))
				s.apply_to_pipeline(pipeline_, true);
			if (ImGui::IsItemHovered())
			{
				ImGui::BeginTooltip();
				s.draw();
				ImGui::EndTooltip();
			}
			ImGui::SameLine();
		}
		ImGui::Text("scalefunc presets");
		ImGui::Separator();
		#ifdef MLPF_EXPERIMENTAL
		ImGui::Checkbox("freeze inputs", &gui_.freeze_pipeline);
		ImGui::SameLine();
		#endif
		state_.master_bypass |= ImGui::Button("invoke");
		MLPF_TOOLTIP("Runs the pipeline once. Only has an effect if master toggle is off.");
		ImGui::SameLine();
		if (ImGui::Button("temporal reset"))
		{
			state_.master_bypass = true;
			message_bus::send<"labels", "clean-labels">();
		}
		MLPF_TOOLTIP("Resets the temporal state of all labels. Clears grace periods and persistence bonus.");
		ImGui::SameLine();
		pipeline_.draw();
	}

#undef MLPF_TREENODE
#undef MLPF_TREENODE_LEAF
#undef MLPF_NODE_OPEN
}

void label_placer::process_labels()
{
	if (!state_.master_bypass)
	{
		if (!gui_.master_toggle)
			return;
		if (gui_.only_on_move && state_.last_camera_matrix == camera_.camera_matrix())
			return;
		if (std::chrono::steady_clock::now() - state_.last_update < std::chrono::milliseconds(gui_.rate_limit))
			return;
	}

	state_.master_bypass = false;
	const auto delta_ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - state_.last_update).count();
	const bool is_still = state_.last_camera_matrix == camera_.camera_matrix();
	state_.last_update = std::chrono::steady_clock::now();
	state_.last_camera_matrix = camera_.camera_matrix();
	metrics_.clear();
	::timer timer;
	::timer total_timer;

	if (!gui_.freeze_pipeline) // condition deprecated, should always run
	{
		auto& pipeline_params = pipeline_.data();
		pipeline_params.camera_position = camera_.position();
		pipeline_params.camera_matrix = camera_.camera_matrix();
		pipeline_params.screen_dimensions = {dodo::framebuffer::get_default().width(), dodo::framebuffer::get_default().height()};
		if (gui_.use_lerp)
			pipeline_params.lerp_factor = std::clamp(
				pipeline_params.lerp_factor.value_or(0.f)
				+ (is_still ? -gui_.lerp_decay : gui_.lerp_grow) * (delta_ms / (1000.f * gui_.lerp_time)),
				0.f, 1.f);
		else
			pipeline_params.lerp_factor = std::nullopt;
	}

	pipeline_.reset(pois_.get_buffer());

	// === grace period ===
	auto grace_step = pipeline_.find_step<pipeline::grace>();
	assert(grace_step.has_value());
	const bool grace_active = grace_step->first->active;
	pipeline_.find_step<pipeline::grace_preprocessor>().value().first->active = grace_active;
	pipeline_.find_step<pipeline::lerp_adaptive_margin_label_alg>().value().first->post_reduce = !grace_active;

	// === label cap ===
	if (gui_.use_label_cap)
	{
		auto hook = pipeline_.insert_hook_after<pipeline::adaptive_margin_label_alg>("Label Cap", [cap = gui_.label_cap](label_buffer& labels)
		{
			if (labels.partition.size() <= cap)
				return;
			for (auto it = labels.partition.begin() + cap; it != labels.partition.end(); ++it)
				it->has_label = false;
		});
		assert(hook.has_value());
		hook.value()->single_use = true;
		hook.value()->post_reduce = true;
	}

	// === diff calculation ===
	static std::set<uint32_t> last_labels, current_labels, changed_labels;
	if (state_.last_label_diff < 0)
	{
		current_labels.clear();
		pipeline_.append_hook("Diff", [&](label_buffer& labels)
		{
			const float now = std::chrono::duration<float>(std::chrono::steady_clock::now() - state_.begin_tp).count();
			for (auto& v : labels.partition)
			{
				if (v.has_label)
					current_labels.insert(v.id);
			}
			changed_labels.clear();
			std::set_symmetric_difference(
				last_labels.begin(), last_labels.end(),
				current_labels.begin(), current_labels.end(),
				std::inserter(changed_labels, changed_labels.begin())
			);
			std::swap(last_labels, current_labels);
			// remove old events
			std::erase_if(state_.label_events, [cutoff = now - 1.5f](const auto& p) { return p.second < cutoff; });
			// enter new events
			for (auto id : changed_labels)
				state_.label_events.emplace(id, now);
			state_.last_label_diff = 0;
			for (auto key : changed_labels)
				state_.last_label_diff += state_.label_events.count(key) >= 2 ? 1 : 0;
		})->single_use = true;
	}

	if (gui_.export_conflict_graph)
	{
		gui_.export_conflict_graph = false;
		const auto alg = pipeline_.find_step<pipeline::adaptive_margin_label_alg>();
		assert(alg.has_value());
		auto graph_builder = std::make_unique<pipeline::utils::adaptive_margin_label_alg_graph_builder>(alg.value().second->scale_func);
		graph_builder->camera = camera_;
		graph_builder->output_path = "data/states/graph_export.txt";
		pipeline_.insert_step_before<pipeline::adaptive_margin_label_alg>(std::move(graph_builder)).value()->single_use = true;
	}

	pipeline_.process();


	// write vertex buffer
	timer.reset();
	pois_.update_buffer();
	metrics_.emplace_back("Buffer-Update  ", timer.get_and_reset<std::chrono::microseconds>());
	metrics_total_ = total_timer.get_and_reset<std::chrono::microseconds>();
}

void label_placer::process_messages()
{
	for (auto msg = mailbox_.receive(); msg; msg = mailbox_.receive())
	{
		switch (msg)
		{
		case "clean-labels"_hash:
			for (auto &v : pois_.get_buffer().all)
			{
				v.has_label = false;
				v.grace_period = 0;
				v.shift = 0;
			}
			state_.label_diff_buffer_x.clear();
			state_.label_diff_buffer_y.clear();
			break;
		case "run-pipeline"_hash:
			state_.master_bypass = true;
			process_labels();
			break;
		case "master-toggle"_hash:
			gui_.master_toggle = !gui_.master_toggle;
			break;
		case "reactive-toggle"_hash:
			gui_.only_on_move = !gui_.only_on_move;
			break;
		}
	}
}

void label_placer::draw_debug_gui()
{
	const auto mapper = mappers::screenspace_mapper(
		dodo::framebuffer::get_default().width(), dodo::framebuffer::get_default().height(),
		camera_.camera_matrix(), 0, pois_.leader_scale());
	auto* draw_list = ImGui::GetBackgroundDrawList();

	std::span<label> labels = pois_.get_buffer().all;
	constexpr auto red = IM_COL32(255, 0, 0, 200);
	constexpr auto green = IM_COL32(0, 255, 0, 200);
	constexpr auto blue = IM_COL32(0, 0, 255, 200);
	constexpr auto magenta = IM_COL32(255, 0, 255, 200);
	int i = labels.size();
	std::string txt;
	for (auto& l : labels | std::ranges::views::reverse)
	{
		txt = std::to_string(i--);
		const auto [x, y] = mapper(l);
		if (l.shift == 0)
		{
			const auto color = l.has_label ? green : red;
			if (!l.has_label)
				continue;
			draw_list->AddRect(ImVec2{x - l.w / 2.f, y - l.h / 2.f}, ImVec2{x + l.w / 2.f, y + l.h / 2.f}, color);
			draw_list->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2{x, y - l.h / 2.f}, color,
				&txt[0], &txt[0] + txt.size());
		}
		else
		{
			draw_list->AddRect(ImVec2{x - l.w / 2.f, y - l.h / 2.f}, ImVec2{x + l.w / 2.f, y + l.h / 2.f}, blue);
			draw_list->AddRect(ImVec2{x - l.w / 2.f, y - l.h / 2.f + l.shift}, ImVec2{x + l.w / 2.f, y + l.h / 2.f + l.shift}, magenta);
			draw_list->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2{x, y - l.h / 2.f + l.shift}, magenta,
				&txt[0], &txt[0] + txt.size());
		}
	}
}

label_placer::label_placer(peak_points& pois, label_pipeline& pipeline, map& map, dodo::perspective_camera& camera, GLFWwindow* window)
	: gui::gui_window("Label Pipeline", false), pois_(pois), pipeline_(pipeline), map_(map), camera_(camera), window_(window)
{
	for (int i = 0; i <= 6; ++i)
	{
		temporal_presets_.emplace_back(temporal_config::preset_config(i));
		scalefunc_presets_.emplace_back(scalefunc_config::preset_config(i));
	}
}

void label_placer::draw()
{
	gui::gui_window::draw();
	process_messages();
	process_labels();
	if (gui_.debug_overlay)
		draw_debug_gui();
}

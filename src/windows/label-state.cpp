#include "label-state.h"
#include <cstdio>
#include <exception>
#include <filesystem>
#include <memory>
#include <mutex>
#include <stdio.h>
#include <string>
#include <unordered_map>
#include <variant>

#include "FileWatch.hpp"
#include "conflict-graph.h"
#include "dual-map-iterator.h"
#include "gui.h"
#include "imgui.h"
#include "timer.h"


state::state_hash::state_hash(state &s)
{
	for (auto id : std::set<uint32_t>(s.active_label_ids.begin(), s.active_label_ids.end()))
		label_hash ^= id;
	if (s.camera)
	{
		auto &cam = *s.camera;
		camera_hash = state::camera_hash(cam);
	}
}

state::state(conflict_graph &graph)
{
	name = "unnamed graph";
	auto& meta = graph.meta();

	if (meta.contains("name"))
		name = meta["name"].get<std::string>();

	if (meta.contains("description"))
		description = meta["description"].get<std::string>();

	if (meta.contains("camera") && meta["camera"].is_array() && meta["camera"].size() >= 7)
	{
		auto cam_json = meta["camera"];
		camera = dodo::perspective_camera();
		camera->set_position({cam_json[0].get<float>(), cam_json[1].get<float>(), cam_json[2].get<float>()});
		camera->set_pitch(cam_json[3].get<float>());
		camera->set_yaw(cam_json[4].get<float>());
		camera->set_fov(cam_json[5].get<float>());
		camera->set_aspect_ratio(cam_json[6].get<float>());
	}

	if (meta.contains("resolution"))
	{
		auto res = meta["resolution"];
		resolution = {res[0].get<int>(), res[1].get<int>()};
	}

	if (meta.contains("weight"))
		weight = meta["weight"].get<uint64_t>();

	if (auto sol = graph.get_solution(); sol.valid())
		active_label_ids.insert(sol.begin(), sol.end());
	else
		throw std::runtime_error("graph has no solution");

	hash = state_hash(*this);
}

state::state(label_buffer &label_buffer, dodo::perspective_camera &camera)
	: camera(camera)
{
	uint64_t weight = 0;
	for (const auto &l : label_buffer.partition)
	{
		active_label_ids.insert(l.id);
		weight += l.weight;
	}
	this->weight = weight;
}

std::string state::to_json() const
{
	nlohmann::json json;
	json["name"] = name;
	json["description"] = description;
	json["active"] = active_label_ids;
	if (camera)
		json["camera"] = {camera->position().x, camera->position().y, camera->position().z,
			camera->pitch(), camera->yaw(), camera->fov(), camera->aspect_ratio()};
	if (resolution)
		json["resolution"] = {resolution->first, resolution->second};
	if (weight)
		json["weight"] = *weight;
	return json.dump();
}

bool state::same_camera(state &other)
{
	if (!hash)
		hash = state_hash(*this);
	if (!other.hash)
		other.hash = state_hash(other);
	return hash->camera_hash == other.hash->camera_hash;
}

bool state::same_labels(state &other)
{
	if (!hash)
		hash = state_hash(*this);
	if (!other.hash)
		other.hash = state_hash(other);
	return hash->label_hash == other.hash->label_hash;
}

void state::apply_to_labels(peak_points &pois) const
{
	for (auto &label : pois.get_buffer().all)
		label.has_label = active_label_ids.contains(label.id);
	pois.get_buffer().reshrink_partition();
	pois.update_buffer();
}

void state::apply_to_camera(dodo::perspective_camera &camera, bool fov, bool ar) const
{
	if (this->camera)
	{
		auto &cam = *this->camera;
		camera.set_position(cam.position());
		camera.set_pitch(cam.pitch());
		camera.set_yaw(cam.yaw());
		if (fov)
			camera.set_fov(cam.fov());
		if (ar)
			camera.set_aspect_ratio(cam.aspect_ratio());
	}
}

state state::parse(const char *path)
{
	auto json = nlohmann::json::parse(std::ifstream(path));
	return parse(json);
}

state state::parse(const nlohmann::json &json)
{
	state s;
	try
	{
		if (json.contains("name"))
			s.name = json["name"].get<std::string>();

		if (json.contains("description"))
			s.description = json["description"].get<std::string>();

		if (json.contains("camera") && json["camera"].is_array() && json["camera"].size() >= 7)
		{
			auto cam_json = json["camera"];
			s.camera = dodo::perspective_camera();
			s.camera->set_position({cam_json[0].get<float>(), cam_json[1].get<float>(), cam_json[2].get<float>()});
			s.camera->set_pitch(cam_json[3].get<float>());
			s.camera->set_yaw(cam_json[4].get<float>());
			s.camera->set_fov(cam_json[5].get<float>());
			s.camera->set_aspect_ratio(cam_json[6].get<float>());
		}

		if (json.contains("resolution"))
		{
			auto res = json["resolution"];
			s.resolution = {res[0].get<int>(), res[1].get<int>()};
		}

		if (json.contains("weight"))
			s.weight = json["weight"].get<uint64_t>();

		for (const auto &id : json["active"])
			s.active_label_ids.insert(id.get<uint32_t>());

		s.hash = state_hash(s);
	}
	catch (const std::exception &e)
	{
		printf("error parsing state: %s\n", e.what());
	}
	return s;
}

uint32_t state::camera_hash(const dodo::perspective_camera &camera)
{
	// todo: this is a terrible hash function
	return camera.position().x + camera.position().y + camera.position().z + camera.pitch() + camera.yaw();
}


void label_state_manager::load(const std::string& key)
{
	try
	{
		state new_state;
		if (auto generic_state = states_.find(key); generic_state != states_.end())
		{
			if (auto* p = std::get_if<state>(&generic_state->second))
				new_state = *p;
			else
				new_state = state::parse(key.c_str());
		}
		else if (auto generic_solution = solutions_.find(key); generic_solution != solutions_.end())
		{
			if (auto* p = std::get_if<conflict_graph>(&generic_solution->second))
				new_state = state{*p};
			else
			{
				auto g = conflict_graph::parse(key.c_str());
				new_state = state{g};
			}
		}
		new_state.apply_to_labels(pois_);
		if (gui_load_camera_)
			new_state.apply_to_camera(*camera_);
	}
	catch (const std::exception &e)
	{
		printf("failed to load state %s: %s\n", key.c_str(), e.what());
	}
}

void label_state_manager::persist(const std::string& key)
{
	try
	{
		if (auto generic_state = states_.find(key); generic_state != states_.end())
		{
			if (std::holds_alternative<state>(generic_state->second))
			{
				auto node = states_.extract(generic_state);
				std::ofstream(key) << std::get<state>(node.mapped()).to_json();
			}
		}
		else if (auto generic_solution = solutions_.find(key); generic_solution != solutions_.end())
		{
			if (std::holds_alternative<conflict_graph>(generic_solution->second))
			{
				auto node = solutions_.extract(generic_solution);
				std::ofstream file(key);
				std::get<conflict_graph>(node.mapped()).write_weighted_cnf(file);
			}
		}
	}
	catch (const std::exception &e)
	{
		printf("failed to persist state %s: %s\n", key.c_str(), e.what());
	}
}

void label_state_manager::unpersist(const std::string& key)
{
	if (key.ends_with(".st") && states_.contains(key))
	{
		try
		{
			states_[key] = state::parse(key.c_str());
			std::filesystem::remove(key);
		}
		catch (const std::exception &e)
		{
			printf("failed to parse state %s: %s\n", key.c_str(), e.what());
		}
	}
	else if (key.ends_with(".cg") && solutions_.contains(key))
	{
		try
		{
			auto graph = conflict_graph::parse(key.c_str());
			if (!graph.get_solution().valid())
				throw std::runtime_error("graph has no solution");
			solutions_[key] = graph;
			std::filesystem::remove(key);
		}
		catch (const std::exception &e)
		{
			printf("failed to parse solved graph %s: %s\n", key.c_str(), e.what());
		}
	}
}

void label_state_manager::handle_watcher_events()
{
	// we only care about the latest event of each file
	std::unordered_map<std::string, watcher_event> events;
	{
		std::lock_guard lock(watcher_events_mutex_);
		while (!watcher_events_.empty())
		{
			events[watcher_events_.front().canonical_path] = watcher_events_.front();
			watcher_events_.pop();
		}
	}
	for (auto &[file, event] : events)
	{
		if (event.source == watcher_event::event_source::solution || event.source == watcher_event::event_source::graph)
		{
			merged_solution_ = std::nullopt;
			// attempt to merge solution with exported graph
			try
			{
				const auto graph_path = std::filesystem::path(base_path) / "graph_export.txt";
				const auto solution_path = std::filesystem::path(base_path) / "sat_solution.txt";
				auto graph = conflict_graph::parse(graph_path.string().c_str());
				auto solution = sat_solution::parse(solution_path.string().c_str());
				graph.add_solution(solution);
				if (graph.get_solution().valid())
				{
					merged_solution_ = graph;
				}
			}
			catch (const std::exception &e)
			{
				printf("failed to merge solution: %s\n", e.what());
			}
			continue;
		}
		if (event.source == watcher_event::event_source::states)
		{
			switch (event.event)
			{
			case filewatch::Event::modified:
			case filewatch::Event::added:
			case filewatch::Event::renamed_new:
				try
				{
					auto state = state::parse(file.c_str());
					states_[file] = state::state_hash(state);
				}
				catch (const std::exception &e)
				{
					printf("failed to parse state %s: %s\n", file.c_str(), e.what());
					states_.erase(file);
				}
				break;
			case filewatch::Event::removed:
			case filewatch::Event::renamed_old:
				if (std::holds_alternative<state::state_hash>(states_[file]))
					states_.erase(file);
				break;
			}
			continue;
		}
		if (event.source == watcher_event::event_source::solved_graphs)
		{
			switch (event.event)
			{
			case filewatch::Event::modified:
			case filewatch::Event::added:
			case filewatch::Event::renamed_new:
				try
				{
					auto graph = conflict_graph::parse(file.c_str());
					state state{graph};
					solutions_[file] = state::state_hash(state);
				}
				catch (const std::exception &e)
				{
					printf("failed to parse solved graph %s: %s\n", file.c_str(), e.what());
					solutions_.erase(file);
				}
				break;
			case filewatch::Event::removed:
			case filewatch::Event::renamed_old:
				if (std::holds_alternative<state::state_hash>(solutions_[file]))
					solutions_.erase(file);
				break;
			}
			continue;
		}
	}
}

void label_state_manager::draw_window_contents()
{
	ImGui::Checkbox("move camera on load", &gui_load_camera_);

	if (ImGui::Button("store current state"))
	{
		try
		{
			std::string key = absolute(std::filesystem::path(base_path) / (timestamp() + ".st")).lexically_normal().string();
			state new_state(pois_.get_buffer(), *camera_);
			new_state.hash = state::state_hash(new_state);
			states_[key] = std::move(new_state);
		}
		catch (const std::exception &e)
		{
			printf("failed to store current state: %s\n", e.what());
		}
	}

	if (ImGui::Button("persist all"))
	{
		for (auto [key, variant] : dual_map_range(states_, solutions_))
			persist(*key);
	}
	if (ImGui::Button("reload"))
	{
		reload_files();
	}

	if (merged_solution_)
	{
		ImGui::Spacing();
		ImGui::Text("Solution available");
		ImGui::SameLine();
		if (ImGui::SmallButton("load"))
		{
			try
			{
				state s(*merged_solution_);
				s.apply_to_labels(pois_);
				s.apply_to_camera(*camera_);
			}
			catch (const std::exception &e)
			{
				printf("failed to apply state to labels: %s\n", e.what());
			}
		}
		ImGui::SameLine();
		if (ImGui::SmallButton("save"))
		{
			try
			{
				const auto path = std::filesystem::path(base_path) / (timestamp() + ".cg");
				std::ofstream file(path);
				merged_solution_->write_weighted_cnf(file);
			}
			catch (const std::exception &e)
			{
				printf("failed to save merged solution: %s\n", e.what());
			}
		}
	}

	const auto camera_hash = state::camera_hash(*camera_);
	enum state_type
	{
		none,
		persistent_state,
		transient_state,
		persistent_solution,
		transient_solution
	};
	state_type popup_type = none;
	std::string popup_key;

	ImGui::SeparatorText("State List");
	ImGui::Indent();
	ImGui::PushID("state-list");
	for (auto [key, variant] : states_)
	{
		const bool is_transient = std::holds_alternative<state>(variant);
		const std::string text = std::filesystem::path(key).filename().string() + (is_transient ? "*" : "");

		bool camera_match = false;
		if (auto* persistent_state = std::get_if<state::state_hash>(&variant))
			camera_match = persistent_state->camera_hash == camera_hash;
		else if (auto* transient_state = std::get_if<state>(&variant))
			camera_match = transient_state->hash->camera_hash == camera_hash;

		if (ImGui::Selectable(text.c_str(), camera_match))
		{
			load(key);
		}
		if (ImGui::IsItemHovered() && ImGui::IsMouseReleased(1))
		{
			popup_key = key;
			popup_type = is_transient ? transient_state : persistent_state;
		}
	}
	ImGui::PopID();
	ImGui::Unindent();
	ImGui::SeparatorText("Solution List");
	ImGui::Indent();
	ImGui::PushID("solution-list");
	for (auto [key, variant] : solutions_)
	{
		const bool is_transient = std::holds_alternative<conflict_graph>(variant);
		const std::string text = std::filesystem::path(key).filename().string() + (is_transient ? "*" : "");

		bool camera_match = false;
		if (auto* persistent_solution = std::get_if<state::state_hash>(&variant))
			camera_match = persistent_solution->camera_hash == camera_hash;
		else if (auto* transient_solution = std::get_if<conflict_graph>(&variant))
			camera_match = state::camera_hash(transient_solution->get_camera()) == camera_hash;

		if (ImGui::Selectable(text.c_str(), camera_match))
		{
			load(key);
		}
		if (ImGui::IsItemHovered() && ImGui::IsMouseReleased(1))
		{
			popup_key = key;
			popup_type = is_transient ? transient_solution : persistent_solution;
		}
	}
	ImGui::PopID();
	ImGui::Unindent();

	if (popup_type != none)
	{
		ImGui::OpenPopup("state-popup");
		gui_popup_drawer_ = [&, popup_type, popup_key]()
		{
			if (ImGui::Selectable("load"))
			{
				load(popup_key);
			}
			if (ImGui::Selectable("rename", false, ImGuiSelectableFlags_NoAutoClosePopups))
			{
				ImGui::OpenPopup("rename-modal");
				const auto current_name = std::filesystem::path(popup_key).stem().string();
				std::strncpy(gui_rename_buffer, current_name.c_str(), sizeof(gui_rename_buffer));
			}
			if (ImGui::BeginPopupModal("rename-modal", NULL, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove))
			{
				if (ImGui::IsWindowAppearing())
					ImGui::SetKeyboardFocusHere();
				bool enter = ImGui::InputText("##rename-input", gui_rename_buffer, sizeof(gui_rename_buffer), ImGuiInputTextFlags_EnterReturnsTrue);
				ImGui::SameLine();
				enter |= ImGui::Button("rename");
				bool exit = false;
				if (enter)
				{
					const auto path = std::filesystem::path(popup_key).parent_path();
					const auto new_name = std::filesystem::path(gui_rename_buffer).filename().string();
					const auto new_filepath = path / (new_name + (popup_type == persistent_solution || popup_type == transient_solution ? ".cg" : ".st"));
					if (popup_type == persistent_solution || popup_type == persistent_state)
					{
						try
						{
							// filewatch doesn't seem to detect renames on some systems, so we copy the file instead
							std::filesystem::copy_file(popup_key, new_filepath, std::filesystem::copy_options::skip_existing);
							std::filesystem::remove(popup_key);
						}
						catch (...)
						{
						}
					}
					else
					{
						if (popup_type == transient_solution)
						{
							auto solution = solutions_.extract(popup_key);
							solutions_[new_filepath.string()] = solution.mapped();
						}
						else if (popup_type == transient_state)
						{
							auto state = states_.extract(popup_key);
							states_[new_filepath.string()] = state.mapped();
						}
					}
					exit = true;
				}
				exit |= ImGui::Button("cancel");
				if (exit)
					ImGui::CloseCurrentPopup();
				ImGui::EndPopup();
				if (exit)
					ImGui::CloseCurrentPopup();
			}
			if (ImGui::Selectable("goto"))
			{
				if (auto generic_state = states_.find(popup_key); generic_state != states_.end())
				{
					if (auto* p = std::get_if<state>(&generic_state->second))
						p->apply_to_camera(*camera_);
					else
						state::parse(popup_key.c_str()).apply_to_camera(*camera_);
				}
				else if (auto generic_solution = solutions_.find(popup_key); generic_solution != solutions_.end())
				{
					if (auto* p = std::get_if<conflict_graph>(&generic_solution->second))
						state{*p}.apply_to_camera(*camera_);
					else
					{
						auto g = conflict_graph::parse(popup_key.c_str());
						state{g}.apply_to_camera(*camera_);
					}
				}
			}
			if (popup_type == transient_solution || popup_type == transient_state)
			{
				if (ImGui::Selectable("persist"))
					persist(popup_key);
			}
			else
			{
				if (ImGui::Selectable("unpersist"))
					unpersist(popup_key);
			}
			if (ImGui::Selectable("delete"))
			{
				if (popup_type == persistent_solution || popup_type == persistent_state)
					std::filesystem::remove(popup_key);
				else if (popup_type == transient_solution)
					solutions_.erase(popup_key);
				else if (popup_type == transient_state)
					states_.erase(popup_key);
			}
		};
	}
	if (ImGui::BeginPopup("state-popup"))
	{
		if (gui_popup_drawer_)
			gui_popup_drawer_();
		ImGui::EndPopup();
	}
}

void label_state_manager::reload_files()
{
	// remove all persistent states and solutions
	std::erase_if(states_, [](auto &pair)
	{
		return std::holds_alternative<state::state_hash>(pair.second);
	});
	std::erase_if(solutions_, [](auto &pair)
	{
		return std::holds_alternative<state::state_hash>(pair.second);
	});

	std::lock_guard lock(watcher_events_mutex_);
	for (auto &file : std::filesystem::directory_iterator(base_path))
	{
		if (!file.is_regular_file())
			continue;
		const std::string filename = file.path().filename().string();
		watcher_event event;
		event.canonical_path = std::filesystem::absolute(file.path()).lexically_normal().string();
		event.event = filewatch::Event::added;
		if (filename == "sat_solution.txt")
			event.source = watcher_event::event_source::solution;
		else if (filename == "graph_export.txt")
			event.source = watcher_event::event_source::graph;
		else if (filename.ends_with(".cg"))
			event.source = watcher_event::event_source::solved_graphs;
		else if (filename.ends_with(".st"))
			event.source = watcher_event::event_source::states;
		else
			continue;
		printf("file %s added\n", event.canonical_path.c_str());
		watcher_events_.push(event);
	}
}

label_state_manager::label_state_manager(peak_points &pois, label_pipeline &pipeline, std::shared_ptr<dodo::perspective_camera> camera)
	: gui::gui_window("Labelings"), pois_(pois), pipeline_(pipeline), camera_(camera)
{
	watcher_ = std::make_unique<filewatch::FileWatch<std::string>>(
		base_path,
		[&](const std::filesystem::path &path, const filewatch::Event change_type)
		{
			try
			{
				const std::string filename = path.filename().string();
				watcher_event event;
				event.canonical_path = std::filesystem::absolute(base_path / path).lexically_normal().string();
				event.event = change_type;
				if (filename == "sat_solution.txt")
					event.source = watcher_event::event_source::solution;
				else if (filename == "graph_export.txt")
					event.source = watcher_event::event_source::graph;
				else if (filename.ends_with(".cg"))
					event.source = watcher_event::event_source::solved_graphs;
				else if (filename.ends_with(".st"))
					event.source = watcher_event::event_source::states;
				else
					return;
				std::lock_guard lock(watcher_events_mutex_);
				watcher_events_.push(event);
			}
			catch (std::exception &e)
			{
				printf("error in filewatch callback: %s\n", e.what());
			}
		}
	);
	reload_files();
}

void label_state_manager::draw()
{
	handle_watcher_events();
	gui::gui_window::draw();
}

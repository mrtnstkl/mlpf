#pragma once

#include <map>
#include <memory>
#include <optional>
#include <queue>
#include <string>
#include <unordered_set>
#include <utility>

#include "Camera.h"
#include "conflict-graph.h"
#include "gui.h"
#include "json.hpp"
#include "FileWatch.hpp"
#include "label.h"
#include "peak.h"
#include "pipeline.h"

struct state
{
	std::string name = "unnamed state";
	std::string description;
	std::unordered_set<uint32_t> active_label_ids;
	std::optional<dodo::perspective_camera> camera;
	std::optional<std::pair<int, int>> resolution;
	std::optional<uint64_t> weight;
	struct state_hash
	{
		uint32_t label_hash = 0;
		uint32_t camera_hash = 0;
		state_hash() {}; // some compilers apparently need this for std::variant to be default constructible
		state_hash(state& s);
	};
	std::optional<state_hash> hash;

	state() = default;
	state(label_buffer& label_buffer, dodo::perspective_camera& camera);
	state(conflict_graph& graph);
	std::string to_json() const;

	bool same_camera(state& other);
	bool same_labels(state& other);

	void apply_to_labels(peak_points& pois) const;
	void apply_to_camera(dodo::perspective_camera& camera, bool fov = false, bool ar = false) const;

	static state parse(const char* path);
	static state parse(const nlohmann::json& json);

	static uint32_t camera_hash(const dodo::perspective_camera& camera);
};

class label_state_manager : public gui::gui_window
{
	static constexpr const char* base_path = "data/states";

	std::map<int, label_buffer> label_states_;
	peak_points& pois_;
	label_pipeline& pipeline_;
	std::shared_ptr<dodo::perspective_camera> camera_;
	int id_counter_ = 0;

	std::optional<conflict_graph> merged_solution_;

	std::map<std::string, std::variant<state::state_hash, state>> states_;
	std::map<std::string, std::variant<state::state_hash, conflict_graph>> solutions_;

	struct watcher_event
	{
		enum class event_source
		{
			graph,
			solution,
			solved_graphs,
			states
		} source;
		filewatch::Event event;
		std::string canonical_path;
	};

	std::unique_ptr<filewatch::FileWatch<std::string>> watcher_;
	std::queue<watcher_event> watcher_events_;
	std::mutex watcher_events_mutex_;

	bool gui_load_camera_ = false;
	std::function<void()> gui_popup_drawer_ = nullptr;
	char gui_rename_buffer[64] = {0};


	void load(const std::string& key);
	void persist(const std::string& key);
	void unpersist(const std::string& key);

	void handle_watcher_events();
	void draw_window_contents() override;

	void reload_files();

public:
	label_state_manager(peak_points &pois, label_pipeline &pipeline, std::shared_ptr<dodo::perspective_camera> camera);
	void draw() override;
};

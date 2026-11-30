#pragma once

#include <map>
#include <ostream>
#include <set>
#include <vector>

#include "Camera.h"
#include "json.hpp"

class sat_solution
{
	std::string vars_;
	bool valid_ = false;
public:
	bool operator[](size_t var) const;
	size_t size() const;
	bool valid() const;
	std::string str() const;
	static sat_solution parse(const char *filename);
};

class conflict_graph
{
public:
	using node_id_t = uint32_t;
	using node_index_t = uint32_t;
	class solution
	{
		std::set<conflict_graph::node_id_t> active_nodes_;
		bool valid_ = false;
		std::string error_;

	public:
		solution(conflict_graph &graph);
		bool valid() const;
		const std::string& error() const;
		bool is_active(conflict_graph::node_id_t node) const;
		size_t size() const;
		std::set<conflict_graph::node_id_t>::const_iterator begin() const;
		std::set<conflict_graph::node_id_t>::const_iterator end() const;
	};

private:
	std::vector<std::pair<node_index_t, node_index_t>> conflicts_;
	struct node
	{
		node_index_t index;
		uint32_t weight = 1;
	};
	std::map<node_id_t, node> nodes_;
	nlohmann::json meta_;

public:
	conflict_graph();
	void add_node(node_id_t node, uint32_t weight = 1);
	void add_conflict(node_id_t a, node_id_t b);
	void clear();

	size_t vars() const;
	size_t conflicts() const;
	nlohmann::json& meta();

	node_id_t index_to_id(node_index_t index) const;

	void add_solution(const sat_solution &solution);
	solution get_solution();

	void add_camera(const dodo::perspective_camera &camera);
	dodo::perspective_camera get_camera() const;

	void write_cnf(std::ostream &os) const;
	void write_weighted_cnf(std::ostream &os) const;

	static conflict_graph parse(const char *filename);
};

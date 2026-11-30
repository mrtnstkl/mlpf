#pragma once

#include <functional>
#include <list>
#include <memory>
#include <optional>
#include <variant>

#include "adma.h"
#include "gui.h"
#include "mappers.h"
#include "pipeline-steps.h"
#include "label.h"


class label_pipeline : public gui::gui_content
{
public:

	using pipeline_hook = std::function<void(label_buffer&)>;
	struct pipeline_element
	{
		std::variant<std::unique_ptr<pipeline_step>, pipeline_hook> element;
		const char* custom_name = nullptr;
		bool active = true;
		bool single_use = false;
		bool post_expand = false;
		bool post_reduce = false;
		bool requires_mapping = false;
		uint64_t execution_time = 0;

		static pipeline_element try_copy(const pipeline_element& other);
	};

protected:
	std::shared_ptr<pipeline_data> data_;
	mappers::mapper_function mapper_;
	label_buffer* labels_;

	bool is_mapped_ = false;

	gui::log log_;
	bool gui_log_modal_open_ = false;
	bool gui_write_log_ = true;

	std::list<pipeline_element> pipeline_steps_;

protected:
	void map();
	void unmap(bool repartition = true);
	void reduce();
	void expand();

public:
	label_pipeline();
	label_pipeline(label_pipeline&&);
	label_pipeline &operator=(label_pipeline&&);
	label_pipeline(const label_pipeline&);
	label_pipeline &operator=(const label_pipeline&);

	std::list<pipeline_element>::iterator add_step(std::unique_ptr<pipeline_step> step);
	template <typename Step>
	std::optional<std::list<pipeline_element>::iterator> insert_step_before(std::unique_ptr<pipeline_step> step);
	template <typename Step>
	std::optional<std::list<pipeline_element>::iterator> insert_step_after(std::unique_ptr<pipeline_step> step);

	std::list<pipeline_element>::iterator prepend_hook(const char* custom_name, pipeline_hook hook, bool single_use = false);
	std::list<pipeline_element>::iterator append_hook(const char* custom_name, pipeline_hook hook, bool single_use = false);
	template <typename Step>
	std::optional<std::list<pipeline_element>::iterator> insert_hook_before(const char* custom_name, pipeline_hook hook, bool single_use = false);
	template <typename Step>
	std::optional<std::list<pipeline_element>::iterator> insert_hook_after(const char* custom_name, pipeline_hook hook, bool single_use = false);
	template <typename Step>
	std::optional<std::pair<std::list<pipeline_element>::iterator, Step*>> find_step();

	pipeline_data &data();
	void reset(label_buffer &labels);
	void process();

	void draw() override;

	std::string get_log() const;

	static label_pipeline create_preprocess_pipeline();
	static label_pipeline create_default_pipeline();
};

class pipeline_config : public gui::gui_content
{
	const char* title_;
public:
	pipeline_config(const char* title);
	const char* title() const;
	virtual bool apply_to_pipeline(label_pipeline& pipeline, bool activate) const = 0;
	void draw() override {};
};

class temporal_config : public pipeline_config
{
	std::unique_ptr<pipeline::grace> grace_;
	std::unique_ptr<pipeline::weight_calculator> weight_calc_;
public:
	temporal_config(const char* title, int grace, float persistence);
	bool apply_to_pipeline(label_pipeline& pipeline, bool activate = false) const override;
	void draw() override;

	static temporal_config preset_config(int i);
};

class scalefunc_config : public pipeline_config
{
	std::unique_ptr<pipeline::adaptive_margin_label_alg> adma_;
public:
	scalefunc_config(const char* title, adma_function::normalized_function preset, float begin, float range, float scale, float shift);
	bool apply_to_pipeline(label_pipeline& pipeline, bool activate = false) const override;
	void draw() override;

	static scalefunc_config preset_config(int i);
};

#include "pipeline.tpp" // IWYU pragma: keep

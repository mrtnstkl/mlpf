#include "pipeline.h"
#include <chrono>
#include <tuple>

#include "gui.h"
#include "imgui.h"
#include "pipeline-steps.h"
#include "timer.h"

#define MLPF_PIPELINE_LOG(...) if (gui_write_log_) log_ << __VA_ARGS__

label_pipeline::pipeline_element label_pipeline::pipeline_element::try_copy(const label_pipeline::pipeline_element &other)
{
	pipeline_element e;

	if (const std::unique_ptr<pipeline_step> *p = std::get_if<std::unique_ptr<pipeline_step>>(&other.element))
		// pipeline_steps can be copy constructed
		e.element = p->get()->clone();
	else
		// hooks are not copyable
		throw std::runtime_error("cannot copy pipeline_element with hook element");

	e.active = other.active;
	e.custom_name = other.custom_name;
	e.execution_time = other.execution_time;
	e.post_expand = other.post_expand;
	e.post_reduce = other.post_reduce;
	e.requires_mapping = other.requires_mapping;
	e.single_use = other.single_use;
	return e;
}

std::list<label_pipeline::pipeline_element>::iterator label_pipeline::add_step(std::unique_ptr<pipeline_step> step)
{
	assert(step != nullptr);
	pipeline_steps_.push_back({std::move(step)});
	return std::prev(pipeline_steps_.end());
}
std::list<label_pipeline::pipeline_element>::iterator label_pipeline::prepend_hook(const char* custom_name, pipeline_hook hook, bool single_use)
{
	pipeline_element e{hook};
	e.single_use = single_use;
	e.custom_name = custom_name;
	pipeline_steps_.push_front(std::move(e));
	return pipeline_steps_.begin();
}
std::list<label_pipeline::pipeline_element>::iterator label_pipeline::append_hook(const char* custom_name, pipeline_hook hook, bool single_use)
{
	pipeline_element e{hook};
	e.single_use = single_use;
	e.custom_name = custom_name;
	pipeline_steps_.push_back(std::move(e));
	return std::prev(pipeline_steps_.end());
}

label_pipeline::label_pipeline()
	: data_(std::make_shared<pipeline_data>()), mapper_(mappers::mock_mapper()), labels_(nullptr)
{
}

label_pipeline::label_pipeline(label_pipeline &&other)
	: data_(std::move(other.data_))
	, mapper_(std::move(other.mapper_))
	, labels_(other.labels_)
	, is_mapped_(other.is_mapped_)
	, log_(std::move(other.log_))
	, gui_log_modal_open_(other.gui_log_modal_open_)
	, gui_write_log_(other.gui_write_log_)
	, pipeline_steps_(std::move(other.pipeline_steps_))
{
	other.labels_ = nullptr;
}

label_pipeline &label_pipeline::operator=(label_pipeline &&other)
{
	data_ = std::move(other.data_);
	mapper_ = std::move(other.mapper_);
	labels_ = other.labels_;
	is_mapped_ = other.is_mapped_;
	log_ = std::move(other.log_);
	gui_log_modal_open_ = other.gui_log_modal_open_;
	gui_write_log_ = other.gui_write_log_;
	pipeline_steps_ = std::move(other.pipeline_steps_);
	other.labels_ = nullptr;
	return *this;
}

label_pipeline::label_pipeline(const label_pipeline &other)
	: mapper_(other.mapper_)
	, labels_(other.labels_)
	, is_mapped_(other.is_mapped_)
	, gui_log_modal_open_(other.gui_log_modal_open_)
	, gui_write_log_(other.gui_write_log_)
{
	data_ = std::make_shared<pipeline_data>(*other.data_);
	for (auto &step : other.pipeline_steps_)
	{
		try
		{
			pipeline_steps_.push_back(pipeline_element::try_copy(step));
		}
		catch (...)
		{
		}
	}
	// log is not copied, doesn't matter
}

label_pipeline &label_pipeline::operator=(const label_pipeline &other)
{
	data_ = std::make_shared<pipeline_data>(*other.data_);
	mapper_ = other.mapper_;
	labels_ = other.labels_;
	is_mapped_ = other.is_mapped_;
	gui_log_modal_open_ = other.gui_log_modal_open_;
	gui_write_log_ = other.gui_write_log_;
	pipeline_steps_.clear();
	for (auto &step : other.pipeline_steps_)
	{
		try
		{
			pipeline_steps_.push_back(pipeline_element::try_copy(step));
		}
		catch (...)
		{
		}
	}
	// log is not copied, doesn't matter
	return *this;
}

void label_pipeline::map()
{
	timer t;
	for (auto &peak : labels_->partition)
	{
		std::tie(peak.ss_x, peak.ss_y) = mapper_(peak);
	}
	MLPF_PIPELINE_LOG("map world to screen in " << t.get<std::chrono::microseconds>() << "us\n");
	is_mapped_ = true;
}

void label_pipeline::unmap(bool repartition)
{
	MLPF_PIPELINE_LOG("(legacy) map screen to world\n");
	return;
}

void label_pipeline::reduce()
{
	const auto before = labels_->partition.size();
	labels_->shrink_partition();
	MLPF_PIPELINE_LOG("shrink world partition (" << before << " -> " << labels_->partition.size() << ")\n");
}

void label_pipeline::expand()
{
	const auto before = labels_->partition.size();
	labels_->reset_partition();
	MLPF_PIPELINE_LOG("reset world partition (" << before << " -> " << labels_->partition.size() << ")\n");
}

pipeline_data &label_pipeline::data()
{
	return *data_;
}

void label_pipeline::reset(label_buffer &labels)
{
	labels_ = &labels;
	mapper_ = mappers::screenspace_mapper(data_->screen_dimensions->first, data_->screen_dimensions->second, *data_->camera_matrix);
	is_mapped_ = false;
	labels_->reset_partition();
	log_.clear();
	pipeline_steps_.remove_if([](const pipeline_element &e) { return e.single_use; });
}

void label_pipeline::process()
{
	timer total;
	int i = 0;
	for (auto &step : pipeline_steps_)
	{
		++i;
		if (!step.active)
		{
			MLPF_PIPELINE_LOG("\n" << gui::log::light_red << "step " << i << " / " << pipeline_steps_.size() << " is inactive\n");
			continue;
		}
		timer t;
		// run pipeline step
		if (auto *p = std::get_if<std::unique_ptr<pipeline_step>>(&step.element))
		{
			auto& processor = *p->get();
			processor.set_data(data_);
			MLPF_PIPELINE_LOG("\n" << gui::log::light_green << "step " << i << " / " << pipeline_steps_.size() << ": " << (step.custom_name ? step.custom_name : processor.name()) << "\n");
			if (auto *world_step = dynamic_cast<world_pipeline_step *>(&processor))
			{
				MLPF_PIPELINE_LOG(gui::log::cyan << "run label processor (" << labels_->partition.size() << ")\n");
				world_step->process(labels_->partition);
				if (*world_step->log())
					MLPF_PIPELINE_LOG(gui::log::light_grey << world_step->log() << "\n");
			}
			else if (auto *screenspace_step = dynamic_cast<screenspace_pipeline_step *>(&processor))
			{
				if (!is_mapped_)
				{
					MLPF_PIPELINE_LOG(gui::log::purple << "[implicit] ");
					map();
				}
				is_mapped_ = true;
				MLPF_PIPELINE_LOG(gui::log::cyan << "run screenspace label processor (" << labels_->partition.size() << ")\n");
				screenspace_step->process(labels_->partition);
				if (*screenspace_step->log())
					MLPF_PIPELINE_LOG(gui::log::light_grey << screenspace_step->log() << "\n");
			}
			else if (auto *buffer_step = dynamic_cast<buffer_processor_pipeline_step *>(&processor))
			{
				MLPF_PIPELINE_LOG(gui::log::cyan << "run buffer processor\n");
				buffer_step->process(*labels_);
				if (*buffer_step->log())
					MLPF_PIPELINE_LOG(gui::log::light_grey << buffer_step->log() << "\n");
			}
		}
		// run hook
		else
		{
			auto& hook = std::get<pipeline_hook>(step.element);
			MLPF_PIPELINE_LOG("\n" << gui::log::yellow << "step " << i << " / " << pipeline_steps_.size() << ": " << (step.custom_name ? step.custom_name : "") << " <worldspace hook>\n");
			if (step.requires_mapping && !is_mapped_)
			{
				MLPF_PIPELINE_LOG(gui::log::purple << "[implicit] ");
				map();
			}
			MLPF_PIPELINE_LOG(gui::log::cyan << "run hook (" << labels_->partition.size() << ")\n");
			hook(*labels_);
		}
		if (step.post_expand)
		{
			MLPF_PIPELINE_LOG(gui::log::light_cyan);
			expand();
		}
		if (step.post_reduce)
		{
			MLPF_PIPELINE_LOG(gui::log::light_cyan);
			reduce();
		}
		step.execution_time = t.get<std::chrono::microseconds>();
		MLPF_PIPELINE_LOG(gui::log::grey << "time: " << step.execution_time << "us\n");
	}
	MLPF_PIPELINE_LOG("\npipeline finished!\n");
	//if (is_mapped_)
	//{
	//	MLPF_PIPELINE_LOG(gui::log::light_cyan);
	//	unmap();
	//}
	MLPF_PIPELINE_LOG(gui::log::grey << "total time: " << total.get<std::chrono::microseconds>() << "us\n");
}

void label_pipeline::draw()
{
	gui_log_modal_open_ |= ImGui::Button("show log");
	if (gui_log_modal_open_ && ImGui::Begin("pipeline_log", &gui_log_modal_open_))
	{
		//ImGui::Checkbox("Update Log", &gui_write_log_);
		log_.draw();
		ImGui::End();
	}

	bool open;
	constexpr ImGuiTreeNodeFlags node_flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick | ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_FramePadding;
	constexpr ImGuiTreeNodeFlags node_flags_leaf = node_flags | ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_Bullet;
	constexpr ImGuiTreeNodeFlags node_flags_selected = node_flags | ImGuiTreeNodeFlags_Selected;
	constexpr ImGuiTreeNodeFlags node_flags_leaf_selected = node_flags_leaf | ImGuiTreeNodeFlags_Selected;
#define MLPF_TREENODE(label, var) \
	open = ImGui::TreeNodeEx(label, var ? node_flags_selected : node_flags, "%s %s", label, var ? "- ACTIVE" : "");\
	if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) { var = !var; } void()
#define MLPF_TREENODE_LEAF(label, var) \
	ImGui::TreeNodeEx(label, var ? node_flags_leaf_selected : node_flags_leaf, "%s %s", label, var ? "- ACTIVE" : "");\
	if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) { var = !var; } void()
#define MLPF_NODE_OPEN open

	for (auto &step : pipeline_steps_)
	{
		ImGui::PushID(&step);
		if (auto *p = std::get_if<std::unique_ptr<pipeline_step>>(&step.element))
		{
			if (p->get()->is_configurable())
			{
				MLPF_TREENODE(p->get()->name(), step.active);
				if (p->get()->desc())
					MLPF_TOOLTIP(p->get()->desc());
				if (MLPF_NODE_OPEN)
				{
					p->get()->draw();
					ImGui::TreePop();
				}
			}
			else
			{
				MLPF_TREENODE_LEAF(p->get()->name(), step.active);
				if (p->get()->desc())
					MLPF_TOOLTIP(p->get()->desc());
			}
		}
		else
		{
			ImGui::TreeNodeEx("hook", step.active ? node_flags_leaf_selected : node_flags_leaf, "%s <hook>%s",
				(step.custom_name ? step.custom_name : ""), step.active ? " - ACTIVE" : "");
			if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen())
				step.active = !step.active;
		}
		ImGui::PopID();
	}

#undef MLPF_TREENODE
#undef MLPF_TREENODE_LEAF
#undef MLPF_NODE_OPEN
}

std::string label_pipeline::get_log() const
{
	return "pipeline_log_.str()"; // todo fix
}

label_pipeline label_pipeline::create_preprocess_pipeline()
{
	label_pipeline pipeline;
	std::list<label_pipeline::pipeline_element>::iterator p;
	p = pipeline.add_step(std::make_unique<pipeline::label_setter>(true));
	p->post_expand = true;
	p = pipeline.add_step(std::make_unique<pipeline::distance_calculator>());
	p = pipeline.add_step(std::make_unique<pipeline::distance_culler>());
	p->post_reduce = true;
	p = pipeline.add_step(std::make_unique<pipeline::frustum_culler>());
	p->post_reduce = true;
	p = pipeline.add_step(std::make_unique<pipeline::weight_calculator>());
	p = pipeline.add_step(std::make_unique<pipeline::sorter>());
	return pipeline;
}

label_pipeline label_pipeline::create_default_pipeline()
{
	label_pipeline pipeline = create_preprocess_pipeline();
	std::list<label_pipeline::pipeline_element>::iterator p;
	#ifdef MLPF_EXPERIMENTAL
	p = pipeline.add_step(std::make_unique<pipeline::simple_label_alg>());
	p->post_reduce = true; p->active = false;
	#endif
	p = pipeline.add_step(std::make_unique<pipeline::lerp_adaptive_margin_label_alg>());
	p->post_reduce = true;
	p = pipeline.add_step(std::make_unique<pipeline::label_shifter>());
	p->active = false;
	return pipeline;
}

#undef MLPF_PIPELINE_LOG

pipeline_config::pipeline_config(const char* title)
	: title_(title)
{
}

const char* pipeline_config::title() const
{
	return title_;
}

temporal_config::temporal_config(const char* title, int grace, float persistence)
	: pipeline_config(title)
	, grace_(std::make_unique<pipeline::grace>())
	, weight_calc_(std::make_unique<pipeline::weight_calculator>())
{
	grace_->grace_period = grace;
	weight_calc_->persistence = persistence;
}

bool temporal_config::apply_to_pipeline(label_pipeline& pipeline, bool activate) const
{
	auto grace_step = pipeline.find_step<pipeline::grace>();
	auto weight_step = pipeline.find_step<pipeline::weight_calculator>();
	if (grace_step.has_value())
	{
		grace_step.value().second->grace_period = grace_->grace_period;
		if (activate)
			grace_step.value().first->active = grace_->grace_period > 0;
	}
	if (weight_step.has_value())
	{
		weight_step.value().second->persistence = weight_calc_->persistence;
		weight_step.value().first->active |= activate;
	}
	return grace_step.has_value() && weight_step.has_value();
}

void temporal_config::draw()
{
	if (grace_->grace_period > 0)
		ImGui::Text("Grace: %d", grace_->grace_period);
	if (weight_calc_->persistence != 1.f)
		ImGui::Text("Persistence: %.2f", weight_calc_->persistence);
}

temporal_config temporal_config::preset_config(int i)
{
	switch (i)
	{
	case 0: return temporal_config("t0", 0, 1.f);
	case 1: return temporal_config("t1", 0, 1.25f);
	case 2: return temporal_config("t2", 0, 1.5f);
	case 3: return temporal_config("t3", 18, 1.f);
	case 4: return temporal_config("t4", 36, 1.f);
	case 5: return temporal_config("t5", 18, 1.25f);
	case 6: return temporal_config("t6", 36, 1.5f);
	default: throw std::runtime_error("invalid preset index");
	}
}

scalefunc_config::scalefunc_config(const char* title, adma_function::normalized_function preset, float begin, float range, float scale, float shift)
	: pipeline_config(title)
	, adma_(std::make_unique<pipeline::adaptive_margin_label_alg>())
{
	adma_->scale_func.preset = preset;
	adma_->scale_func.begin = begin;
	adma_->scale_func.range = range;
	adma_->scale_func.scale = scale;
	adma_->scale_func.shift = shift;
	adma_->generate_scale_map();
}

bool scalefunc_config::apply_to_pipeline(label_pipeline& pipeline, bool activate) const
{
	auto adma_step = pipeline.find_step<pipeline::adaptive_margin_label_alg>();
	auto adma_lerped_step = pipeline.find_step<pipeline::lerp_adaptive_margin_label_alg>();
	if (adma_step.has_value())
	{
		adma_step.value().second->scale_func = adma_->scale_func;
		adma_step.value().second->generate_scale_map();
		adma_step.value().first->active |= activate;
	}
	if (adma_lerped_step.has_value())
	{
		adma_lerped_step.value().second->scale_func = adma_->scale_func;
		adma_lerped_step.value().second->generate_scale_map();
		adma_lerped_step.value().first->active |= activate;
	}
	return adma_step.has_value() || adma_lerped_step.has_value();
}

void scalefunc_config::draw()
{
	adma_->draw_plot();
}

scalefunc_config scalefunc_config::preset_config(int i)
{
	switch (i)
	{
	case 0: return scalefunc_config("s0", adma_function::constant, 0, 0, 4, 0);
	case 1: return scalefunc_config("s1", adma_function::log10, 0, 45, 3, 0);
	case 2: return scalefunc_config("s2", adma_function::pow2, 0, 100, 2, 2.4);
	case 3: return scalefunc_config("s3", adma_function::saddle, 0, 70, 3.5, 0);
	case 4: return scalefunc_config("s4", adma_function::smooth_saddle, 0, 40, 2.5, 0);
	case 5: return scalefunc_config("s5", adma_function::linear, 0, 50, 5, 0);
	case 6: return scalefunc_config("s6", adma_function::pow2, 0, 40, 2, .3);
	default: throw std::runtime_error("invalid preset index");
	}
}

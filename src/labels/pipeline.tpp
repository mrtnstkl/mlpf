#pragma once
#include "pipeline.h"

template <typename Step>
std::optional<std::list<label_pipeline::pipeline_element>::iterator> label_pipeline::insert_step_before(std::unique_ptr<pipeline_step> step)
{
	for (auto it = pipeline_steps_.begin(); it != pipeline_steps_.end(); ++it)
	{
		if (auto* p = std::get_if<std::unique_ptr<pipeline_step>>(&it->element))
		{
			if (dynamic_cast<Step*>(p->get()))
			{
				return pipeline_steps_.insert(it, pipeline_element{std::move(step)});
			}
		}
	}
	return {};
}

template <typename Step>
std::optional<std::list<label_pipeline::pipeline_element>::iterator> label_pipeline::insert_step_after(std::unique_ptr<pipeline_step> step)
{
	auto insert_pos = pipeline_steps_.begin();
	for (auto it = pipeline_steps_.begin(); it != pipeline_steps_.end(); ++it)
	{
		if (auto *p = std::get_if<std::unique_ptr<pipeline_step>>(&it->element))
		{
			if (dynamic_cast<Step *>(p->get()))
			{
				insert_pos = std::next(it);
			}
		}
	}
	if (insert_pos != pipeline_steps_.begin())
	{
		return pipeline_steps_.insert(insert_pos, pipeline_element{std::move(step)});
	}
	return {};
}

template <typename Step>
std::optional<std::list<label_pipeline::pipeline_element>::iterator> label_pipeline::insert_hook_before(const char* custom_name, pipeline_hook hook, bool single_use)
{
	for (auto it = pipeline_steps_.begin(); it != pipeline_steps_.end(); ++it)
	{
		if (auto* p = std::get_if<std::unique_ptr<pipeline_step>>(&it->element))
		{
			if (dynamic_cast<Step*>(p->get()))
			{
				pipeline_element e{hook};
				e.single_use = single_use;
				e.custom_name = custom_name;
				return pipeline_steps_.insert(it, std::move(e));
			}
		}
	}
	return {};
}

template <typename Step>
std::optional<std::list<label_pipeline::pipeline_element>::iterator> label_pipeline::insert_hook_after(const char* custom_name, pipeline_hook hook, bool single_use)
{
	auto insert_pos = pipeline_steps_.begin();
	for (auto it = pipeline_steps_.begin(); it != pipeline_steps_.end(); ++it)
	{
		if (auto *p = std::get_if<std::unique_ptr<pipeline_step>>(&it->element))
		{
			if (dynamic_cast<Step *>(p->get()))
			{
				insert_pos = std::next(it);
			}
		}
	}
	if (insert_pos != pipeline_steps_.begin())
	{
		pipeline_element e{hook};
		e.single_use = single_use;
		e.custom_name = custom_name;
		return pipeline_steps_.insert(insert_pos, std::move(e));
	}
	return {};
}

template <typename Step>
std::optional<std::pair<std::list<label_pipeline::pipeline_element>::iterator, Step*>> label_pipeline::find_step()
{
	for (auto it = pipeline_steps_.begin(); it != pipeline_steps_.end(); ++it)
	{
		if (auto* p = std::get_if<std::unique_ptr<pipeline_step>>(&it->element))
		{
			if (auto* step = dynamic_cast<Step*>(p->get()))
			{
				return std::make_pair(it, step);
			}
		}
	}
	return {};
}

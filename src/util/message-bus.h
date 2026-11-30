#pragma once

#include <initializer_list>
#include <queue>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "const-string-hash.h"


using channel_id = const_str_hash_t;
using message_hash = const_str_hash_t;
using message = std::string;

inline consteval message_hash operator""_hash(const char* str, size_t)
{
	return constexpr_hash(str);
}

class mailbox
{
	std::queue<message_hash> messages_;

public:
	mailbox();
	mailbox(std::initializer_list<const char*> channels);
	mailbox(std::initializer_list<channel_id> channels);
	~mailbox();
	mailbox(const mailbox&) = delete;
	mailbox& operator=(const mailbox&) = delete;
	mailbox(mailbox&&) = delete;
	mailbox& operator=(mailbox&&) = delete;

	void message(message_hash message);

	message_hash receive();
};

// sigleton
class message_bus
{
	std::unordered_map<channel_id, std::unordered_set<mailbox*>> channel_subscriptions_;
	std::unordered_map<mailbox*, std::vector<channel_id>> mailbox_subscriptions_;

	void subscribe(channel_id channel, mailbox& mailbox)
	{
		channel_subscriptions_[channel].insert(&mailbox);
		mailbox_subscriptions_[&mailbox].push_back(channel);
	}

	void unsubscribe(mailbox& mailbox)
	{
		for (const auto& channel : mailbox_subscriptions_[&mailbox])
		{
			channel_subscriptions_[channel].erase(&mailbox);
		}
		mailbox_subscriptions_.erase(&mailbox);
	}

	friend mailbox;

	message_bus() = default;
	message_bus(const message_bus&) = delete;
	message_bus& operator=(const message_bus&) = delete;
	message_bus(message_bus&&) = delete;
	message_bus& operator=(message_bus&&) = delete;

	template<string_literal_wrapper Channel, string_literal_wrapper Message>
	void internal_send()
	{
		for (auto* mailbox : channel_subscriptions_[constexpr_hash<Channel>()])
		{
			mailbox->message(hash<Message>());
		}
		for (auto* mailbox : channel_subscriptions_["__all__"_hash])
		{
			mailbox->message(hash<Message>());
		}
	}
	template<string_literal_wrapper Message>
	void internal_send()
	{
		for (auto& [channel, mailboxes] : channel_subscriptions_)
		{
			for (auto* mailbox : mailboxes)
			{
				mailbox->message(constexpr_hash<Message>());
			}
		}
		for (auto* mailbox : channel_subscriptions_["__all__"_hash])
		{
			mailbox->message(hash<Message>());
		}
	}

public:
	static message_bus& instance()
	{
		static message_bus instance;
		return instance;
	}

	template<string_literal_wrapper Channel, string_literal_wrapper Message>
	static constexpr void send()
	{
		instance().internal_send<Channel, Message>();
	}

	template<string_literal_wrapper Message>
	static constexpr void send()
	{
		instance().internal_send<Message>();
	}

	template<string_literal_wrapper Message>
	static consteval message_hash hash()
	{
		return constexpr_hash<Message>();
	}
};

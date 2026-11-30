#include "message-bus.h"

#include "const-string-hash.h"


mailbox::mailbox()
{
	message_bus::instance().subscribe("__all__"_hash, *this);
}

mailbox::mailbox(std::initializer_list<const char*> channels)
{
	for (const auto channel : channels)
	{
		message_bus::instance().subscribe(constexpr_hash(channel), *this);
	}
}

mailbox::mailbox(std::initializer_list<channel_id> channels)
{
	for (const auto &channel : channels)
	{
		message_bus::instance().subscribe(channel, *this);
	}
}

mailbox::~mailbox()
{
	message_bus::instance().unsubscribe(*this);
}

void mailbox::message(message_hash message)
{
	messages_.push(message);
}

message_hash mailbox::receive()
{
	if (messages_.empty())
	{
		return NULL;
	}
	const auto message = messages_.front();
	messages_.pop();
	return message;
}

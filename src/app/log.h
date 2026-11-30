#pragma once
#include "tee-stream.hpp"

class mlpf_log_singleton : public tee_ostream
{
	static inline null_streambuf nullbuf;
	static inline std::ostream nullout = std::ostream(&nullbuf);
	mlpf_log_singleton() : tee_ostream(std::cout, nullout) {}

public:
	static mlpf_log_singleton &instance()
	{
		static mlpf_log_singleton instance;
		return instance;
	}
};

#define MLPF_OUT mlpf_log_singleton::instance()
